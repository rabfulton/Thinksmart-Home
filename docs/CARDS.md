# Cards

In **Settings → Pages & modules → Add application**, select **Cards** and
choose an existing widget page with a free slot or a full page. Apply and
restart. All six games use the touchscreen and run offline. They need no
controller, account or additional packages.

| Game picker | FreeCell |
| --- | --- |
| ![Six card games](screenshots/cards.png) | ![FreeCell deal 42](screenshots/cards-freecell.png) |

Choose a game to start or resume in full screen. **Back** returns to the
picker and brings back the dashboard tabs. Tap **?**
for the rules and your results, the lock to keep the display awake during
play, or the gear to change the table, card backs and four-colour suits.
**New…** lets you change the rules before replacing a game.

| Game | How to play |
| --- | --- |
| FreeCell | Use the four free cells to uncover aces. Build each suit up in the top right. |
| Klondike | Tap the deck to draw one or three cards. Tap the empty deck to recycle. Only kings can fill empty columns. |
| Spider | Choose one, two or four suits. Complete eight suited runs from king to ace. Fill every column before dealing a row. |
| Hearts | Select three cards to pass when prompted. Play against three local opponents and aim for the lowest score. |
| Blackjack | Hit, stand or double down against a dealer who stands on soft 17. Each hand uses practice points. |
| Cribbage | Choose two discards, peg up to 31 and count hands and crib. Race one local opponent to 121. |

In solitaire, drag a card or run, or tap the source and then a highlighted
destination. While dragging, the gold outline shows where the card will land.
If you miss, tap a highlighted pile to complete the move. Tap a selected
card again to send it home when possible.

**Hint** suggests a legal move. **Auto** moves safe cards home
in FreeCell and Klondike. Undo and redo are available during play. Under
**New…**, enter a deal number from 1 to 999999 or use ↻ to replay the current
deal. Use the same game and rule settings on another device to play the same
deal. Deal numbers are specific to ThinkSmart Home.

Hearts and Cribbage offer Easy and Standard opponents under **New…**.
Only legal cards can be played. Opponents pause when you leave the game
or turn off the screen.

## Backup and recovery

Each device keeps its own progress and results in
`~thinksmart/.local/share/ThinkSmart/Home/cards/`. Back up this directory
before downgrading. If a save cannot be read, the app leaves it untouched.
Stop the dashboard, move the affected JSON file aside, and restart to begin
a fresh game. Restore the backup while the dashboard is stopped.

Before installing an older dashboard without Cards support, remove Cards in
Pages & modules and remove the `cards` key and placements from the installed
device and dashboard configurations. Older dashboards reject unknown IDs.
