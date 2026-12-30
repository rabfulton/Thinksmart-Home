# Cards

All six games run offline in portrait or landscape. You only need the touchscreen.

Cards is off by default. Go to **Settings → Pages & modules → Add application**
and select **Cards**. Choose a widget on a page with a free slot or give Cards
its own page. Tap **Apply & restart**.

| Game picker | FreeCell |
| --- | --- |
| ![Six card games](screenshots/cards.png) | ![FreeCell deal 42](screenshots/cards-freecell.png) |

Choose a game to play in full screen. Tap **Back** to save, return to the
picker and bring back the dashboard tabs. Each game has its own save on this
device. Choose the same game again to pick up where you left off.

Tap **?** during a game to open its full-screen guide. Pick a topic or use
**Next** to work through the rules. Try the example in each chapter and
tap an answer for an explanation. Practice leaves your hand and scores
alone. **Back to game** resumes play, including any waiting opponents.

The lock keeps the display awake during play. The gear lets you change
the table, card backs and four-colour suits.

| FreeCell tutorial | Blackjack correction |
| --- | --- |
| ![How spare cells affect the length of a run](screenshots/cards-guide.png) | ![Comparing Hit and Stand on 14](screenshots/cards-coach.png) |

## Try FreeCell deal 42

1. Open **FreeCell**, tap **New…**, enter **42** and tap **Deal**. This
   replaces your current FreeCell game with the layout shown above.
2. Tap the **6♠** at the bottom of the first column. The green outlines show
   legal destinations. Tap anywhere in the fourth column to put it on the **7♦**.
3. Tap **Undo** and try the same move by dragging the **6♠**. Lift your
   finger when the fourth column turns gold. If you miss and the card stays
   selected, tap the highlighted column to finish the move.

## Choose a game

| Game | How to play |
| --- | --- |
| FreeCell | Use the four free cells to uncover aces. Build each suit up in the top right. |
| Gin Rummy | Build sets and runs against a local rival. Knock with 10 or less deadwood or go gin with zero. First to 100 wins. |
| Spider | Choose one, two or four suits. Complete eight suited runs from king to ace. Fill every column before dealing a row. |
| Hearts | Select three cards to pass when prompted. Play against three local opponents and aim for the lowest score. |
| Blackjack | Hit, stand or double down against a dealer who stands on soft 17. Each hand uses practice points. |
| Cribbage | Choose two discards, peg up to 31 and count hands and crib. Race one local opponent to 121. |

### Solitaire controls

In FreeCell and Spider, tap a card and then a highlighted pile,
or drag the card until the destination turns gold. To move a run, start
with its highest card. Use **Hint** to see a suggested move, or **Undo** and
**Redo** to revisit moves. In FreeCell, tap a selected card
again to send it home when possible. **Auto** sends safe cards home.

To replay a deal, choose **New… → ↻ → Deal**. To play the same layout on
another ThinkSmart, use the same game, rules and deal number (1–999999).
The number reproduces the starting layout. Your moves stay on this device.

### Gin Rummy

Choose **Easy** or **Standard** under **New…**. The non-dealer gets first
choice of the face-up card. Take it or tap **Pass**. If you both pass,
the non-dealer draws from the stock. After that you can draw from either
pile. A face-up card you take must stay in your hand for that turn.

The table groups sets of equal ranks and runs in one suit automatically.
Each needs at least three cards. Aces are low. Gold bars mark unmatched
cards, called deadwood. Tap a card to preview your deadwood after discarding
it. Choose **Discard** to keep playing, **Knock** to end the hand with
10 or less, or **Go gin** with zero.

After a knock, the other player automatically lays off any cards that help
by extending the knocker’s groups. The knocker scores the difference in
deadwood if ahead. A tie or lower count for the other player is an undercut,
worth the difference plus 25 to that player. Gin prevents layoffs and earns
the other hand’s deadwood plus 25. If only two stock cards remain after a
regular discard, the hand scores nothing and the same player deals again.

### Hearts and Cribbage

Choose **Easy** or **Standard** under **New game…** in Hearts or **New…** in Cribbage.
When passing or discarding, tap a raised card to deselect it before
choosing **Pass cards** or **To crib**.
During play, tap a legal card to play it immediately. Opponents pause when
you leave the game or turn off the screen.

In Hearts, taking all 13 hearts and the queen of spades shoots the moon.
You get zero points and each rival gets 26. Standard opponents may keep a
high heart to break a sweep. You can do the same.

### Cribbage trainer

Tap **Show hint** to see a suggestion outlined in blue. Before discarding,
tap any two cards to compare your choice with the suggestion. Each average
is the score of the four cards you keep across all 46 possible starters.
The trainer also considers a pair or fifteen the two discards already
make for the dealer. Other crib points depend on unseen cards.

During pegging, **Show hint** suggests a legal card and explains what it
does to the count. You still choose which card to play.

After pegging, tap **Count** to score the non-dealer’s hand, then the
dealer’s hand, then the dealer’s crib. Each uses the same starter card.
Tap a scoring combination to highlight its cards and see how it works.
For example, 4, 5 and 6 earn 2 points for making 15 and another 3 for the
run. Both appear in the list. Three of a kind appears once for 6 points
and four of a kind once for 12. Tap either to see how the pairs add up.
Scroll to see longer lists.

The trainer starts on. Tap **Trainer on** for the compact view or
**Trainer off** to bring the breakdown back. The game remembers your choice.

### Blackjack trainer

Choose **Stand**, **Hit** or **Double** at the bottom of the table.
Tap **Auto deal off** above the cards to turn on automatic dealing.
Each result stays up for three seconds. Tap **Deal again** to skip the
wait, or **Auto deal on** to switch back to manual dealing. The table
remembers your choice. The countdown restarts when you close a review,
correction or other dialog, or wake the screen.

**Accuracy** measures how often you choose the best play without a hint.
Aim for nine correct decisions in the last ten. A miss breaks your streak
and shows the better play, even if you won the hand. A correct play builds
your streak even if you lost. Your score carries across deals and restarts.

Use **Retry last miss** to try the same decision with the original cards.
Retries and hinted decisions leave your accuracy and streak unchanged.
The next decision after a hit counts again.

Tap **Hint** before playing to compare **Stand**, **Hit** and, on your
first two cards, **Double**. The coach shows average net practice points
per 100 hands from the same position. Pick the highest value, even if all
three are negative. In the example above, you have 14 against
a queen. Hit averages −50.8 points and Stand averages −52.9. Hitting
loses less on average even though you can bust.

Tap **Review** before dealing again to step through your choices. Each
comparison uses only the cards visible at the time and the initial check
for blackjack. It assumes optimal play after a hit. An instant blackjack
leaves no decisions to review. Hints and reviews never play a card for you.

## Backup and recovery

Each device keeps its own progress and results in
`~thinksmart/.local/share/ThinkSmart/Home/cards/`. Back up this directory
before downgrading. If a save cannot be read, the app leaves it untouched.
Stop the dashboard, move the affected JSON file aside, and restart to begin
a fresh game. Restore the backup while the dashboard is stopped.

This version can resume older Hearts games. Older dashboards cannot read
new Standard Hearts saves.

Before installing an older dashboard without Cards support, remove Cards in
Pages & modules and remove the `cards` key and placements from the installed
device and dashboard configurations. Older dashboards reject unknown IDs.
