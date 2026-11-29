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
        quota={'synonym':2,'antonym':2,'definition':2,'context':4,'usage':3,'connection':3,'ordering':1,'deduction':1,'pattern':2}
        self.assertEqual(sum(quota.values()),20)
        self.assertEqual(len({q['id'] for q in QUESTIONS}),len(QUESTIONS))
        for kind,count in quota.items():self.assertGreaterEqual(sum(q['kind']==kind for q in QUESTIONS),count*5)
        for q in QUESTIONS:
            self.assertEqual(len({s.casefold() for s in [q['correct'],*q['distractors']]}),4,q['id'])
            self.assertTrue(q['explanation'].strip(),q['id']);self.assertTrue(q['source'],q['id'])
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
            if q['kind']!='deduction':continue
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
