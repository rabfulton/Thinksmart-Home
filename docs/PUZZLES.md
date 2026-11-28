# Puzzles

The optional **Puzzles** module runs Simon Tatham’s Solo (shown as **Sudoku**), Keen and
Net, plus an original 2048 game, natively inside Qt Quick. It works offline, needs no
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
screen-off and power controls continue to work.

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
`net.save`, `state.json`, `2048.json`), written atomically with private permissions. The
path can be redirected with `THINKSMART_PUZZLES_DIR` for local tests. Damaged files are
kept; an explicitly requested new game archives them as `.invalid`, `.invalid-1`, etc.
before replacing them. Ordinary upgrades preserve this directory.

Build using the normal Docker Qt builder. Focused checks are `puzzles-tests`,
`game2048-tests`, `home-ui-tests puzzlesTouchAndLayout puzzlesNetTouchAndLayout`, and
`display-tests idleInhibitorKeepsAwakeWithoutChangingTimers`. Tests use temporary local
storage and do not contact paid services.

Upstream: <https://www.chiark.greenend.org.uk/~sgtatham/puzzles/>. The in-app help
includes upstream attribution and the complete MIT notice.

2048 rules and persistence are original MIT code in `app/game2048.cpp`; no third-party
2048 code or artwork is imported. `qml/PuzzleSelection.qml` supplies the shared picker
and `qml/Tiles2048Board.qml` supplies the themed swipe board.
