# Puzzles

The optional **Puzzles** module runs Simon Tatham’s Solo (shown as **Sudoku**), Keen and
Net, plus original 2048, Word Guess, Letter Links, Codeword, Synonyms, Word Fall and 20 Questions games, natively inside Qt Quick. It works offline, needs no
keyboard or controller, and starts disabled. Enable it in **Settings → Pages & modules →
Add application**. Choose a widget on an existing page, a full page, or opening on
request. Enabling it does not change other placements.

| Sudoku · landscape controls | Net · touch rotation and tile locking |
| --- | --- |
| ![Sudoku with number palette and screen-awake control](screenshots/puzzles-sudoku.png) | ![Net with rotation direction and tile-lock controls](screenshots/puzzles-net.png) |

*Example puzzles captured with local test data.*

Opening Puzzles shows a scrollable game picker, ordered by last played. Choosing a game
moves it to the top; that order is saved across restarts. Use the game header’s back
button to return to the picker without losing progress. Merely viewing the picker does
not generate or start a game.

For Sudoku and Keen, select a number, then tap any cells where you want to place it.
**Pencil** toggles small candidate notes; tapping the same number in the same cell
removes that note. **Erase** clears a cell. Starting Sudoku clues cannot be changed.
Undo and redo include pencil notes. The engines mark conflicting entries and detect
completion; the question-mark button explains each game's rules.

Sudoku offers Basic, Intermediate, Advanced and Extreme 9 × 9 boards. Keen offers 4 × 4
and 5 × 5 Easy, 6 × 6 Easy/Normal/Hard, and 9 × 9 Normal. New Keen games default to **6
× 6 Easy**; existing saved games keep their size. **New…** opens the size/difficulty
picker and asks you to start before replacing the current game. Each game keeps its own
puzzle, history, chosen number and pencil setting when switching games or restarting the
dashboard.

In landscape the square board uses the available height, with a wider control column on
its right, larger touch buttons and spacing below the header. In portrait those controls
sit below the board. The media footer is hidden while playing to give the puzzle more
room. Boards and controls use the current dashboard theme.

The header’s **lock** button keeps the screen awake while that puzzle is open,
preventing automatic dimming and sleep without changing your normal timers. It releases
when you return to the picker, leave Puzzles or manually turn the screen off. Manual
screen-off and power controls continue to work. The choice is remembered across
puzzle games and app/device restarts, and is restored when you return to a game.
Switching it off is remembered too. Existing installations start with it off
until you choose otherwise.

## Word Guess

Find a five-letter word in six guesses using the on-screen keyboard. Correct-position
letters use the theme’s secondary colour; letters elsewhere in the answer use its
accent. Dim tiles indicate absent or extra copies of a letter. The keyboard keeps the
best information discovered for each letter. Invalid or repeated guesses do not use a
turn. Guesses are final; deletion edits only the current unsubmitted word.

**New** starts another random word after confirmation, avoiding the last 50 answers.
The answer pool has **1,878 common words**. There are no daily or practice modes and
no date-based resets. Your current guesses, draft and hints resume across restarts.
Earlier daily histories are retained; upgrading resumes the previously selected round
and preserves the other mode’s saved progress.

**Hint** first reveals the position of a letter already discovered; otherwise it reveals
a new letter contained in the answer. Positions count from 1 at the left. Each tap adds
new information, including repeated-letter positions, without spending a guess or
changing your draft. Clues accumulate below the keyboard and update its colours.
Hint is disabled once the round ends or all letter positions are known.

Progress remains separate on each device. The question-mark button explains the
rules; **Licence** shows the original vocabulary notices. The screen-awake toggle and
last-played ordering work as for the other puzzles.

The shared British-English vocabulary contains **127,084 words** of 2–15 letters,
including **6,958 five-letter guesses**. The fixed answer pool uses common five-letter
lemmas and a reviewed exclusion policy, rather than selecting from every accepted guess.
The generated spelling data and notices total about **1.21 MiB**; everything is bundled
in the app. Synonyms adds a small, separately licensed WordNet-derived question bank.

## Letter Links

Fill a connected crossword using six distinct letters. Each letter may be used once
per word and reused in other words. Tap the wheel letters and **Enter**, or trace
through at least three letters and release. **Delete** edits the draft; **Shuffle**
rearranges the wheel. Found words fill their entire slot, revealing crossing letters.
Valid words outside the grid count as bonus finds; repeated words do not count twice.
**Hint** reveals one missing target word. **New** confirms before replacing this game.
The board, draft, found words, bonuses and wheel order save automatically.

