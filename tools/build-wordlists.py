#!/usr/bin/env python3
"""Generate pinned offline English game data. Run inside the Qt Docker builder.

First build the pinned en-wl/wordlist checkout with make. This exports small
word lists, never the large source SQLite database. Existing v1 daily answers
are frozen unless --rebuild-answers is explicitly supplied.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import sqlite3
import subprocess

PIN = '1e5b7d3a72f47a71da5d28686c1dd4b397178485'
ROOT = Path(__file__).resolve().parent.parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True, type=Path)
    parser.add_argument('--output', type=Path, default=ROOT/'app/wordlists')
    parser.add_argument('--rebuild-answers', action='store_true')
    args = parser.parse_args()
    revision = subprocess.check_output(['git', '-C', str(args.source), 'rev-parse', 'HEAD'], text=True).strip()
    if revision != PIN:
        raise SystemExit('Use the exact source revision pinned in this script')
    db = sqlite3.connect('file:'+str((args.source/'scowl.db').resolve())+'?mode=ro', uri=True)
    # Upstream recommends size 80 for word games. Level 6 includes acceptable
    # variants; 7-9 are archaic, uncommon or invalid. Accept all English dialects.
    accepted_clause = "size<=80 AND variant_level<=6 AND category='' AND base_pos!='abbr'"
    words = sorted({word for (word,) in db.execute('SELECT DISTINCT word FROM scowl_ WHERE '+accepted_clause) if re.fullmatch('[a-z]{2,15}', word)})
    additions = json.loads((ROOT/'app/wordlists/additions.json').read_text())
    if not isinstance(additions, dict) or not all(re.fullmatch('[a-z]{2,15}', word) and isinstance(source, str) and source.startswith('https://') for word, source in additions.items()):
        raise SystemExit('Vocabulary additions need lowercase words and dictionary source URLs')
    words = sorted(set(words).union(additions))
    policy = json.loads((ROOT/'app/wordlists/answer-policy.json').read_text())
    # Answer selection is deliberately narrower than accepted guesses/bonus words.
    answer_clause = "spelling IN ('_','B','Z') AND region IN ('','GB') AND variant_level<=1 AND category='' AND base_pos!='abbr'"
    candidates = {word for (word,) in db.execute('SELECT DISTINCT word FROM scowl_ WHERE size<=? AND word_id=lemma_id AND '+answer_clause+" AND usage_note NOT LIKE '%vulgar%' AND usage_note NOT LIKE '%offensive%' AND usage_note!='nonstandard'", (policy['maxSize'],)) if re.fullmatch('[a-z]{5}', word)}
    answers = candidates.intersection(words).difference(policy['excluded'])
    # Fixed deterministic shuffle, not alphabetical daily answers.
    answers = sorted(answers, key=lambda word: hashlib.sha256(('thinksmart-wordguess-v1:'+word).encode()).digest())
    out = args.output;out.mkdir(parents=True, exist_ok=True)
    policy_target = out/'answer-policy.json'
    if policy_target.resolve() != (ROOT/'app/wordlists/answer-policy.json').resolve():
        shutil.copyfile(ROOT/'app/wordlists/answer-policy.json', policy_target)
    if (out/'additions.json').resolve() != (ROOT/'app/wordlists/additions.json').resolve():
        shutil.copyfile(ROOT/'app/wordlists/additions.json', out/'additions.json')
    target = out/'wordguess-v1.txt'
    if target.exists() and not args.rebuild_answers:
        existing = target.read_text().splitlines()
        if not set(existing).issubset(words):
            raise SystemExit('Frozen daily answers must remain accepted guesses')
        answers = existing
    if len(words)<100000 or len(answers)<1500:
        raise SystemExit('Unexpectedly small vocabulary; check upstream filters')
    (out/'english-gb.txt').write_text(''.join(word+'\n' for word in words), encoding='ascii')
    target.write_text(''.join(word+'\n' for word in answers), encoding='ascii')
    shutil.copyfile(args.source/'Copyright', out/'LICENSE')
    (out/'SOURCE').write_text('English Speller Database (ESDB, previously SCOWL)\nhttps://github.com/en-wl/wordlist\nRevision: '+PIN+'\nGenerated with tools/build-wordlists.py from source SQLite views.\nShared vocabulary: all English spellings/regions, size <= 80, variant level <= 6, general category, no abbreviations.\nAccepted words: lowercase ASCII, length 2–15; archaic/uncommon/invalid variant levels excluded.\nReviewed additions: additions.json records dictionary references; these extend accepted words only.\nAnswers: British B,Z, variant level <= 1, size <= 35 lemmas, five letters, usage filters and reviewed answer-policy.json exclusions.\nThe v1 answer ordering is frozen for deterministic daily puzzles.\nThese are generated word lists under the upstream permission notice in LICENSE.\nOriginal data is not relabelled as ThinkSmart code.\n')
    manifest = {'version':1,'answerVersion':'wordguess-v1','sourceRevision':PIN,'wordCount':len(words),'fiveLetterCount':sum(len(word)==5 for word in words),'answerCount':len(answers),'files':{name:hashlib.sha256((out/name).read_bytes()).hexdigest() for name in ['english-gb.txt','wordguess-v1.txt','LICENSE','answer-policy.json','additions.json']}}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(json.dumps({key:value for key,value in manifest.items() if key!='files'}))


if __name__ == '__main__':
    main()
