#include "rules.h"
#include <algorithm>

namespace Cards {
namespace {
using Mask = quint64;
Mask bit(int card) { return Mask(1) << card; }
struct Group {
    Mask cards;
    int points;
    bool layoff;
};

// Enumerate short runs as well as long ones. An end card can be more
// valuable in a set, and the same card cannot belong to both.
QList<Group> groups(const Hand &hand, const QList<Hand> &targets) {
    Mask held = 0;
    for (int c : hand)
        held |= bit(c);
    QList<Group> options;
    for (int c : hand) {
        Mask run = 0;
        int value = 0;
        for (int d = c; suit(d) == suit(c) && (held & bit(d)); ++d) {
            run |= bit(d);
            value += pip(d);
            if (d >= c + 2)
                options.append({run, value, false});
        }
    }
    for (int r = 0; r < 13; ++r) {
        Mask set = 0;
        int n = 0;
        for (int c = r; c < 52; c += 13)
            if (held & bit(c)) {
                set |= bit(c);
                ++n;
            }
        if (n >= 3)
            options.append({set, n * pip(r), false});
        if (n == 4)
            for (int c = r; c < 52; c += 13)
                options.append({set ^ bit(c), 3 * pip(r), false});
    }
    // A defence can extend either end of a run by several cards. Include
    // each prefix so the remaining cards may still form a different meld.
    for (const auto &meld : targets) {
        if (rank(meld.first()) == rank(meld.last())) {
            for (int c : hand)
                if (rank(c) == rank(meld.first()))
                    options.append({bit(c), pip(c), true});
            continue;
        }
        for (int step : {-1, 1}) {
            const int end = step < 0 ? meld.first() : meld.last();
            Mask extra = 0;
            int value = 0;
            for (int c = end + step; c >= 0 && suit(c) == suit(end) && (held & bit(c)); c += step) {
                extra |= bit(c);
                value += pip(c);
                options.append({extra, value, true});
            }
        }
    }
    return options;
}

struct Choice {
    int card = -1, left = 101;
};
Choice discard(const Hand &cards, int blocked, bool easy) {
    Choice best;
    int lowest = 100000;
    const auto current = arrangeGin(cards);
    for (int c : cards) {
        if (c == blocked)
            continue;
        Hand remaining = cards;
        remaining.removeOne(c);
        const int left = arrangeGin(remaining).deadwood;
        // Standard keeps close neighbours and pairs when deadwood ties.
        // Easy usually throws the highest unmatched card.
        int cost = left * 100 - pip(c);
        if (easy && left > 0)
            cost = (current.loose.contains(c) ? 0 : 20) - pip(c) + 100;
        else if (!easy)
            for (int d : remaining)
                if (rank(c) == rank(d) || (suit(c) == suit(d) && qAbs(c - d) <= 2))
                    cost += 12;
        if (cost < lowest) {
            lowest = cost;
            best = {c, left};
        }
    }
    return best;
}
} // namespace

GinLayout arrangeGin(Hand cards, const QList<Hand> &targets) {
    std::sort(cards.begin(), cards.end());
    const auto options = groups(cards, targets);
    QList<Group> path, best;
    int high = 0;
    auto visit = [&](auto &&self, int start, Mask used, int points) -> void {
        if (points > high) {
            high = points;
            best = path;
        }
        for (int i = start; i < options.size(); ++i) {
            const auto &g = options[i];
            if (used & g.cards)
                continue;
            path.append(g);
            self(self, i + 1, used | g.cards, points + g.points);
            path.removeLast();
        }
    };
    visit(visit, 0, 0, 0);
    GinLayout result;
    result.loose = cards;
    for (const auto &group : best) {
        Hand meld;
        for (int c : cards)
            if (group.cards & bit(c)) {
                result.loose.removeOne(c);
                meld.append(c);
            }
        if (group.layoff)
            result.laidOff += meld;
        else
            result.melds.append(meld);
    }
    for (int c : result.loose)
        result.deadwood += pip(c);
    return result;
}

void Match::dealGin(const Hand &pack) {
    if (!round)
        dealer = 1;
    else if (knocker >= 0)
        dealer = 1 - dealer;
    turn = 1 - dealer;
    drawn = blocked = knocker = handWinner = -1;
    gain = 0;
    for (int player : {0, 1}) {
        result[player] = {};
        hands[player].clear();
        for (int i = 0; i < 10; ++i)
            hands[player].append(pack[2 * i + (player == dealer)]);
    }
    table = {pack[20]};
    stock = pack.mid(21);
    phase = "offer";
}

void Match::scoreGin(bool knock) {
    phase = "round";
    result[turn] = arrangeGin(hands[turn]);
    const int left = result[turn].deadwood;
    result[1 - turn] = arrangeGin(hands[1 - turn], knock && left ? result[turn].melds : QList<Hand>{});
    if (!knock) {
        message = "Two cards left in the stock. No points this hand.";
        return;
    }
    knocker = turn;
    const int other = result[1 - turn].deadwood;
    const bool undercut = left > 0 && other <= left;
    handWinner = undercut ? 1 - turn : turn;
    const int bonus = !left || undercut ? 25 : 0;
    gain = qAbs(other - left) + bonus;
    points[handWinner] += gain;
    message = QString("%1 %2. %3 − %4%5 = %6 points.")
                  .arg(turn ? "Rival" : "You", !left ? "went gin" : "knocked")
                  .arg(qMax(left, other)).arg(qMin(left, other))
                  .arg(!left ? " + 25 for gin" : undercut ? " + 25 for the undercut" : "").arg(gain);
    if (points[handWinner] >= 100)
        phase = "over";
}

bool Match::gin(const Move &move, bool easy) {
    if (phase == "round" || phase == "over" || (turn && move != Move{-1}))
        return false;
    auto &hand = hands[turn];
    if (phase == "drop") {
        int card;
        bool knock;
        if (turn) {
            const Choice best = discard(hand, blocked, easy);
            card = best.card;
            knock = best.left <= 10;
        } else {
            if (move.size() != 1 && !(move.size() == 2 && move[1] == 1))
                return false;
            card = move.first();
            knock = move.size() == 2;
        }
        if (card == blocked || !hand.contains(card))
            return false;
        if (knock) {
            Hand remaining = hand;
            remaining.removeOne(card);
            if (arrangeGin(remaining).deadwood > 10)
                return false;
        }
        hand.removeOne(card);
        table.append(card);
        drawn = blocked = -1;
        if (knock || stock.size() == 2)
            scoreGin(knock);
        else {
            turn = 1 - turn;
            phase = "draw";
        }
        return true;
    }
    if (move.size() != 1 || (phase != "offer" && phase != "draw" && phase != "stock"))
        return false;
    // Draw stock (0), take the upcard (1) or pass the opening offer (2).
    int action = move.first();
    if (turn) {
        action = phase == "offer" ? 2 : 0;
        if (phase != "stock") {
            Hand trial = hand;
            trial.append(table.last());
            const auto best = discard(trial, table.last(), easy);
            if (best.left < arrangeGin(hand).deadwood && (!easy || !arrangeGin(trial).loose.contains(table.last())))
                action = 1;
        }
    }
    if (phase == "offer" && action == 2) {
        if (turn == dealer)
            phase = "stock";
        turn = 1 - turn;
        return true;
    }
    if (action == 1 && phase != "stock")
        blocked = drawn = table.takeLast();
    else if (action == 0 && phase != "offer")
        drawn = stock.takeLast();
    else
        return false;
    hand.append(drawn);
    phase = "drop";
    return true;
}
} // namespace Cards