## Codeword

Each number represents one letter, consistently throughout the crossword. Tap a square
to highlight every cell with its number, then tap a letter on the keyboard to fill them
all. Each letter can belong to only one number. Erase an old assignment before reusing
its letter; prefilled letters cannot be changed. **Check** reports unassigned or
incorrect letter mappings without revealing their answers. **Undo** restores the
previous assignment; **Hint** supplies one correct code and can also be undone.
The game completes when every used code is correct. **New** confirms before replacing
the board. The code selection, assignments and up to 64 undo turns save automatically.

Letter Links and Codeword share host-generated connected layouts and the same native
Qt Quick board, persistence helpers and vocabulary. There are **64 boards of each**,
with no immediate repeats among the previous ten boards. Codewords normally begin with
three given letters, adding more where needed to ensure one solution under the full
bundled vocabulary. All layouts are at most 11 × 11, with no unintended touching words.
Generation and uniqueness searches run on the host, not the touchscreen UI thread.

## Synonyms

Choose the one valid synonym from four choices. The correct choice and a short
WordNet definition appear afterwards beneath the word in larger text (left pane in
landscape); **Next** gives another question. The question,
shuffled choices, answer, score and recent history save automatically. A choice counts
once; reopening an answered question does not count it again. The previous 50 questions
are avoided. The initial pack has **600 questions** using common words and shared
first meanings; distractors exclude the listed synonyms of both the prompt and answer.
Questions and definitions are derived from Princeton WordNet 3.0 under its original
licence. This is a lexical quiz, not an online dictionary service.

The official WordNet database archive is **10,518,425 bytes downloaded** and its nine
data/index files total **35,336,540 bytes (33.7 MiB)** unpacked. That full database stays
on the build host. Both crossword packs, the synonym questions and their notices add
about **240 KiB** to the existing shared vocabulary before binary resource compression.
No new runtime packages or network service are installed.

## 20 Questions

A mixed twenty-question language and reasoning round, scored out of 20 with no
clock. Nine formats cover vocabulary, sentence context, British-English usage,
connections, sourced reasoning/probability and visual sequences. Larger, centred touch choices disappear after answering to leave room for the explanation. Results
show a category breakdown; Progress tracks accuracy and questions to revisit.
Practise prioritises mistakes and has a separate best score. Pending generated text-logic items are replaced with sourced exercises; completed answers and scores are kept. Exact rounds and
learning progress save automatically; the shared screen-awake preference applies.

The active bank has 398 offline questions, including 36 exercises adapted from open textbooks and adds no runtime dependency or
service. WordNet meanings retain their original licence; book exercises retain CC BY 4.0; original language and visual questions are MIT. Sourced questions show the original exercise and published answer in-game.
See [20 Questions](TWENTY-QUESTIONS.md) for scoring, progress, sources and rebuilding.

## Word Fall

Trace a word of **3–15 letters** on the **8 × 8** board, moving between neighbouring
tiles horizontally, vertically or diagonally. Use each tile once. Tracing uses central tile hit areas, a corner dead zone and directional hysteresis
to separate diagonal strokes from horizontal/vertical neighbours; fast strokes are
interpolated so tiles are not skipped. Drag back over earlier selected tiles to shorten
the selection. You can also tap to build a word and press **Enter**. Tapping a selected
tile removes it and all later letters, keeping the remaining path connected. Release a drag to submit: accepted words disappear,
and the remaining letters fall straight down within their columns. Invalid words do
not change the board or score. The selection shows its points before submitting.
Repeated words are allowed when formed from different tiles.

