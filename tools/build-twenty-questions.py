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
import re

ROOT = Path(__file__).resolve().parent.parent
KINDS = {'synonym': 2, 'antonym': 2, 'definition': 2, 'context': 4,
         'usage': 3, 'connection': 3, 'argument': 1, 'deduction': 1, 'pattern': 2}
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
    sourced=json.loads((ROOT/'app/questions/sourced-logic.json').read_text())['questions']
    rows.extend(sourced)
    # Historical IDs exist solely to read old scores; runtime replaces unanswered retired items.
    rows.extend(json.loads((ROOT/'app/questions/retired-logic.json').read_text())['questions'])
    rows.extend(pattern_questions())
    validate(rows)
    return {'version':1,'questions':rows}

def validate(rows):
    ids=set();prompts=set()
    for q in rows:
        key=(q['prompt'],json.dumps(q.get('sequence',[]),sort_keys=True))
        assert (q['kind'] in KINDS or q.get('retired')) and q['id'] not in ids and key not in prompts,q['id']
        ids.add(q['id']);prompts.add(key)
        for field in ['id','prompt','correct','explanation','source','concept','category','difficulty']:
            assert isinstance(q[field],str) and q[field].strip() and len(q[field])<=1200,(q['id'],field)
        assert len(q['distractors'])==3 and len(set([q['correct'],*q['distractors']]))==4,q['id']
        assert all(isinstance(x,str) and 0<len(x)<=200 for x in [q['correct'],*q['distractors']]),q['id']
        if q['kind']=='ordering':
            p=q['proof'];solutions=arrangements(p['names'],p['clues']);assert len(solutions)==1 and solutions[0][p['position']]==q['correct']
        if q['kind']=='deduction' and q.get('retired'):
            p=q['proof'];models=logic_models(p['rules']);assert models
            assert [all(m[i]==v for m in models) for i,v in p['literals']]==[True,False,False,False]
    for kind,count in KINDS.items():assert sum(q['kind']==kind and not q.get('retired') for q in rows)>=count*5,kind

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--check',action='store_true');args=parser.parse_args()
    bank=build();data=(json.dumps(bank,ensure_ascii=False,separators=(',',':'))+'\n').encode()
    manifest=(json.dumps({'version':1,'count':len(bank['questions']),'activeCount':sum(not q.get('retired',False) for q in bank['questions']),'sha256':hashlib.sha256(data).hexdigest()},indent=2)+'\n').encode()
    for name,content in [('bank.json',data),('manifest.json',manifest)]:
        path=ROOT/'app/questions'/name
        if args.check:
            if not path.exists() or path.read_bytes()!=content:raise SystemExit(f'{path.name} differs; regenerate the quiz bank')
        else:path.write_bytes(content)
    active=[q for q in bank['questions'] if not q.get('retired')]
    print(('Checked' if args.check else 'Built')+f' {len(active)} active questions; '+', '.join(f'{k}: {sum(q["kind"]==k for q in active)}' for k in KINDS)+f'; {len(bank["questions"])-len(active)} historical records')

if __name__=='__main__':main()
