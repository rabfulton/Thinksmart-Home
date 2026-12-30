import QtQuick

// Examples use the same card artwork as the table, but never the live hand.
QtObject {
    function chapter(tab, title, rules, faces, question, choices, correct, why) {
        const cards = faces.split(" ").map(face =>
            "♣♦♥♠".indexOf(face.slice(-1))*13 + "A23456789TJQK".indexOf(face[0]))
        return {tab, title, rules, cards, question, choices, correct, why}
    }

    function chapters(game, variant) {
        switch (game) {
        case "freecell": return freecell()
        case "klondike": return klondike(variant)
        case "spider": return spider(variant)
        case "hearts": return hearts(variant)
        case "blackjack": return blackjack()
        case "cribbage": return cribbage(variant)
        default: return []
        }
    }

    function freecell() {
        return [
            chapter("The deal", "Bring all 52 cards home", [
                "One deck lies face up in eight columns. The first four columns have seven cards each and the rest have six. There is no draw pile.",
                "The four spaces at top left are free cells. Each can hold one spare card. The four suit spaces at top right are your home piles, called foundations.",
                "Start each foundation with its ace. Add cards of that suit in order up to the king. Finish all four to win."
            ], "A♥ 2♥ 3♥", "The ace is home. What goes on it next?", ["2 of hearts", "3 of hearts"], 0,
                "Stay in the same suit and go up one rank. The 3 must wait for the 2."),
            chapter("Columns", "Build down, switching colours", [
                "Move the exposed card at the bottom of a column, or take a card out of a free cell. Put it on a card one rank higher in the other colour.",
                "Hearts and diamonds count as red. Spades and clubs count as black, even with four-colour suits. Aces are low. Any card can start an empty column.",
                "Tap a card and a highlighted pile, or drag until the pile turns gold. After a missed drop, tap the destination while the card is selected."
            ], "7♦ 6♦ 6♠", "Which six fits on the 7 of diamonds?", ["6 of diamonds", "6 of spades"], 1,
                "Both sixes are one rank lower. Only the spade changes colour. Try this move on deal 42."),
            chapter("Runs", "Make room for a longer move", [
                "A run goes down by one and alternates colours. Select its highest card to move it and everything below it together.",
                "You need enough space to do the same move one card at a time. Start with one card and add one for each empty free cell.",
                "Double that limit for each spare empty column. Leave out the column you are moving to. A long run can go to an empty column if it fits this limit."
            ], "9♣ 8♥ 7♠ 6♦", "Two free cells and no spare columns. Can all four move together?", ["Yes", "No"], 1,
                "Two cells let you park two cards and move a third. One spare column would double that limit to six."),
            chapter("Home", "Know when to send a card up", [
                "Tap a selected card again to send it home when legal. A card placed there stays there unless you undo the move.",
                "Auto sends cards home only when both opposite-colour piles have reached the rank just below. This keeps useful building cards available.",
                "Hint suggests a move. Undo and Redo let you retrace your play. To replay the current deal from the start, choose New… then ↻ and Deal."
            ], "4♥ 5♥ 4♣ 3♠", "These are the home piles and your 5. Will Auto send the 5 home?", ["Yes", "No"], 1,
                "Spades have reached only 3. Auto keeps the 5 available for the 4 of spades, even though you could send it home yourself.")
        ]
    }

    function klondike(draw) {
        return [
            chapter("The deal", "Uncover the hidden cards", [
                "Deal one deck into seven columns with one to seven cards. Only the bottom card of each starts face up. The other 24 cards form the stock at top left.",
                "Move exposed cards to reveal the cards underneath. When the last face-up card leaves a column, its next card turns up automatically.",
                "Win by building four home piles at top right. Each starts with an ace and rises by suit through 2, 3 and so on to king."
            ], "A♣ 2♠ 2♣", "Which two goes home on the ace of clubs?", ["2 of spades", "2 of clubs"], 1,
                "Each home pile uses a single suit. Both cards are black, but only the 2 of clubs belongs here."),
            chapter("Stock", "Play from the waste", [
                "This deal uses Draw "+(draw===3 ? "three" : "one")+". Tap the stock to turn cards onto the waste pile beside it. Choose a different draw size under New….",
                "In Draw three, take three cards or all that remain. Only the top card, shown on the right, can move to a column or home. Playing it uncovers the next one.",
                "Tap the empty stock to turn the waste back over without shuffling. You can recycle as often as you like."
            ], "5♣ A♦ 8♥", "In Draw three, can you take the middle ace straight away?", ["Yes", "No"], 1,
                "The 8 is on top. Move it first to expose the ace. A useful card can be visible but still covered."),
            chapter("Columns", "Build a descending run", [
                "In the columns, go down one rank at a time, alternating red and black. Hearts and diamonds are red, clubs and spades black. An ace is low.",
                "Move one exposed card or a face-up sequence in order. To move a group, start with its highest card. You can also move just the lower part.",
                "Tap the source and a highlighted pile, or drag until the pile turns gold. Only a king or a run starting with a king can fill an empty column."
            ], "K♣ Q♥ J♠", "Can these three move into an empty column together?", ["Yes", "No"], 0,
                "The king leads and the colours alternate. The queen and jack could move together onto a black king, but not into a gap."),
            chapter("Home", "Build each suit up to king", [
                "Move an exposed card home by tapping it and its suit pile, or tap that card twice. Auto sends it home once both opposite colours have the rank below safely home.",
                "You may bring the top card of a home pile back into play if it fits a column. This can give a lower card somewhere to go.",
                "Hint suggests a move or a draw. Use Undo and Redo to revisit a choice. To restart the layout, choose New… then ↻ and Deal."
            ], "8♠ 7♦ 6♣", "The 7 is on top of its home pile. Can it return to the 8?", ["Yes", "No"], 0,
                "The red 7 fits the black 8. That makes a place for the black 6 and may uncover a hidden card.")
        ]
    }

    function spider(suits) {
        return [
            chapter("The deal", "Clear eight complete runs", [
                "Play with 104 cards in ten columns. Four columns start with six cards and six with five. Only the bottom card of each starts face up. The stock holds 50 more.",
                "This deal uses "+(suits===1 ? "one suit" : suits+" suits")+". New… offers one, two or four suits. With fewer suits you get more copies of each card.",
                "Build from king down to ace in a single suit. Each complete exposed run leaves the table automatically. Clear eight runs to win."
            ], "4♠ 3♠ 2♠ A♠", "These are the last four cards of a suited king-to-ace run. What happens?", ["It clears", "It stays"], 0,
                "The whole 13-card run clears. A newly exposed face-down card turns up automatically."),
            chapter("Building", "Stack by rank in any suit", [
                "Place an exposed card on the next higher rank. The suits do not have to match. An ace goes on a 2 and nothing goes on an ace.",
                "Any exposed card can fill an empty column. A king needs an empty column because there is no higher rank.",
                "Tap a card and a highlighted pile, or drag it until the destination turns gold. Try to uncover face-down cards early."
            ], "9♠ 8♥", "In a four-suit deal, can the 8 go on the 9?", ["Yes", "No"], 0,
                "Rank alone decides where a single card can go. The mixed suits matter when you try to move both cards."),
            chapter("Moving runs", "Travel together by suit", [
                "To move several cards together they must step down by one in the same suit. Tap or drag the highest card of the group.",
                "The destination must be empty or one rank above that highest card. Its suit does not matter. There is no free-cell limit.",
                "Use an empty column to separate mixed suits. Rebuild them as matching groups to make longer moves."
            ], "J♥ T♠ 9♠ 8♠", "In this mixed column, what can move together to a gap?", ["All four", "The three spades"], 1,
                "The 10, 9 and 8 form a suited run. The jack fits by rank but must travel separately."),
            chapter("Deal a row", "Plan before adding ten cards", [
                "Tap Deal row to place one face-up card on every column. Five rows are available. You cannot deal with an empty column, so fill every gap first.",
                "A new row can trap a useful sequence. Join suited runs and reveal hidden cards before you deal if you can. There is no recycling.",
                "Use Hint for a suggested move or deal. Undo and Redo work on deals too. Choose New… then ↻ and Deal to start this layout again."
            ], "6♠ 5♠ 4♠", "One column is empty. Can you deal a row now?", ["Deal now", "Fill the gap"], 1,
                "Move the 4 into the gap, or move a longer part of this run. Once all ten columns have cards, you can deal.")
        ]
    }

    function hearts(level) {
        return [
            chapter("Passing", "Aim for the lowest score", [
                "You and three opponents each get 13 cards. Avoid taking hearts and the queen of spades. Your rivals are on "+(level===2 ? "Easy" : "Standard")+". Tap New game… to change difficulty.",
                "Choose three cards to give away. Tap a raised card to change your mind, then tap Pass cards. You receive three cards in return.",
                "Pass left on the first hand, right on the second and across on the third. On the fourth everyone keeps their cards. Then the cycle repeats."
            ], "Q♠ K♠ A♠", "Which card is worth 13 penalty points by itself?", ["Queen", "Ace"], 0,
                "Only the queen of spades costs 13. The king and ace are risky because they can win the trick containing her."),
            chapter("Tricks", "Follow the first suit", [
                "Whoever holds the 2 of clubs after passing plays it first. A trick is one card from each player. Tap a legal card to play it immediately. Dimmed cards must wait.",
                "Follow the suit of the first card if you can. If you have none, you may discard another suit. Avoid point cards on the first trick unless you have no alternative.",
                "The highest card in the suit led takes all four cards and leads next. Aces are high, twos low. No other suit can win."
            ], "5♣ K♣ A♦ 7♣", "Clubs led. Which card wins this trick?", ["King of clubs", "Ace of diamonds"], 0,
                "The ace is higher but it is a diamond. The king is the highest club, so its player takes the trick."),
            chapter("Hearts", "When can you lead a heart?", [
                "Hearts start unbroken. If you lead a trick, choose another suit until someone has played a heart. If all you hold are hearts, you may lead one.",
                "After the first trick, if you cannot follow suit, you can discard a heart. That breaks hearts for everyone for the rest of this hand.",
                "The queen of spades does not break hearts. If one rival has all the points, take a heart yourself to stop them shooting the moon."
            ], "9♦ Q♠ 4♥", "No hearts have been played. With these three cards, can you lead the 4?", ["No", "Yes"], 0,
                "You still have a diamond and a spade. Either can lead, but you must wait to lead the heart."),
            chapter("Scoring", "Count the penalty cards", [
                "Each heart taken costs 1 point. The queen of spades costs 13. All other cards cost zero. Each hand has 13 tricks and 26 points.",
                "Take all 26 points in one hand to shoot the moon. You score zero and each opponent gets 26 instead.",
                "Tap Next hand to continue. When anyone reaches 100 or more after a hand, the lowest total wins. A tie for lowest counts as a win here."
            ], "Q♠ 7♥ A♥ 3♠", "If you take this trick, how many points does it contain?", ["14", "15"], 1,
                "The queen adds 13 and the two hearts add 1 each. The 3 of spades adds nothing.")
        ]
    }

    function blackjack() {
        return [
            chapter("Values", "Beat the dealer without going over 21", [
                "Each hand uses a fresh deck and one practice point. You and the dealer get two cards each. One dealer card stays face down until the hand is settled.",
                "Cards 2 to 10 are worth their number. Jacks, queens and kings are worth 10. Each ace counts as 1, except that one ace counts as 11 when it fits.",
                "A total using an ace as 11 is soft. If another card would put you over 21, the ace drops to 1 automatically."
            ], "A♣ 6♦ 9♥", "You had a soft 17 and drew a 9. What is your total?", ["16", "26"], 0,
                "The ace now counts as 1, so the new total is 1 + 6 + 9. You can keep playing."),
            chapter("Your turn", "Hit, stand or double", [
                "Hit draws one card. Hit again if you want another. Stand keeps your total and gives the dealer a turn.",
                "Double is available only with your first two cards. It doubles the stake to two points, takes exactly one more card and ends your turn.",
                "Reaching 21 ends your turn automatically. Go over 21 and you bust, losing immediately. This table has no splitting, insurance or surrender."
            ], "5♠ 6♦ 3♥", "You doubled on 11 and drew a 3. Can you hit on 14?", ["Yes", "No"], 1,
                "Double commits you to one last card. Even with a total of only 14, the dealer plays next."),
            chapter("Dealer", "The dealer stands on all 17s", [
                "After you finish without busting, the dealer reveals the hidden card, draws below 17 and stops on 17 or more. That includes a soft 17.",
                "If the dealer busts, you win. Otherwise the higher total wins. Equal totals are a push, worth zero, unless one hand has a natural blackjack.",
                "An ordinary win gains the stake and a loss costs the stake. With Double, you win or lose two practice points."
            ], "A♦ 6♠", "The dealer reveals an ace and a 6. What happens?", ["Draw again", "Stand"], 1,
                "The dealer has a soft 17. The ace counts as 11, so the dealer must stop."),
            chapter("Blackjack", "Two cards can beat three", [
                "An ace with a 10, jack, queen or king on the deal is a natural blackjack. The table checks both hands immediately.",
                "A lone player blackjack wins 1½ points. A lone dealer blackjack costs you 1 point. If both have blackjack, the result is a push.",
                "A 21 made by hitting pays the normal stake if it wins. Tap Deal again for a new hand, or turn on Auto deal to start the next hand after three seconds."
            ], "7♦ 4♣ Q♠", "Is this 21 a natural blackjack?", ["No", "Yes"], 0,
                "Seven plus four plus ten makes 21. It took three cards, so the blackjack bonus does not apply."),
            chapter("Coach", "Learn from each decision", [
                "Tap Hint before choosing. Compare Stand, Hit and, on two cards, Double. The highest number earns the most practice points on average, even when every number is negative.",
                "The coach considers every possible draw in a fresh single deck, accounting for visible cards and the initial blackjack check. After a hit it assumes you keep making the best choices.",
                "After the hand, tap Review to revisit each decision. Your result may differ from the average. If the deal settled instantly there were no decisions to review."
            ], "5♠ 6♥", "You have 11 against a dealer 6. Which play earns more on average?", ["Hit", "Double"], 1,
                "No single card can bust 11. Against a 6 the dealer often busts. Doubling earns more from this strong starting hand."),
            chapter("Accuracy", "Train for nine out of ten", [
                "Accuracy is the share of your unaided decisions that chose the highest average score. A correct choice counts even if you lose the hand. A miss breaks your streak even if you win.",
                "Aim for nine correct plays in your last ten. Your accuracy and best streak carry over to the next deal. A hint skips just that decision and leaves your streak alone.",
                "After a miss, compare your choice with the best play. Tap Retry last miss to practise that exact decision again. Practice leaves your score and current hand alone."
            ], "7♠ A♥ 6♥", "You stand on this 14 against a queen and win. Was Stand the best play?", ["Yes", "No"], 1,
                "Hit averages 2.1 more points per 100 hands here. The dealer happened to bust this time, but Hit was the better choice.")
        ]
    }

    function cribbage(level) {
        return [
            chapter("The crib", "Be first to reach 121", [
                "You play one "+(level===2 ? "Easy" : "Standard")+" rival. The pegs show your previous and current scores. The game ends as soon as either player reaches 121. Your rival deals first, then you alternate.",
                "Each player gets six cards. Tap two to give to the dealer’s extra hand, the crib. Tap again to change a pick. Use Show hint to compare discards. To crib confirms your choice.",
                "A starter is turned up after the discards. A jack as starter gives the dealer 2 points immediately. Aces are low and worth 1. Face cards count as 10."
            ], "5♣ K♦", "It is your rival’s deal. Who gets this useful discard?", ["You", "Your rival"], 1,
                "The dealer owns the crib. The 5 and king already make 15 for two points when the crib is counted."),
            chapter("Pegging", "Build a count up to 31", [
                "The non-dealer leads. Take turns tapping one card face up, adding its value to the count. Play if you can, without going past 31. The starter stays out. Tap Show hint for a suggestion.",
                "If no card fits, tap Go. The other player continues while cards fit. At 31 or when neither can play, the count resets. The player who did not play last leads if able.",
                "Exactly 15 or 31 scores 2. The last card below 31 scores 1 when the count ends. There is no extra last point for 31. Continue until both hands are empty."
            ], "T♠ 9♦ 7♥ 5♣", "The count is 26. You play the 5. How many points?", ["2", "3"], 0,
                "The 5 makes exactly 31 for 2 points. The count resets without a last-card bonus."),
            chapter("Combinations", "Score the latest cards", [
                "Match the previous rank for 2 points. Three consecutive cards of one rank score 6 on the third, and four score 12 on the fourth. A king and queen both count 10 but are different ranks.",
                "A run scores its length. Look back from the new card for the longest group of at least three consecutive ranks, in any order, with no repeats or gaps.",
                "Use only cards since the last reset. You can also score 15 or 31 on the same play. Suits have no effect during pegging."
            ], "4♠ 6♦ 5♥", "You play the 5 after 4 and 6. What do you score?", ["3", "5"], 1,
                "The three ranks make a run for 3, even out of order. They also total 15 for 2 more."),
            chapter("Counting", "Count each hand with the starter", [
                "Count the non-dealer’s hand, then the dealer’s, then the crib. All use the same starter. With Trainer on, tap a scoring row to highlight the cards.",
                "Score 2 for every set totalling 15 and 2 for each pair of equal ranks. Cards may count in more than one combination. Three of a kind makes three pairs for 6. Four of a kind makes six pairs for 12.",
                "Runs of three or more score their length. Count only the longest runs, once for each way to make them. A duplicate rank can give two runs."
            ], "2♣ 3♠ 3♥ 4♦ K♣", "With the king as starter, how many runs score?", ["One", "Two"], 1,
                "Each 3 makes a different 2–3–4 run. That is 6 for runs, plus 2 for the pair and 4 for two ways to make 15."),
            chapter("Bonuses", "Look for flushes and jacks", [
                "Four cards of one suit in your hand score 4. If the starter matches too, score 5 instead. In the crib, only a five-card flush scores.",
                "A jack in the hand or crib matching the starter’s suit scores 1 for nobs. This is separate from the 2 points for turning a jack as starter.",
                "The table adds every score automatically. If both players are below 121 after the crib, tap Next hand to switch dealers and continue."
            ], "2♥ 4♥ 7♥ J♥ 9♣", "The club is the starter. How many flush points in the crib?", ["Zero", "Four"], 0,
                "A crib flush needs five cards of one suit. These four hearts would earn 4 flush points in a regular hand.")
        ]
    }
}