Ordinary letters use weighted English-text letter frequencies from
[Peter Norvig's corpus analysis](https://www.norvig.com/mayzner.html): E is about
12.49%, Q 0.12%, and A/E/I/O/U together about 38.5%. Each random tile is drawn
independently, so a small board can differ from these averages. The same weights
apply to new boards in both modes and incoming Endless tiles. Starting boards
also include a guaranteed five-letter word to keep them playable, which slightly
affects their overall letter mix. Existing saved boards and Retry retain their
original tiles; Shuffle only rearranges them.

**★ wildcards** can stand for any one letter. They contribute zero letter points
in Normal/Endless and count as one letter in Titan. The
selected word resolves automatically to a valid spelling; if several match,
the first in dictionary order is shown. Word length still includes wildcard
tiles. A selection with no matching word is rejected without spending tiles.
Each starting tile has an independent **3/64 chance (about 4.69%)** of being a
wildcard: Normal and Titan average three per 64-tile board, while the 24-tile Endless start
averages 1.125. Incoming Endless tiles use the same chance. Wildcards are applied
after the guaranteed starting word so all starting tiles have equal chances.
The remaining ordinary tiles retain the English-frequency distribution above.
Hints, Shuffle, Undo and Retry all support wildcards.

**Normal** is the default on first play: start with 64 letters and clear as much of the
board as possible. There are no replacement tiles. **Retry** restores the exact starting
board with a fresh score; **New** generates a different board. Both ask for confirmation
and preserve the best score. If no words remain, Shuffle or Undo can help.

**Endless** starts with three filled rows. Tap **Start** to begin; one new letter falls
into a random column, initially every three seconds. Every 30 seconds of active play
reduces the interval by 0.25 seconds, down to a one-second minimum. Paused/offline time
does not advance difficulty. The saved speed survives reopening and Undo; Retry/New
reset it. A stack reaching the top ends the game.
**Pause**, leaving the game, screen sleep and opening Help pause it. New/Retry confirms
while paused. Falling also waits while a word is being traced, so tiles cannot change
under a finger. Switching modes or reopening the app always leaves Endless paused;
there is no catch-up of missed drops. Normal, Endless and Titan each retain their own board and best score. Renaming Clear to Normal preserves existing progress and best scores.

**Titan** starts with a full 64-tile board and no incoming letters. Make the
longest word you can: the round score is the length of your longest accepted
word, from 3 to 15 letters. A six-letter word sets the score to 6; a subsequent
three-letter word clears space while the score stays 6. Every wildcard counts as
one letter in Titan. Letter point values are hidden in this mode. Undo restores
the earlier round score; Retry/New reset it while keeping Titan's separate best.

The text beneath the controls always explains the selected mode's goal. Hints,
last-word results and errors appear separately so they do not replace that goal.

**Hint** selects an available word; **Enter** clears it. **Shuffle** rearranges only the
remaining letters without adding any, and pauses Endless. **Undo** restores the previous
board and score, including falling-letter turns, and pauses Endless; best scores remain.
Up to 32 turns per mode are saved. All progress saves automatically and works offline.
Word Fall saves use version 3 for the third mode and its length-based scoring.
Existing version-1/2 games load with their original Normal/Endless letters and
scores. Keep a pre-upgrade save backup when rolling back to an app without Titan.

Normal/Endless letter values: A/E/I/L/N/O/R/S/T/U = 1; D/G = 2; B/C/M/P = 3; F/H/V/W/Y = 4;
K = 5; J/X = 8; Q/Z = 10. **Word score = total letter values × (length − 2)**, so
long words and difficult letters earn more. For example, CAT scores 5 and QUIZ scores 44.
Word Fall reuses the existing shared vocabulary and compact prefix lookup; it adds no
dictionary download, external service or runtime package.

## Net

Rotate the tiles so every wire connects to the source in the centre, without closed
loops. Highlighted wires are connected. Select **Turn right** (the default) or **Turn
left**, then tap tiles. Hold a tile for half a second to lock or unlock it, or select
**Tile lock** and tap. Locked tiles are shaded and cannot rotate; Undo/Redo includes
locking. Tile locking is separate from the header’s screen-awake lock. Progress,
selected tap action and last-played ordering are saved.

New Net games start at 5 × 5. The New picker also offers 7 × 7, 9 × 9 and 11 × 11, plus
5 × 5, 7 × 7 and 9 × 9 wrapping boards, where opposite edges connect. Net uses the same
pinned upstream engine, MIT notice and native themed renderer.

## 2048

Swipe the board up, down, left or right. Equal adjacent tiles merge once per move; each
successful move adds one random 2 (90%) or 4 (10%). A blocked swipe does nothing. Merge
to 2048 and keep playing, or start again. Score, best score, board and up to 64
undo/redo turns are saved automatically. Undo preserves the best score; redo restores
the exact previous spawn. The board and tiles follow the dashboard theme. Swiping the
board does not turn dashboard pages.

## Implementation and administration

Pinned upstream C engines and their shared mid-end are included under
`app/third_party/puzzles/`; see its `SOURCE` and `LICENSE`. The adapter is
`app/puzzles.cpp`, with `qml/PuzzlesPage.qml` providing the native touch controls.
Puzzle generation runs on a worker with an independent engine; only completed save bytes
cross back to the UI. No browser, network requests, runtime engine packages, microphone
or background polling are needed. Engines are created only when choosing a game in the
enabled module. Runtime disabling leaves the compiled code in the shared dashboard
binary.

Progress uses upstream save files plus versioned JSON at
`~thinksmart/.local/share/ThinkSmart/Home/puzzles/` (`solo.save`, `keen.save`,
`net.save`, `state.json`, `2048.json`, `wordguess.json`, `letterlinks.json`,
`codeword.json`, `synonyms.json`, `wordfall.json`, `twentyquestions.json`), written atomically with private permissions. The
path can be redirected with `THINKSMART_PUZZLES_DIR` for local tests. Damaged files are
kept; an explicitly requested new game archives them as `.invalid`, `.invalid-1`, etc.
before replacing them. Ordinary upgrades preserve this directory.

Build using the normal Docker Qt builder. Focused checks are `puzzles-tests`,
`game2048-tests`, `wordguess-tests`, `wordgames-tests`, `wordfall-tests`,
`home-ui-tests puzzlesTouchAndLayout puzzlesNetTouchAndLayout puzzlesWordGuessTouchAndLayout puzzlesNewWordGamesTouchAndLayout puzzlesWordFallTouchAndLayout puzzlesWordFallDiagonalJitterAndTapEditing`, and
`display-tests idleInhibitorKeepsAwakeWithoutChangingTimers`. Tests use temporary local
storage and do not contact paid services.

Upstream: <https://www.chiark.greenend.org.uk/~sgtatham/puzzles/>. The in-app help
includes upstream attribution and the complete MIT notice.

2048 rules and persistence are original MIT code in `app/game2048.cpp`; no third-party
2048 code or artwork is imported. `qml/PuzzleSelection.qml` supplies the shared picker
and `qml/Tiles2048Board.qml` supplies the themed swipe board.

## Rebuilding the vocabulary

Data comes from ESDB/SCOWL revision
`1e5b7d3a72f47a71da5d28686c1dd4b397178485` at
<https://github.com/en-wl/wordlist>. Retain `app/wordlists/LICENSE` and `SOURCE`;
this data keeps its original upstream permission notice. Game code is original MIT.
`manifest.json` records counts and SHA256 hashes; the runtime verifies the bundled data.

On the host, check out that exact revision under `build/wordlists-upstream`, then use the
existing Qt Docker builder to run `make -C build/wordlists-upstream` followed by
`python3 tools/build-wordlists.py --source build/wordlists-upstream`. The source database
stays on the build host; only generated text lists are bundled. No dictionary runtime,
Python process or network service is installed on the device.

The generator preserves an existing `wordguess-v1.txt` answer ordering by default. Changing
that ordering requires an intentional new answer version and save compatibility plan;
do not regenerate v1 answers in place for an ordinary app update. `answer-policy.json`
records the commonness cutoff and reviewed exclusions. The reusable `EnglishWords` helper
keeps the general list in one byte buffer with compact offsets for lookups, instead of
allocating a full object dictionary for every game.

## Rebuilding crossword and synonym packs

Run `tools/build-word-games.py --scowl build/wordlists-upstream --wordnet build/wordnet-source`
on the host after the vocabulary setup above. The WordNet source folder must contain
`WNdb-3.0.tar.gz`, its extracted `data.*` and `index.sense`, and the unmodified WordNet
3.0 `LICENSE`. Obtain the database from
<https://wordnetcode.princeton.edu/3.0/WNdb-3.0.tar.gz>; the source distribution at
<https://wordnetcode.princeton.edu/3.0/WordNet-3.0.tar.gz> includes the licence.
The generator verifies the pinned SCOWL revision, WordNet archive hash, extracted data
and licence. See `app/wordlists/games/SOURCE` and `manifest.json` for provenance and
resource hashes. Retain both SCOWL and WordNet notices. Existing v1 pack IDs and content
must remain stable to preserve saved games; publish a new pack version for changed
layouts. `--output` supports a separate reproducibility check directory.
