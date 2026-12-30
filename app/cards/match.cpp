#include "rules.h"
#include <algorithm>
namespace Cards {
namespace {
int high(int c) { return rank(c) == 1 ? 14 : rank(c); }
int penalty(int c) { return c == 50 ? 13 : suit(c) == 2 ? 1 : 0; }
int sum(const Hand &h) {
    int n = 0;
    for (int c : h)
        n += pip(c);
    return n;
}
void sortHand(Hand &h) {
    std::sort(h.begin(), h.end(),
              [](int a, int b) { return suit(a) == suit(b) ? high(a) < high(b) : suit(a) < suit(b); });
}
bool validSelection(Hand cards, const Move &m, int n) {
    if (m.size() != n)
        return false;
    for (int c : m)
        if (!cards.removeOne(c))
            return false;
    return true;
}

int highHeart(const Hand &cards) {
    int guard = -1;
    for (int c : cards)
        if (suit(c) == 2 && high(c) >= 11 && (guard < 0 || high(c) > high(guard)))
            guard = c;
    return guard;
}

// Only use the public trick, scores and this player's legal cards. A single
// point in a second pile ends the threat, whoever is attempting the sweep.
int defendMoon(const Match &match, const Hand &options) {
    int shooter = -1;
    for (int i = 0; i < 4; ++i) {
        if (!match.taken[i])
            continue;
        if (shooter >= 0 || i == match.turn)
            return -1;
        shooter = i;
    }
    if (shooter < 0 || match.taken[shooter] < 3)
        return -1;

    const auto &trick = match.table;
    if (trick.isEmpty())
        return highHeart(options);
    if (match.winner() != shooter)
        return -1;
    if (suit(options.first()) != suit(trick.first())) {
        // Void in the led suit. Withhold the queen and hearts if possible,
        // and keep a high heart to win a later trick.
        auto cost = [](int c) { return 20 * penalty(c) + (suit(c) == 2 ? high(c) : -high(c)); };
        return *std::min_element(options.begin(), options.end(),
                                 [&](int a, int b) { return cost(a) < cost(b); });
    }
    // Don't take a 13-point risk on the strength of a few early hearts.
    if (trick.contains(50) && match.taken[shooter] < 7)
        return -1;
    const int winning = high(trick[(shooter + 4 - match.leader) % 4]);
    int beat = -1;
    for (int c : options) {
        // Risk the queen only when the sweep is close to completion.
        if (high(c) > winning && (c != 50 || match.taken[shooter] >= 10) && (beat < 0 || high(c) > high(beat)))
            beat = c;
    }
    if (beat >= 0)
        return beat;
    // Under an unbeatable lead, save our strongest heart and avoid giving
    // the shooter the queen of spades when we can follow with another card.
    if (suit(trick.first()) == 2 || options.contains(50))
        return options.first();
    return -1;
}
} // namespace
void Match::deal(const QString &id, quint32 seed) {
    auto pack = deck(seed);
    table.clear();
    message.clear();
    turn = 0;
    if (id == "hearts") {
        broken = false;
        taken = {0, 0, 0, 0};
        for (int i = 0; i < 4; ++i) {
            hands[i] = pack.mid(13 * i, 13);
            sortHand(hands[i]);
            if (hands[i].contains(1))
                turn = i;
        }
        phase = round % 4 == 3 ? "play" : "pass";
        leader = turn;
    } else if (id == "gin") {
        dealGin(pack);
    } else if (id == "cribbage") {
        dealer = 1 - round % 2;
        counted = -1;
        scores.clear();
        hands[0] = pack.mid(0, 6);
        hands[1] = pack.mid(6, 6);
        for (auto &h : hands)
            std::stable_sort(h.begin(), h.end(), [](int a, int b) { return rank(a) < rank(b); });
        cut = pack[12];
        crib.clear();
        playedBy.clear();
        last = go = -1;
        phase = "discard";
    } else {
        hands[0] = {pack.takeLast(), pack.takeLast()};
        hands[1] = {pack.takeLast(), pack.takeLast()};
        hands[2] = pack;
        phase = "bet";
        if (blackjack(hands[0]) == 21 || blackjack(hands[1]) == 21)
            settle();
    }
}
bool Match::automatic() const {
    return phase == "collect" || (turn != 0 && (phase == "play" || phase == "peg" || phase == "offer" ||
                                               phase == "stock" || phase == "draw" || phase == "drop"));
}

Hand Match::legalHearts(int player) const {
    Hand candidates = hands[player];
    if (candidates.contains(1))
        return {1}; // Two of clubs opens the first trick.
    if (!table.isEmpty()) {
        Hand follow;
        for (int c : candidates)
            if (suit(c) == suit(table.first()))
                follow.append(c);
        if (!follow.isEmpty())
            return follow;
    }
    Hand allowed;
    for (int c : candidates) {
        if (candidates.size() == 13 && penalty(c))
            continue;
        if (table.isEmpty() && !broken && suit(c) == 2)
            continue;
        allowed.append(c);
    }
    return allowed.isEmpty() ? candidates : allowed;
}
int Match::winner() const {
    int best = 0;
    for (int i = 1; i < table.size(); ++i)
        if (suit(table[i]) == suit(table[0]) && high(table[i]) > high(table[best]))
            best = i;
    return (leader + best) % 4;
}
bool Match::hearts(const Move &m, bool easy) {
    if (phase == "pass") {
        if (!validSelection(hands[0], m, 3))
            return false;
        const int direction[] = {1, 3, 2, 0};
        Hand pass[4];
        pass[0] = m;
        for (int i = 1; i < 4; ++i) {
            auto options = hands[i];
            // Keep one high heart as a stopper instead of passing every ace.
            const int guard = easy || legacyHearts ? -1 : highHeart(options);
            auto risk = [guard](int c) {
                return c == guard ? 0 : high(c) + (suit(c) == 3 && high(c) >= 12 ? 20 : 0) + penalty(c);
            };
            if (!easy)
                std::stable_sort(options.begin(), options.end(),
                                 [&](int a, int b) { return risk(a) > risk(b); });
            pass[i] = options.mid(0, 3);
        }
        for (int i = 0; i < 4; ++i)
            for (int c : pass[i])
                hands[i].removeOne(c);
        for (int i = 0; i < 4; ++i)
            hands[(i + direction[round % 4]) % 4] += pass[i];
        for (int i = 0; i < 4; ++i) {
            sortHand(hands[i]);
            if (hands[i].contains(1))
                turn = i;
        }
        leader = turn;
        phase = "play";
        return true;
    }
    if (phase == "collect" && m == Move{-1}) {
        turn = winner();
        leader = turn;
        for (int c : table)
            taken[turn] += penalty(c);
        table.clear();
        phase = "play";
        if (hands[0].isEmpty()) {
            const int moon = taken.indexOf(26);
            for (int i = 0; i < 4; ++i)
                points[i] += moon < 0 ? taken[i] : (i == moon ? 0 : 26);
            phase = *std::max_element(points.cbegin(), points.cend()) >= 100 ? "over" : "round";
            message = moon < 0 ? "Hand complete" : "Shot the moon! Others take 26.";
        }
        return true;
    }
    if (phase != "play" || m.size() != 1)
        return false;
    const Hand options = legalHearts(turn);
    int c = m.first();
    if (turn) {
        if (c != -1)
            return false;
        c = options.first();
        const int defence = easy || legacyHearts ? -1 : defendMoon(*this, options);
        if (defence >= 0) {
            c = defence;
        } else if (!easy) {
            // Last to play can get rid of a high card on a clean trick without
            // risking a penalty. Otherwise duck or shed penalties when void.
            const bool clean = !legacyHearts && table.size() == 3 &&
                               std::none_of(table.begin(), table.end(), [](int c) { return penalty(c); });
            auto weight = [&](int card) {
                if (table.isEmpty())
                    return -high(card) - penalty(card);
                if (suit(card) != suit(table.first()))
                    return 20 * penalty(card) + high(card);
                const int winning = high(table[(winner() + 4 - leader) % 4]);
                if (clean)
                    return card == 50 ? (winning > 12 ? 100 : -1) : high(card);
                if (high(card) < winning)
                    return 100 + high(card) + penalty(card);
                return -high(card) - penalty(card);
            };
            for (int option : options)
                if (weight(option) > weight(c))
                    c = option;
        }
    } else if (!options.contains(c))
        return false;
    hands[turn].removeOne(c);
    table.append(c);
    if (suit(c) == 2)
        broken = true;
    turn = (turn + 1) % 4;
    if (table.size() == 4)
        phase = "collect";
    return true;
}

int blackjack(const Hand &cards) {
    int n = sum(cards);
    for (int c : cards)
        if (rank(c) == 1 && n <= 11)
            return n + 10;
    return n;
}
void Match::settle() {
    int a = blackjack(hands[0]), b = blackjack(hands[1]);
    bool natural = a == 21 && hands[0].size() == 2;
    bool dealerNatural = b == 21 && hands[1].size() == 2;
    if (a > 21 || (dealerNatural && !natural)) {
        message = a > 21 ? "Bust" : "Dealer blackjack";
        points[0] = -2 * stake;
    } else if (natural && !dealerNatural) {
        message = "Blackjack";
        points[0] = 3;
    } else if (b > 21 || a > b) {
        message = b > 21 ? "Dealer busts" : "You win";
        points[0] = 2 * stake;
    } else if (a == b) {
        message = "Push";
        points[0] = 0;
    } else {
        message = "Dealer wins";
        points[0] = -2 * stake;
    }
    phase = "over";
}
bool Match::twentyOne(const Move &m) {
    if (phase != "bet" || m.size() != 1 || m[0] < 0 || m[0] > 2)
        return false;
    if (m[0] == 2) {
        if (hands[0].size() != 2)
            return false;
        stake = 2;
    }
    if (m[0] != 0)
        hands[0].append(hands[2].takeLast());
    if (m[0] == 1 && blackjack(hands[0]) < 21)
        return true;
    if (blackjack(hands[0]) <= 21)
        while (blackjack(hands[1]) < 17)
            hands[1].append(hands[2].takeLast());
    settle();
    return true;
}

// Enumerate actual cards so duplicate ranks give separate combinations.
// Build detailed rows only for the trainer, never for the rival's discard search.
int countHand(Hand hand, int cut, bool crib, QList<CribScore> *scores) {
    if (scores)
        scores->clear();
    if (hand.size() != 4)
        return 0;
    // Preview the four kept cards before the starter turns up.
    if (cut >= 0)
        hand.append(cut);
    const int n = hand.size();
    int total = 0;
    auto add = [&](const char *kind, int mask, int points) {
        total += points;
        if (!scores)
            return;
        Hand cards;
        for (int i = 0; i < n; ++i)
            if (mask & (1 << i))
                cards.append(hand[i]);
        std::stable_sort(cards.begin(), cards.end(), [](int a, int b) { return rank(a) < rank(b); });
        scores->append({QString::fromLatin1(kind), cards, points});
    };

    int ranks = 0, masks[14] = {}, copies[14] = {};
    for (int i = 0; i < n; ++i) {
        const int r = rank(hand[i]);
        ranks |= 1 << r;
        masks[r] |= 1 << i;
        ++copies[r];
    }
    // Show a single group per rank. Each of its n*(n-1)/2 pairs scores two.
    for (int r = 1; r <= 13; ++r)
        if (copies[r] > 1)
            add("pair", masks[r], copies[r] * (copies[r] - 1));
    int longest = 0, length = 0;
    for (int r = 1; r <= 13; ++r) {
        length = ranks & (1 << r) ? length + 1 : 0;
        longest = qMax(longest, length);
    }
    // A single subset may score in more than one category (e.g. 4, 5, 6).
    for (int mask = 1; mask < (1 << n); ++mask) {
        int value = 0, low = 14, highRank = 0, size = 0, seen = 0;
        bool repeated = false;
        for (int i = 0; i < n; ++i) {
            if (!(mask & (1 << i)))
                continue;
            const int r = rank(hand[i]);
            value += pip(hand[i]);
            ++size;
            low = qMin(low, r);
            highRank = qMax(highRank, r);
            if (seen & (1 << r))
                repeated = true;
            seen |= 1 << r;
        }
        if (value == 15)
            add("fifteen", mask, 2);
        if (!repeated && size >= 3 && size == longest && highRank - low + 1 == size)
            add("run", mask, size);
    }
    const bool flush = std::all_of(hand.cbegin(), hand.cbegin() + 4,
                                   [&](int c) { return suit(c) == suit(hand.first()); });
    if (flush && cut >= 0 && suit(cut) == suit(hand.first()))
        add("flush", 31, 5);
    else if (flush && !crib)
        add("flush", 15, 4);
    for (int i = 0; i < 4; ++i)
        if (cut >= 0 && rank(hand[i]) == 11 && suit(hand[i]) == suit(cut))
            add("nobs", (1 << i) | (1 << 4), 1);
    if (scores)
        std::stable_sort(scores->begin(), scores->end(),
                         [](const CribScore &a, const CribScore &b) { return a.kind < b.kind; });
    return total;
}
int countPlay(const Hand &run, int next, QString *reason) {
    const int value = sum(run) + pip(next);
    int total = (value == 15 || value == 31) ? 2 : 0;
    if (reason)
        *reason = total ? QString("%1 for 2").arg(value) : QString();
    auto bonus = [&](const char *name, int points) {
        if (reason) {
            if (total)
                *reason += " · ";
            *reason += QString("%1 +%2").arg(QString::fromLatin1(name)).arg(points);
        }
        return total + points;
    };
    int same = 1;
    for (int i = run.size() - 1; i >= 0 && rank(run[i]) == rank(next); --i)
        ++same;
    if (same > 1)
        return bonus(same == 2 ? "Pair" : same == 3 ? "Three of a kind" : "Four of a kind", same * (same - 1));
    int mask = 1 << rank(next), low = rank(next), highRank = low, best = 0;
    for (int i = run.size() - 1; i >= 0; --i) {
        int r = rank(run[i]);
        if (mask & (1 << r))
            break;
        mask |= 1 << r;
        low = qMin(low, r);
        highRank = qMax(highRank, r);
        if (highRank - low >= 2 && highRank - low == run.size() - i)
            best = highRank - low + 1;
    }
    return best ? bonus("Run", best) : total;
}
Hand Match::legalCrib(int player) const {
    Hand options;
    for (int c : hands[player])
        if (sum(table) + pip(c) <= 31)
            options.append(c);
    return options;
}
void Match::award(int player, int value) {
    if (value) {
        previous[player] = points[player];
        points[player] += value;
    }
    if (points[player] >= 121)
        phase = "over";
}
// Use only the six dealt cards. Average the keep over every unseen starter
// and credit the pair or fifteen already guaranteed by the two discards.
QList<CribDiscard> cribDiscards(const Hand &hand, bool ownCrib) {
    QList<CribDiscard> choices;
    if (hand.size() != 6)
        return choices;
    for (int i = 0; i < 6; ++i)
        for (int j = i + 1; j < 6; ++j) {
            Hand keep = hand;
            keep.removeAt(j);
            keep.removeAt(i);
            int total = 0;
            for (int c = 0; c < 52; ++c)
                if (!hand.contains(c))
                    total += countHand(keep, c);
            const int a = hand[i], b = hand[j];
            const int crib = rank(a) == rank(b) || pip(a) + pip(b) == 15 ? 2 : 0;
            choices.append({{a, b}, total, crib});
        }
    auto value = [ownCrib](const CribDiscard &d) {
        return d.handTotal + (ownCrib ? 46 : -46) * d.cribPoints;
    };
    // Keep the original deal order for ties so existing games replay identically.
    std::stable_sort(choices.begin(), choices.end(),
                     [&](const CribDiscard &a, const CribDiscard &b) { return value(a) > value(b); });
    return choices;
}
bool Match::cribbage(const Move &m, bool easy) {
    if (phase == "discard") {
        if (!validSelection(hands[0], m, 2))
            return false;
        crib = m;
        for (int c : m)
            hands[0].removeOne(c);
        const Hand pair = easy ? hands[1].mid(0, 2) : cribDiscards(hands[1], dealer == 1).first().cards;
        for (int c : pair)
            hands[1].removeOne(c);
        crib += pair;
        for (int p = 0; p < 2; ++p)
            kept[p] = hands[p];
        turn = 1 - dealer;
        phase = "peg";
        if (rank(cut) == 11) {
            award(dealer, 2);
            message = "Jack cut · dealer +2";
        }
        return true;
    }
    if (phase == "count" && m == Move{-1}) {
        int player = turn == 2 ? dealer : turn;
        table = turn == 2 ? crib : kept[player];
        counted = turn;
        int score = countHand(table, cut, turn == 2, &scores);
        message =
            QString("%1 %2 · +%3").arg(player ? "Rival’s" : "Your", turn == 2 ? "crib" : "hand").arg(score);
        phase = turn == 2 ? "round" : "count";
        turn = turn == dealer ? 2 : dealer;
        award(player, score);
        return true;
    }
    if (phase != "peg" || m.size() != 1)
        return false;
    Hand options = legalCrib(turn);
    int c = m.first();
    if (turn && c != -1)
        return false;
    if (options.isEmpty()) {
        if (c != -1)
            return false;
        go = turn;
        turn = 1 - turn;
        message = go ? "Rival says go" : "You say go";
    } else {
        if (turn) {
            c = options.first();
            if (!easy)
                for (int option : options)
                    if (countPlay(table, option) > countPlay(table, c))
                        c = option;
        } else if (!options.contains(c))
            return false;
        QString reason;
        int score = countPlay(table, c, &reason);
        hands[turn].removeOne(c);
        table.append(c);
        playedBy.append(turn);
        last = turn;
        message = QString("%1 · %2").arg(turn ? "Rival" : "You",
                                          score ? reason : QString::number(sum(table)));
        award(turn, score);
        if (phase == "over")
            return true;
        if (go < 0)
            turn = 1 - turn;
    }
    if (sum(table) == 31 || (legalCrib(0).isEmpty() && legalCrib(1).isEmpty())) {
        if (sum(table) != 31) {
            award(last, 1);
            message += last ? " · Rival +1 last" : " · You +1 last";
        }
        if (phase == "over")
            return true;
        turn = 1 - last;
        go = -1;
        if (hands[0].isEmpty() && hands[1].isEmpty()) {
            phase = "count";
            turn = 1 - dealer;
        } else {
            table.clear();
            playedBy.clear();
        }
    }
    return true;
}
} // namespace Cards
