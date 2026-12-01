# Puzzles

Enable **Puzzles** in **Settings → Pages & modules → Add application**. All games
work offline with touch controls. The picker lists recently played games first;
the header's Back button returns there. Games save progress separately on each device.

The **lock** button keeps the screen awake while playing. Its preference is
remembered across games and restarts; leaving a game or manually turning off the
screen still allows sleep. **?** or **Help** opens the current game's rules.

Word games accept a broad English vocabulary, including recognised regional and
variant spellings. Generated answers use a smaller, familiar British word list.

| Sudoku | Net |
| --- | --- |
| ![Sudoku](screenshots/puzzles-sudoku.png) | ![Net](screenshots/puzzles-net.png) |

*Demonstration data.*

## Sudoku and Keen

Select a number, then tap a cell. **Pencil** toggles candidate notes; tapping the
same candidate again removes it. **Erase** clears an entry. Starting clues are
fixed. Undo/Redo includes notes. **New…** selects difficulty and confirms before
replacing a game. Sudoku offers four 9 × 9 difficulties; Keen offers 4 × 4 through
9 × 9 boards and defaults to 6 × 6 Easy.

## Word Guess

Find a five-letter word in six guesses. The on-screen keyboard and coloured tiles
show correct positions, misplaced letters and absent letters. Invalid or repeated
words do not spend a turn. **Hint** reveals a letter or its position without
spending a guess. **New** confirms before replacing the current round.

## Letter Links

Make words from six letters, using each letter once per word. Tap letters and
**Enter**, or trace and release. Target words fill the crossword; other valid
words count as bonuses. **Delete** edits your draft, **Shuffle** rearranges the
letter wheel and **Hint** reveals a target word.

## Codeword

Each number represents one letter throughout the crossword. Tap a square, then
choose its letter. A letter can belong to only one number; erase its old assignment
before reusing it. **Check** reports mistakes without giving answers. **Hint**
reveals one code; Undo can reverse it. Given letters cannot be changed.

## Synonyms

Choose the closest meaning from four words. The answer and WordNet definition
appear afterwards; **Next** continues. Your selection and score survive restarts.

## 20 Questions

A mixed language and reasoning round, scored out of **20**, with no timer. Each
correct answer earns one point. Read the explanation, then tap **Next**; after
question twenty, tap **Results** for the category breakdown.

Each new round includes vocabulary, sentence context, British-English usage,
connections, two sourced reasoning/probability questions and two visual patterns.
**Book exercise & answer** shows a sourced item's original exercise, published
answer and attribution. The book material comes from Van Cleave's *Introduction
to Logic and Critical Thinking* and *forall x: Calgary*; our touch choices and
explanations are adaptations. See [sources and licences](../app/questions/SOURCE).
Original language questions have not had independent teacher review.

**Practise** prioritises missed questions and has its own best score. **Progress**
shows overall/category accuracy and questions to revisit. A question becomes
“secure” after correct answers on three separate days since the last mistake;
repeating it today does not advance that count. **New round** keeps past results.
Rounds and progress save automatically. Retired generated logic questions are
excluded from new play; updates preserve completed answers and scores.

## Word Fall

Trace words of 3–15 neighbouring letters, including diagonals. Use a tile once;
backtrack to shorten a selection. Release a drag to submit, or tap letters and
press **Enter**. Accepted words disappear and remaining tiles fall down.
**★** can represent any letter and resolves automatically to a valid word.

| Mode | Goal |
| --- | --- |
| **Normal** | Clear a full board and maximise points; no new tiles arrive. |
| **Endless** | Keep clearing words before a stack reaches the top. Tap Start/Pause; incoming letters gradually speed up. |
| **Titan** | Make the longest word. Score is its letter count; shorter words clear tiles without adding points. No new tiles arrive. |

Normal/Endless score each word using letter values × (length − 2); wildcards
contribute zero letter points. In Titan each wildcard counts as one letter.
Clearing every tile in Normal/Endless adds 50 bonus points, reduced by 10 per
shuffle that round, down to zero. The remaining bonus appears with the tile count.
Each mode keeps its own board and best. **Retry** restores the starting board;
**New** generates another. Both reset the round score and preserve bests.
**Shuffle** rearranges remaining tiles, up to six times per round in each mode.
The button shows the remaining uses; New or Retry resets them. **Undo** restores
the previous turn without refunding shuffle uses. **Help** opens the rules.
Leaving the game or reading Help pauses Endless.

## Net

Rotate tiles to connect every wire to the centre without loops. Select Turn
right/left, then tap. Hold a tile or use Tile lock to prevent rotation. Undo/Redo
includes locks. **New** offers 5 × 5 through 11 × 11 boards and wrapping variants.

## 2048

Swipe to slide tiles. Matching pairs merge once per move. Reach 2048, then keep
playing if you wish. Undo/Redo, the current board and the best score are saved.

## Backups and development

Saves are in `~thinksmart/.local/share/ThinkSmart/Home/puzzles/`; include that
folder in backups. A malformed save is preserved until an explicit replacement.
For downgrade compatibility, restore the matching save with the old binary.

See [Administration](ADMIN.md) for device operations,
[Development](DEVELOPMENT.md#puzzles-and-question-data) for tests/data rebuilding,
and [Third-party notices](../THIRD_PARTY.md) for upstream licences.
