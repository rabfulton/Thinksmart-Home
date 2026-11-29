#!/usr/bin/env python3
"""Build the small offline quiz bank; no downloads or runtime dependencies.

Editorial questions are original MIT material. Selected sense-specific vocabulary
is derived from the existing pinned Princeton WordNet pack under its own licence.
Logic solutions are exhaustively checked before any item enters the bank.
"""
import argparse
import hashlib
import itertools
import json
from pathlib import Path
import random
import re

ROOT = Path(__file__).resolve().parent.parent
KINDS = {'synonym': 2, 'antonym': 2, 'definition': 2, 'context': 4,
         'usage': 3, 'connection': 3, 'ordering': 1, 'deduction': 1, 'pattern': 2}
VOCABULARY = '''ascertain envisage forestall advocate edifice allocation triumph
acquire gauge conclude contribute merit occurrence furnish sanction proviso
emphasize matrimony fortify recreation endanger assortment acquaint uphold
velocity collaborate doctrine fiscal potency decry affirm assess enigma
construe warrant ascribe accumulate waver premise scrutiny omit utmost
detonate disrupt juncture spectacular standpoint astonishment assurance
diminish lasting singular escapade dispute deter originate defer presume
feign captive penalty spectator strategy adolescent accelerate comprehend
flourish proprietor residence criterion inclination antagonist contend
dispense ordinance petition retreat retrieve redemption stimulus transition
composite correspond dominate eternal gigantic illuminate inspire instruct
pertain precede reliable relieve restrict subtract'''.split()

def logic_models(rules):
    def holds(rule, values):
        op, a, b = rule
        if op == 'value': return values[a] == b
        if op == 'implies': return not values[a] or values[b]
        if op == 'or': return values[a] or values[b]
        if op == 'xor': return values[a] != values[b]
        raise ValueError(op)
    return [v for v in itertools.product([False, True], repeat=3) if all(holds(r, v) for r in rules)]

def arrangements(names, clues):
    def holds(order, clue):
        op, a, b = clue
        if op == 'before': return order.index(a) < order.index(b)
        if op == 'next': return order.index(a) + 1 == order.index(b)
        if op == 'not': return order.index(a) != b
        if op == 'adjacent': return abs(order.index(a) - order.index(b)) == 1
        raise ValueError(op)
    return [o for o in itertools.permutations(names) if all(holds(o, c) for c in clues)]

def symbol_label(symbol):
    shape = symbol['shape']
    name = ('filled ' if symbol['filled'] else 'outline ') + shape
    text = (str(symbol['count']) + ' ' + name + ('s' if symbol['count'] != 1 else ''))
    if shape == 'arrow': text += ', pointing ' + {0:'up',90:'right',180:'down',270:'left'}[symbol['angle']]
    if symbol['corner'] >= 0: text += ', dot ' + ['top left','top right','bottom right','bottom left'][symbol['corner']]
    return text


