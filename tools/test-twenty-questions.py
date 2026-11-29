#!/usr/bin/env python3
"""Independently validate the shipped quiz bank and every logic answer."""
from pathlib import Path
import hashlib
import itertools
import json
import subprocess
import sys
import unittest

ROOT=Path(__file__).resolve().parent.parent
BANK=ROOT/'app/questions/bank.json'
QUESTIONS=json.loads(BANK.read_text())['questions']

class QuizBankTests(unittest.TestCase):
    def test_reproducible(self):
        subprocess.run([sys.executable,str(ROOT/'tools/build-twenty-questions.py'),'--check'],check=True,capture_output=True)
    def test_integrity(self):
        manifest=json.loads((BANK.parent/'manifest.json').read_text())
        self.assertEqual(manifest['count'],len(QUESTIONS));self.assertEqual(manifest['sha256'],hashlib.sha256(BANK.read_bytes()).hexdigest())
    def test_balanced_pool_and_unique_choices(self):
        quota={'synonym':2,'antonym':2,'definition':2,'context':4,'usage':3,'connection':3,'argument':1,'deduction':1,'pattern':2}
        self.assertEqual(sum(quota.values()),20)
        self.assertEqual(len({q['id'] for q in QUESTIONS}),len(QUESTIONS))
        for kind,count in quota.items():self.assertGreaterEqual(sum(q['kind']==kind and not q.get('retired') for q in QUESTIONS),count*5)
        for q in QUESTIONS:
            self.assertEqual(len({s.casefold() for s in [q['correct'],*q['distractors']]}),4,q['id'])
            self.assertTrue(q['explanation'].strip(),q['id']);self.assertTrue(q['source'],q['id'])
    def test_sourced_logic_and_dice_answers(self):
        from fractions import Fraction
        sourced=[q for q in QUESTIONS if q.get('source','').startswith('book:')]
        self.assertEqual(len(sourced),36)
        self.assertEqual(sum(not q.get('retired',False) for q in QUESTIONS),398)
        for q in QUESTIONS:
            if not q.get('retired') and q['kind'] in ['argument','deduction']:
                self.assertTrue(q['source'].startswith('book:'),q['id'])
        for q in sourced:
            r=q['reference'];self.assertEqual(r['licence'],'CC BY 4.0')
            for key in ['originalExercise','publishedAnswer','citation','edition','changes','url','solutionUrl','documentSha256']:self.assertTrue(r[key],q['id'])
            proof=q.get('verification',{})
            if proof.get('type')=='dice':
                outcomes=list(itertools.product(range(1,7),repeat=proof['throws']));face=proof['face'];event=proof['event']
                def wins(o):
                    if event=='not-face':return face not in o
                    if event=='all-face':return all(x==face for x in o)
                    if event=='at-least-one':return face in o
                    if event=='at-most-one':return o.count(face)<=1
                    if event=='doubles':return len(set(o))==1
                    raise ValueError(event)
                result=Fraction(sum(wins(o) for o in outcomes),len(outcomes))
                self.assertEqual(result,Fraction(q['correct']),q['id'])
                self.assertEqual(sum(Fraction(x)==result for x in [q['correct'],*q['distractors']]),1)
            if proof.get('type')=='validity':
                def evaluate(expr, values):
                    if isinstance(expr,str):return values[expr]
                    if expr[0]=='not':return not evaluate(expr[1],values)
                    if expr[0]=='if':return not evaluate(expr[1],values) or evaluate(expr[2],values)
                    raise ValueError(expr)
                valid=True
                for assignment in itertools.product([False,True],repeat=len(proof['variables'])):
                    values=dict(zip(proof['variables'],assignment))
                    if all(evaluate(p,values) for p in proof['premises']) and not evaluate(proof['conclusion'],values):valid=False
                self.assertEqual(valid,proof['valid']);self.assertEqual(r['publishedAnswer'],'Valid' if valid else 'Invalid')
            if proof.get('type')=='age-contradiction':
                self.assertFalse(any(all(age==a for a in proof['ages']) for age in range(121)))
                self.assertTrue(r['publishedAnswer'].startswith('Valid.'))
            if proof.get('type')=='categorical':
                self.assertTrue(all(carrot for man,carrot in itertools.product([False,True],repeat=2) if man and (not man or carrot)))
                self.assertEqual(r['publishedAnswer'],'Valid')
            if proof.get('type')=='cardinality':
                possible=any(g>=proof['giraffesMin'] and m<=proof['martiansMax'] and g<=m for g in range(9) for m in range(9))
                self.assertEqual(possible,proof['possible'],q['id'])
        self.assertNotIn('book-v1-vc-27.7',{q['id'] for q in sourced})

    def test_wordnet_provenance(self):
        source=json.loads((ROOT/'app/wordlists/games/synonyms.json').read_text())['questions'];senses={q['sourceSynset'] for q in source}
        for q in QUESTIONS:
            if q['source'].startswith('wordnet-'):
                self.assertIn(q['source'].split(':',1)[1],senses)
                self.assertIn(q['kind'],['synonym','definition'])
    def test_each_ordering_has_one_full_solution(self):
        for q in QUESTIONS:
            if q['kind']!='ordering':continue
            proof=q['proof'];solutions=[]
            for order in itertools.permutations(proof['names']):
                positions={name:i for i,name in enumerate(order)};valid=True
                for op,a,b in proof['clues']:
                    if op=='before':valid &= positions[a]<positions[b]
                    elif op=='next':valid &= positions[b]-positions[a]==1
                    elif op=='not':valid &= positions[a]!=b
                    elif op=='adjacent':valid &= abs(positions[a]-positions[b])==1
                    else:self.fail(op)
                if valid:solutions.append(order)
            self.assertEqual(len(solutions),1,q['id']);self.assertEqual(solutions[0][proof['position']],q['correct'],q['id'])
    def test_patterns_have_one_answer_under_stated_rules(self):
        for q in QUESTIONS:
            if q['kind']!='pattern':continue
            sequence=q['sequence'];self.assertEqual(len(sequence),4)
            expected=dict(sequence[-1]);expected['filled']=not expected['filled']
            family=q['proof']['family']
            self.assertTrue(all(sequence[i]['filled']!=sequence[i-1]['filled'] for i in range(1,4)))
            if family=='count':
                differences=[sequence[i]['count']-sequence[i-1]['count'] for i in range(1,4)]
                self.assertEqual(len(set(differences)),1);expected['count']+=differences[0]
            elif family=='shape':
                self.assertEqual(len({x['shape'] for x in sequence[:3]}),3)
                self.assertEqual(sequence[3]['shape'],sequence[0]['shape']);expected['shape']=sequence[1]['shape']
            elif family=='turn':
                differences=[(sequence[i]['angle']-sequence[i-1]['angle'])%360 for i in range(1,4)]
                self.assertEqual(len(set(differences)),1);expected['angle']=(expected['angle']+differences[0])%360
            elif family=='corner':
                differences=[(sequence[i]['corner']-sequence[i-1]['corner'])%4 for i in range(1,4)]
                self.assertEqual(len(set(differences)),1);expected['corner']=(expected['corner']+differences[0])%4
            else:self.fail(family)
            self.assertEqual(q['symbols'][q['correct']],expected,q['id'])
            self.assertEqual(sum(symbol==expected for symbol in q['symbols'].values()),1,q['id'])
            self.assertEqual(set(q['symbols']),{q['correct'],*q['distractors']})
            for symbol in [*sequence,*q['symbols'].values()]:
                self.assertIn(symbol['shape'],['circle','square','triangle','diamond','arrow']);self.assertIn(symbol['count'],range(1,6));self.assertIn(symbol['angle'],[0,90,180,270]);self.assertIn(symbol['corner'],range(-1,4))

    def test_deduction_distractors_have_counterexamples(self):
        for q in QUESTIONS:
            if q['kind']!='deduction' or not q.get('retired'):continue
            proof=q['proof'];possible=[]
            for mask in range(8):
                values=[bool(mask & (1<<i)) for i in range(3)];ok=True
                for op,a,b in proof['rules']:
                    if op=='value':ok &= values[a]==b
                    elif op=='implies':ok &= (values[a] is False or values[b] is True)
                    elif op=='or':ok &= bool(values[a] or values[b])
                    elif op=='xor':ok &= values[a]!=values[b]
                    else:self.fail(op)
                if ok:possible.append(values)
            self.assertTrue(possible,q['id'])
            for index,(variable,truth) in enumerate(proof['literals']):
                self.assertEqual(all(v[variable]==truth for v in possible),index==0,q['id'])

if __name__=='__main__':unittest.main()
