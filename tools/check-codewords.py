#!/usr/bin/env python3
"""Check existing Codeword boards against the bundled accepted vocabulary."""
from collections import defaultdict
import importlib.util
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main():
    spec = importlib.util.spec_from_file_location('word_games', ROOT/'tools/build-word-games.py')
    games = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(games)
    by_pattern = defaultdict(list)
    for word in (ROOT/'app/wordlists/english-gb.txt').read_text().splitlines():
        if 3 <= len(word) <= 8:
            by_pattern[games.pattern(word)].append(word)
    pack = json.loads((ROOT/'app/wordlists/games/crosswords.json').read_text())
    for puzzle in pack['codeword']:
        try:
            answers = games.solutions(puzzle, puzzle['givens'], by_pattern, budget=10000)
        except TimeoutError:
            raise SystemExit(f"{puzzle['id']}: uniqueness check exceeded its budget") from None
        if len(answers) != 1 or any(k != v for k, v in answers[0].items()):
            raise SystemExit(f"{puzzle['id']}: expected one solution matching the answer grid")
    print(f"All {len(pack['codeword'])} Codeword boards have unique solutions.")


if __name__ == '__main__':
    main()
