# 20 Questions

A mixed language and reasoning game inside **Puzzles → 20 Questions**. Each round
has exactly twenty questions, shuffled across nine formats:

| Area | Questions | Formats |
| --- | ---: | --- |
| Vocabulary | 6 | Two synonyms, two antonyms, two definitions |
| Context | 4 | Choose the precise word for a sentence |
| Usage | 3 | British-English grammar, collocations and confused words |
| Connections | 3 | Analogies, categories and double meanings |
| Logic | 4 | One ordering, one deduction and two visual sequences |

The offline bank contains **470 questions**: 104 synonyms, 24 antonyms,
85 definitions, 32 context, 30 usage, 23 connections, 60 ordering and 48 deduction
questions, plus 64 visual patterns. It aims at a mixed upper-intermediate/advanced practice experience,
with some accessible questions. It is not a certified language-level assessment.

## Play and scoring

Choose one of four answers. Each correct answer earns **one point**, for a score
out of **20**. There is no timer or speed bonus. Answers cannot be changed after
submission: the choices disappear and the correct answer and explanation appear. Take
as long as you like to read it, then tap **Next**. After question twenty, tap
**Results** for the round's score and five-category breakdown.

Every new round includes all nine formats. Question and answer order are shuffled;
recently answered questions are deprioritised. Two WordNet questions using the
same sense are avoided within a round when alternatives are available.

**New round** asks before replacing the current one. It keeps previous progress
and best scores. Answers from an unfinished round still count towards lifetime
accuracy, but a round contributes to completed-round counts and best scores only
when its twentieth answer is submitted. Reading the final explanation or Results
again cannot count the round a second time.

## Visual patterns and clear feedback

Two questions in every new round show a sequence of graphical cards and ask you
to select the next card. Patterns combine a count, shape cycle, arrow rotation
or moving corner dot with alternating filled/outline symbols. The prompt states
the rule family so the answer follows a defined pattern rather than an arbitrary
extension. Each question has one matching choice under that family. Native Qt
Quick drawings follow the theme and do not download images or depend on symbol
fonts. Graphical choices also have text descriptions for accessibility.

Question text is larger; touch answers are centred and have no letter prefixes.
After answering, choices disappear and the explanation replaces them, with your
chosen answer retained as text and the correct symbol shown for visual items.

Deduction rules have no exceptions. “A implies B” means A cannot occur without B.
Consequently, NOT B implies NOT A (contraposition): A together with NOT B would
break the rule. This does not mean B implies A. These are logical guarantees,
not real-world claims about whether equipment might fail or events happen later.

Existing saved rounds retain their original two ordering/two deduction balance.
Start **New round** to get the visual questions; scores and progress are kept.

## Practise and progress

**Practise** prioritises questions previously answered incorrectly, while retaining
the same twenty-question balance. Where there are insufficient missed questions
in a format, other questions fill its slots. Standard and practice rounds have
separate best scores. Correcting a missed question removes its revisit flag;
a later mistake restores it.

**Progress** shows lifetime answers, completed rounds, overall and category
accuracy, questions to revisit and questions considered secure. A question is
secure after correct answers on **three separate calendar days** since its last
mistake. Repeated correct answers on one day do not increase that count; a mistake
resets it. A same-day correction clears the revisit flag but does not establish
another secure day. This measures question familiarity, not proof of mastery of
every use of a word.

Progress is local to each device. The exact current questions, shuffled choices,
answers and statistics resume after leaving Puzzles, screen sleep, app restart
or reboot. The shared puzzle screen-awake preference applies here too.

## Sources, quality and resources

The bank reuses the existing pinned Princeton WordNet 3.0 synonym pack for
sense-specific meanings. Definitions and derived questions retain the WordNet
licence. Other wording and logic puzzles are original project material under MIT.
See [question sources and editorial policy](../app/questions/SOURCE),
[third-party notices](../THIRD_PARTY.md) and the game's About → Licences view.

Every ordering puzzle has one complete solution, checked across all 24 possible
orders. Every deduction has exactly one necessarily true answer; each distractor
has a counterexample among the eight truth assignments. Language choices and
explanations also require editorial review: source data and automated checks
alone cannot establish teaching quality. Report ambiguous wording with the prompt
and choices so the item can be revised under a new stable ID.

Only a small generated text bank is bundled. Generation, provenance checks and
exhaustive logic solving happen on the host. There are no new runtime packages,
network calls, cloud accounts, microphone use, timers or background activity.
Question data loads only when the game is selected. Saved history is bounded by
the finite bank, one round and the last 100 answered question IDs.

Earlier saves retain all their original question IDs and answer choices.

The independent save is
`~thinksmart/.local/share/ThinkSmart/Home/puzzles/twentyquestions.json`, written
atomically with private permissions. A malformed save is preserved until the user
explicitly starts a replacement round, at which point a `.invalid` backup is kept.
Existing games' saves and formats are unchanged. A downgrade to an app without this game ignores its file. A downgrade to the
first 20 Questions release needs its pre-upgrade quiz save restored once new
visual rounds have been played; keep a compatible backup. Older apps do not recognise its picker ID and
fall back to Sudoku until another supported game is selected.

## Rebuild and check

```sh
python3 tools/build-twenty-questions.py
python3 tools/build-twenty-questions.py --check
python3 tools/test-twenty-questions.py
```

No download is needed. The generator uses `app/questions/editorial.json` and the
existing WordNet pack. Existing IDs and answers are stable: new or substantively
changed questions must receive new IDs. See [development checks](DEVELOPMENT.md)
for the native engine and real-pointer UI regression tests.