def pattern_questions():
    rows=[]
    shapes=['circle','square','triangle','diamond']
    for family in ['count','shape','turn','corner']:
        for n in range(16):
            phase=n%4; step=1 if (n//4)%2==0 else -1; fill=bool(n//8)
            cycle=[shape for i,shape in enumerate(shapes) if i!=phase]
            def frame(i):
                symbol=dict(shape=shapes[phase],count=1,filled=fill != bool(i%2),angle=0,corner=-1)
                if family=='count':symbol['count']=(1+i) if step==1 else (5-i)
                if family=='shape':symbol['shape']=cycle[(step*i)%3]
                if family=='turn':symbol.update(shape='arrow',angle=((phase+step*i)%4)*90)
                if family=='corner':symbol['corner']=(phase+step*i)%4
                return symbol
            sequence=[frame(i) for i in range(4)];answer=frame(4)
            if family=='count':
                prompt='Complete the sequence. The number changes by the same amount at each step, and shading alternates.'
                reason='The number '+('increases' if step==1 else 'decreases')+' by one each time. Filled and outline symbols alternate.'
                wrong=[dict(answer,count=2 if answer['count']==1 else answer['count']-1),dict(answer,filled=not answer['filled']),dict(answer,shape=shapes[(phase+1)%4])]
            elif family=='shape':
                prompt='Complete the sequence. Three shapes repeat in a fixed cycle, while shading alternates.'
                reason='The shapes repeat in this order: '+', '.join(s['shape'] for s in sequence[:3])+'. Shading alternates independently.'
                wrong=[dict(answer,shape=cycle[(cycle.index(answer['shape'])+1)%3]),dict(answer,filled=not answer['filled']),dict(answer,shape=shapes[phase])]
            elif family=='turn':
                prompt='Complete the sequence. The arrow turns by the same angle each step, while shading alternates.'
                reason='The arrow turns 90° '+('clockwise' if step==1 else 'anticlockwise')+' each time. Filled and outline arrows alternate.'
                wrong=[dict(answer,angle=(answer['angle']+90)%360),dict(answer,filled=not answer['filled']),dict(answer,angle=(answer['angle']+180)%360)]
            else:
                prompt='Complete the sequence. The dot moves round the corners by a fixed step, while the central shape’s shading alternates.'
                reason='The corner dot moves one corner '+('clockwise' if step==1 else 'anticlockwise')+' per step. The centre alternates between filled and outline.'
                wrong=[dict(answer,corner=(answer['corner']+1)%4),dict(answer,filled=not answer['filled']),dict(answer,corner=(answer['corner']+2)%4)]
            # Prompts include distinct sequence descriptions for nonvisual access and stable uniqueness checks.
            labels=[symbol_label(x) for x in [answer,*wrong]]
            rows.append(dict(id=f'pattern-v1-{family}-{n:02}',kind='pattern',category='Logic',concept=f'pattern-{family}-{n}',
                             prompt=prompt,correct=labels[0],distractors=labels[1:],explanation=reason+'\n\nThe next card is '+labels[0]+'.',
                             source='thinksmart-pattern-v1',difficulty='stretch',sequence=sequence,symbols=dict(zip(labels,[answer,*wrong])),
                             proof=dict(type='pattern',family=family)))
    return rows


def build():
    rows = json.loads((ROOT/'app/questions/editorial.json').read_text())['questions']
    source = json.loads((ROOT/'app/wordlists/games/synonyms.json').read_text())['questions']
    wanted = set(VOCABULARY)
    definition_senses = set()
    for q in source:
        if q['word'] not in wanted and q['correct'] not in wanted:
            continue
        gloss = q['definition'].split(';')[0].strip()
        options = [q['correct'], *q['distractors']]
        # A clue must not literally give away an answer, including quoted examples.
        if len(gloss) < 12 or any(re.search(r'\b'+re.escape(w)+r'\b', gloss, re.I) for w in [q['word'], *options]):
            continue
        base = dict(category='Vocabulary', concept='wn-'+q['sourceSynset'],
                    source='wordnet-3.0:'+q['sourceSynset'], difficulty='stretch')
        rows.append(dict(base, id='meaning-'+q['id'], kind='synonym',
                         prompt=f'Which word is closest to “{q["word"]}” ({q["partOfSpeech"]}) in this sense?\n\n{gloss.capitalize()}.',
                         correct=q['correct'], distractors=q['distractors'],
                         explanation=f'In this sense, {q["word"]} and {q["correct"]} share a meaning: {gloss}. Words can have other senses; this question specifies the one being tested.'))
        if q['sourceSynset'] in definition_senses: continue
        definition_senses.add(q['sourceSynset'])
        rows.append(dict(base, id='definition-'+q['id'], kind='definition',
                         prompt=f'Which {q["partOfSpeech"]} matches this definition?\n\n{gloss.capitalize()}.',
                         correct=q['word'], distractors=q['distractors'],
                         explanation=f'{q["word"].capitalize()}: {gloss}. A synonym in this sense is {q["correct"]}.'))
    rng = random.Random(2026112903)
    namesets = [('Ada','Ben','Cora','Dev'),('Erin','Finn','Gita','Hugo'),('Iris','Jules','Kai','Lena'),('Mina','Noah','Opal','Pavel'),('Rosa','Sam','Tara','Uma'),('Vera','Will','Xena','Yuri')]
    for n in range(60):
        names = namesets[n % len(namesets)]
        order = rng.sample(names, 4)
        possible = [('before', a, b) for a in names for b in names if order.index(a)<order.index(b)]
        possible += [('next', order[i], order[i+1]) for i in range(3)]
        possible += [('not', a, b) for a in names for b in range(4) if order.index(a)!=b]
        possible += [('adjacent', order[i], order[i+1]) for i in range(3)]
        rng.shuffle(possible); clues=[]
        for clue in possible:
            clues.append(clue)
            if len(arrangements(names, clues)) == 1: break
        # Remove unnecessary clues; leave a compact puzzle with a unique arrangement.
        for clue in clues[:]:
            trial=clues.copy();trial.remove(clue)
            if len(arrangements(names,trial)) == 1: clues=trial
        solutions=arrangements(names, clues);assert len(solutions)==1
        descriptions=[]
        for op,a,b in clues:
            descriptions.append(f'{a} is before {b}.' if op=='before' else f'{a} is immediately before {b}.' if op=='next' else f'{a} is next to {b}.' if op=='adjacent' else f'{a} is not in position {b+1}.')
        position=n%4; correct=solutions[0][position]
        rows.append(dict(id=f'ordering-v1-{n:03}', kind='ordering', category='Logic', concept=f'ordering-{n}',
                         prompt='Four people stand in a line, in positions 1 to 4. “Before” means a lower-numbered position.\n\n'+'\n'.join(descriptions)+f'\n\nWho is in position {position+1}?',
                         correct=correct,distractors=[a for a in names if a!=correct],
                         explanation='The only arrangement satisfying every clue is:\n'+' → '.join(solutions[0])+f'.\n\nSo {correct} is in position {position+1}. Check each clue against that order.',
                         source='thinksmart-logic-v1',difficulty='stretch',proof=dict(type='ordering',names=names,clues=clues,position=position)))
    scenarios=[('The alarm rings','The beacon flashes','The gate closes'),('The sensor triggers','The light turns on','The bell sounds'),('The parcel arrives','The receipt is printed','The status updates'),('The pump runs','Water flows','The tank fills'),('The key turns','The latch opens','The door swings'),('The test passes','The badge appears','The report is saved'),('The switch is on','The fan runs','The indicator glows'),('The request is approved','The permit is issued','The record is updated')]
    templates=[([('implies',0,1),('value',0,True)],'If the first statement is true, the rule makes the second true. This is a direct implication.'),
               ([('implies',0,1),('value',1,False)],'If the second statement is false, the first must be false too: otherwise the rule would be broken. This is contraposition.'),
               ([('implies',0,1),('implies',1,2),('value',0,True)],'Chain the two implications: the first makes the second true, and the second makes the third true.'),
               ([('or',0,1),('value',0,False)],'At least one of the first two statements is true. Since the first is false, the second must be true.'),
               ([('xor',0,1),('value',0,True)],'Exactly one of the first two statements is true. Since the first is true, the second must be false.'),
               ([('implies',0,1),('implies',1,2),('value',2,False)],'Work backwards: a false third statement rules out the second; a false second rules out the first. This uses contraposition twice.')]
    for s,statements in enumerate(scenarios):
        for t,(rules,reason) in enumerate(templates):
            models=logic_models(rules);assert models
            # Prefer a consequence rather than merely repeating a given fact.
            facts={(r[1],r[2]) for r in rules if r[0]=='value'}
            entailed=[(i,v) for i in range(3) for v in [False,True] if all(m[i]==v for m in models) and (i,v) not in facts]
            answer=rng.choice(entailed)
            other=[(i,v) for i in range(3) for v in [False,True] if not all(m[i]==v for m in models)]
            wrong=rng.sample(other,3)
            def label(literal):return '“'+statements[literal[0]]+'” is '+('TRUE' if literal[1] else 'FALSE')
            descriptions=[]
            for op,a,b in rules:
                if op=='value': descriptions.append(f'“{statements[a]}” is '+('true.' if b else 'false.'))
                elif op=='implies':descriptions.append(f'If “{statements[a]}” is true, then “{statements[b]}” is true.')
                else:descriptions.append(('At least one' if op=='or' else 'Exactly one')+f' of “{statements[a]}” and “{statements[b]}” is true.')
            rows.append(dict(id=f'deduction-v1-{s:02}-{t}',kind='deduction',category='Logic',concept=f'deduction-{s}-{t}',
                             prompt='These are strict rules with no exceptions. If a rule says A implies B, A cannot happen without B. Make no other assumptions.\n\n'+'\n'.join(descriptions)+'\n\nWhich statement MUST be true?',
                             correct=label(answer),distractors=[label(x) for x in wrong],
                             explanation=reason+'\n\nTherefore: '+label(answer)+'.'+('\n\nIf '+statements[0].lower()+', the rule GUARANTEES that '+statements[1].lower()+'. Since “'+statements[1]+'” is false, “'+statements[0]+'” must be false: otherwise this no-exceptions rule would be broken. This differs from wrongly assuming B implies A.' if t==1 else '\n\nA implies B does not mean B implies A. But NOT B does imply NOT A: that is contraposition, which preserves the original rule.'),
                             source='thinksmart-logic-v1',difficulty='stretch',proof=dict(type='deduction',rules=rules,literals=[answer,*wrong])))
    rows.extend(pattern_questions())
    validate(rows)
    return {'version':1,'questions':rows}

def validate(rows):
    ids=set();prompts=set()
    for q in rows:
        key=(q['prompt'],json.dumps(q.get('sequence',[]),sort_keys=True))
        assert q['kind'] in KINDS and q['id'] not in ids and key not in prompts,q['id']
        ids.add(q['id']);prompts.add(key)
        for field in ['id','prompt','correct','explanation','source','concept','category','difficulty']:
            assert isinstance(q[field],str) and q[field].strip() and len(q[field])<=1200,(q['id'],field)
        assert len(q['distractors'])==3 and len(set([q['correct'],*q['distractors']]))==4,q['id']
        assert all(isinstance(x,str) and 0<len(x)<=200 for x in [q['correct'],*q['distractors']]),q['id']
        if q['kind']=='ordering':
            p=q['proof'];solutions=arrangements(p['names'],p['clues']);assert len(solutions)==1 and solutions[0][p['position']]==q['correct']
        if q['kind']=='deduction':
            p=q['proof'];models=logic_models(p['rules']);assert models
            assert [all(m[i]==v for m in models) for i,v in p['literals']]==[True,False,False,False]
    for kind,count in KINDS.items():assert sum(q['kind']==kind for q in rows)>=count*5,kind

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--check',action='store_true');args=parser.parse_args()
    bank=build();data=(json.dumps(bank,ensure_ascii=False,separators=(',',':'))+'\n').encode()
    manifest=(json.dumps({'version':1,'count':len(bank['questions']),'sha256':hashlib.sha256(data).hexdigest()},indent=2)+'\n').encode()
    for name,content in [('bank.json',data),('manifest.json',manifest)]:
        path=ROOT/'app/questions'/name
        if args.check:
            if not path.exists() or path.read_bytes()!=content:raise SystemExit(f'{path.name} differs; regenerate the quiz bank')
        else:path.write_bytes(content)
    print(('Checked' if args.check else 'Built')+f' {len(bank["questions"])} questions; '+', '.join(f'{k}: {sum(q["kind"]==k for q in bank["questions"])}' for k in KINDS))
if __name__=='__main__':main()
