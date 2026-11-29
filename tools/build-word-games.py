#!/usr/bin/env python3
"""Build reproducible crossword packs and WordNet synonym questions on the host.

Uses the pinned SCOWL checkout from build-wordlists.py and official WordNet 3.0
database files. No Python, source database or generator runs on the appliance.
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import random
import re
import shutil
import sqlite3
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parent.parent
PIN = '1e5b7d3a72f47a71da5d28686c1dd4b397178485'
WN_SHA = '658b1ba191f5f98c2e9bae3e25c186013158f30ef779f191d2a44e5d25046dc8'
WN_LICENSE_SHA = '7731175a77952e259390b496fab905e57118b8d19ad3a8383c67eee724ff443f'


def pattern(word):
    codes = {}
    return tuple(codes.setdefault(c, len(codes)) for c in word)


def layout(words, rng, side=11, limit=9):
    """Connected criss-cross grid: no touching parallel words or stray runs."""
    grid, directions, placed = {}, {}, []
    for word in words:
        options = [(0, 0, 1, 0)] if not grid else []
        for (x, y), char in list(grid.items()):
            for i, letter in enumerate(word):
                if char == letter:
                    for dx, dy in ((1, 0), (0, 1)):
                        options.append((x-i*dx, y-i*dy, dx, dy))
        rng.shuffle(options)
        best = None
        for x, y, dx, dy in options:
            points = [(x+i*dx, y+i*dy) for i in range(len(word))]
            if (x-dx, y-dy) in grid or (x+len(word)*dx, y+len(word)*dy) in grid:
                continue
            cross, valid = 0, True
            for point, char in zip(points, word):
                px, py = point
                if point in grid:
                    if grid[point] != char or directions[point] & (1 if dx else 2):
                        valid = False
                        break
                    cross += 1
                elif (px+dy, py+dx) in grid or (px-dy, py-dx) in grid:
                    valid = False
                    break
            if not valid or grid and not cross:
                continue
            all_points = list(grid)+points
            xs, ys = zip(*all_points)
            width, height = max(xs)-min(xs)+1, max(ys)-min(ys)+1
            if max(width, height) > side:
                continue
            score = width*height-12*cross+rng.random()
            if best is None or score < best[0]:
                best = (score, x, y, dx, dy, points)
        if best:
            _, x, y, dx, dy, points = best
            for point, char in zip(points, word):
                grid[point] = char
                directions[point] = directions.get(point, 0) | (1 if dx else 2)
            placed.append({'word': word, 'x': x, 'y': y, 'dx': dx, 'dy': dy})
            if len(placed) == limit:
                break
    minx, miny = min(x for x, y in grid), min(y for x, y in grid)
    cols = max(x for x, y in grid)-minx+1
    rows = max(y for x, y in grid)-miny+1
    for slot in placed:
        slot['x'] -= minx
        slot['y'] -= miny
    text = ''.join(grid.get((x+minx, y+miny), '.') for y in range(rows) for x in range(cols))
    return {'columns': cols, 'rows': rows, 'grid': text, 'words': placed}


def solutions(puzzle, given, by_pattern, budget=3000):
    """Count up to two alphabet substitutions, against the accepted vocabulary."""
    domains = [(s['word'], by_pattern[pattern(s['word'])]) for s in puzzle['words']]
    answers, nodes = [], 0

    def visit(todo, mapping):
        nonlocal nodes
        nodes += 1
        if nodes > budget:
            raise TimeoutError
        if not todo:
            answers.append(mapping)
            return
        used = set(mapping.values())
        best = None
        for i, (codes, candidates) in enumerate(todo):
            valid = []
            for word in candidates:
                if all(mapping[c] == v if c in mapping else v not in used for c, v in zip(codes, word)):
                    valid.append(word)
            if not valid:
                return
            if best is None or len(valid) < len(best[1]):
                best = (i, valid)
        i, candidates = best
        codes = todo[i][0]
        rest = todo[:i]+todo[i+1:]
        for word in candidates:
            visit(rest, dict(mapping, **dict(zip(codes, word))))
            if len(answers) >= 2:
                return
    visit(domains, {c: c for c in given})
    return answers


def crossword_packs(common, accepted, rng, count):
    links, codes, seen = [], [], set()
    banks = sorted(w for w in common if len(w) == len(set(w)) == 6)
    rng.shuffle(banks)
    for bank in banks:
        key = ''.join(sorted(bank))
        if key in seen:
            continue
        candidates = [w for w in sorted(common) if 3 <= len(w) <= 6 and len(set(w)) == len(w) and set(w) <= set(bank)]
        rng.shuffle(candidates)
        candidates.sort(key=len, reverse=True)
        puzzle = layout([bank]+[w for w in candidates if w != bank], rng, limit=9)
        if len(puzzle['words']) >= 6:
            puzzle.update(id='links-v1-'+str(len(links)), letters=key)
            links.append(puzzle)
            seen.add(key)
        if len(links) == count:
            break
    by_pattern = defaultdict(list)
    for word in sorted(accepted):
        if 3 <= len(word) <= 8:
            by_pattern[pattern(word)].append(word)
    pool = sorted(w for w in common if 4 <= len(w) <= 8)
    attempts = 0
    while len(codes) < count and attempts < count*40:
        attempts += 1
        words = rng.sample(pool, min(350, len(pool)))
        puzzle = layout(words, rng, limit=9)
        if len(puzzle['words']) < 7:
            continue
        frequency = Counter(puzzle['grid'].replace('.', ''))
        letters = sorted(frequency, key=lambda c: (-frequency[c], c))
        given = letters[:3]
        while len(given) <= 7:
            try:
                results = solutions(puzzle, given, by_pattern)
            except TimeoutError:
                results = []
            if len(results) == 1:
                assert all(k == v for k, v in results[0].items())
                puzzle.update(id='code-v1-'+str(len(codes)), givens=''.join(given))
                codes.append(puzzle)
                break
            alternative = next((r for r in results if any(k != v for k, v in r.items())), {})
            choices = [c for c in letters if c not in given and alternative.get(c, c) != c]
            if not choices:
                choices = [c for c in letters if c not in given]
            if not choices:
                break
            given.append(choices[0])
    if len(links) != count or len(codes) != count:
        raise ValueError(f'Insufficient validated layouts: {len(links)} links, {len(codes)} codewords')
    return {'version': 1, 'letterlinks': links, 'codeword': codes}


def synonym_questions(source, common, rng):
    archive = source/'WNdb-3.0.tar.gz'
    if hashlib.sha256(archive.read_bytes()).hexdigest() != WN_SHA:
        raise ValueError('Use the pinned official WordNet 3.0 database archive')
    with tarfile.open(archive) as contents:
        for name in ('data.noun', 'data.verb', 'data.adj', 'data.adv', 'index.sense'):
            if (source/name).read_bytes() != contents.extractfile('dict/'+name).read():
                raise ValueError('Extracted WordNet files differ from the pinned archive')
    if hashlib.sha256((source/'LICENSE').read_bytes()).hexdigest() != WN_LICENSE_SHA:
        raise ValueError('Use the unmodified official WordNet 3.0 licence')
    synsets, senses, first = {}, defaultdict(set), {}
    for suffix in ('noun', 'verb', 'adj', 'adv'):
        for line in (source/('data.'+suffix)).read_text().splitlines():
            if not line or not line[0].isdigit():
                continue
            head, gloss = line.split('|', 1)
            parts = head.split()
            offset, lexfile, pos, size = parts[:4]
            pos = 'a' if pos == 's' else pos
            n = int(size, 16)
            words = parts[4:4+n*2:2]
            words = [re.sub(r'\([a-z]+\)$', '', w) for w in words]
            synsets[(pos, offset)] = {'words': words, 'definition': gloss.strip(), 'lexfile': lexfile}
            for word in words:
                senses[word].update(words)
    for line in (source/'index.sense').read_text().splitlines():
        key, offset, rank, tags = line.split()
        lemma, rest = key.split('%')
        pos = {'1': 'n', '2': 'v', '3': 'a', '4': 'r', '5': 'a'}[rest[0]]
        if rank == '1' and int(tags) > 0 and lemma in common:
            first[(lemma, pos)] = ((pos, offset), int(tags))
    candidates = sorted(first, key=lambda k: (-first[k][1], k))
    groups = defaultdict(list)
    for word, pos in candidates:
        if 3 <= len(word) <= 12:
            groups[pos].append(word)
    questions, used = [], set()
    for word, pos in candidates:
        key, tags = first[(word, pos)]
        syn = synsets.get(key)
        if word in used or not syn or not 3 <= len(word) <= 12:
            continue
        # Prefer the ordinary meaning of both words, avoiding pairs such as
        # time/clip which share only a less familiar sense of the answer.
        synonyms = [w for w in syn['words'] if w != word and w in common and 3 <= len(w) <= 12 and first.get((w, pos), (None, 0))[0] == key]
        if not synonyms or len(syn['definition']) > 240:
            continue
        correct = sorted(synonyms, key=lambda w: (-first.get((w, pos), (None, 0))[1], w))[0]
        distractors = [w for w in groups[pos] if w not in senses[word] and w not in senses[correct] and w != word and
                       synsets[first[(w, pos)][0]]['lexfile'] != syn['lexfile']]
        if len(distractors) < 3:
            continue
        choices = rng.sample(distractors, 3)
        questions.append({'id': 'syn-v1-'+str(len(questions)), 'word': word, 'correct': correct,
                          'distractors': choices, 'definition': syn['definition'],
                          'partOfSpeech': {'a': 'adjective', 'n': 'noun', 'v': 'verb', 'r': 'adverb'}[pos],
                          'sourceSynset': ':'.join(key)})
        used.add(word)
        if len(questions) == 600:
            break
    if len(questions) < 300:
        raise ValueError('Unexpectedly small synonym bank')
    return {'version': 1, 'questions': questions}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--scowl', type=Path, required=True)
    parser.add_argument('--wordnet', type=Path, required=True)
    parser.add_argument('--output', type=Path, default=ROOT/'app/wordlists/games')
    parser.add_argument('--count', type=int, default=64)
    args = parser.parse_args()
    if subprocess.check_output(['git', '-C', str(args.scowl), 'rev-parse', 'HEAD'], text=True).strip() != PIN:
        raise ValueError('Wrong SCOWL revision')
    db = sqlite3.connect('file:'+str((args.scowl/'scowl.db').resolve())+'?mode=ro', uri=True)
    clause = "spelling IN ('_','B','Z') AND region IN ('','GB') AND variant_level<=1 AND category='' AND base_pos!='abbr'"
    common = {w for (w,) in db.execute('SELECT DISTINCT word FROM scowl_ WHERE size<=35 AND word_id=lemma_id AND '+clause+
              " AND usage_note NOT LIKE '%vulgar%' AND usage_note NOT LIKE '%offensive%' AND usage_note!='nonstandard'") if re.fullmatch('[a-z]{3,12}', w)}
    common -= set(json.loads((ROOT/'app/wordlists/answer-policy.json').read_text())['excluded'])
    accepted = set((ROOT/'app/wordlists/english-gb.txt').read_text().splitlines())
    common &= accepted
    out = args.output
    out.mkdir(parents=True, exist_ok=True)
    packs = crossword_packs(common, accepted, random.Random(2026112901), args.count)
    questions = synonym_questions(args.wordnet, common, random.Random(2026112902))
    for name, obj in [('crosswords.json', packs), ('synonyms.json', questions)]:
        (out/name).write_text(json.dumps(obj, separators=(',', ':'), ensure_ascii=False)+'\n')
    shutil.copyfile(args.wordnet/'LICENSE', out/'LICENSE')
    (out/'SOURCE').write_text('Original crossword layouts: ThinkSmart Home (MIT).\nWord spellings: pinned ESDB/SCOWL '+PIN+'. See ../LICENSE.\n'
        'Synonyms and definitions: Princeton WordNet 3.0, original licence in LICENSE.\n'
        'https://wordnetcode.princeton.edu/3.0/WNdb-3.0.tar.gz\nArchive SHA256: '+WN_SHA+'\n'
        'Generated with tools/build-word-games.py; seed 2026112901 (layouts), 2026112902 (quiz).\n'
        'Common lowercase SCOWL words; synonym pairs share their first tagged sense.\n'
        'Synonym distractors exclude every listed sense of the prompt and answer.\n'
        'Codeword uniqueness checked against the complete bundled 3-8 letter vocabulary, with an injective substitution.\n')
    manifest = {'version': 1, 'letterLinksCount': len(packs['letterlinks']), 'codewordCount': len(packs['codeword']),
                'synonymCount': len(questions['questions']), 'files': {n: hashlib.sha256((out/n).read_bytes()).hexdigest() for n in ['crosswords.json', 'synonyms.json', 'LICENSE']}}
    (out/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    print(json.dumps({**{k: v for k, v in manifest.items() if k != 'files'}, 'bundledBytes': sum(p.stat().st_size for p in out.iterdir() if p.is_file())}))


if __name__ == '__main__':
    main()
