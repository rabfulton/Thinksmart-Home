#include "rules.h"
#include <algorithm>
#include <random>

namespace Cards {
Hand deck(quint32 seed, int suits) {
    Hand result;
    for (int i = 0; i < (suits ? 104 : 52); ++i)
        result.append(suits ? 13 * (3 - (i / 13) % suits) + i % 13 : i);
    // Fixed shuffle order across host and device standard libraries.
    std::mt19937 random(seed);
    for (int i = result.size() - 1; i > 0; --i)
        result.swapItemsAt(i, random() % (i + 1));
    return result;
}
void Solitaire::deal(const QString &id, quint32 seed, int variant) {
    *this = {};
    columns = id == "freecell" ? 8 : id == "klondike" ? 7 : 10;
    draw = variant;
    auto pack = deck(seed, columns == 10 ? variant : 0);
    for (int i = 0; i < columns; i++) {
        int n = columns == 7 ? i + 1 : columns == 8 ? 6 + (i < 4) : 5 + (i < 4);
        covered[i] = columns == 8 ? 0 : n - 1;
        while (n--)
            piles[i].append(pack.takeLast());
    }
    if (columns != 8)
        piles[10] = pack;
}
bool Solitaire::legal(int from, int at, int to) const {
    if (from < 0 || from >= 16 || to < 0 || to >= 16 || from == to || at < 0 || at >= piles[from].size())
        return false;
    const auto &src = piles[from], &dst = piles[to];
    const int n = src.size() - at, c = src[at];
    if (from < columns) {
        if (at < covered[from])
            return false;
        for (int i = at + 1; i < src.size(); ++i)
            if (rank(src[i - 1]) != rank(src[i]) + 1 ||
                (columns == 10 ? suit(src[i - 1]) != suit(src[i]) : red(src[i - 1]) == red(src[i])))
                return false;
    } else if (n != 1 || !(columns == 8 ? from < 12 : columns == 7 && from >= 11))
        return false;
    if (to >= 12)
        return columns != 10 && to == 12 + suit(c) && rank(c) == dst.size() + 1;
    if (to >= columns)
        return columns == 8 && n == 1 && dst.isEmpty();
    if (columns == 8 && n > 1) {
        int capacity = 1;
        for (int i = 8; i < 12; ++i)
            capacity += piles[i].isEmpty();
        for (int i = 0; i < 8; ++i)
            if (i != to && piles[i].isEmpty())
                capacity *= 2;
        if (n > capacity)
            return false;
    }
    if (dst.isEmpty())
        return columns != 7 || rank(c) == 13;
    return rank(dst.last()) == rank(c) + 1 && (columns == 10 || red(dst.last()) != red(c));
}
bool Solitaire::apply(const Move &m) {
    if (won())
        return false;
    if (m == Move{-1}) {
        auto &stock = piles[10], &waste = piles[11];
        if (columns == 8)
            return false;
        if (columns == 7) {
            if (stock.isEmpty()) {
                if (waste.isEmpty())
                    return false;
                while (!waste.isEmpty())
                    stock.append(waste.takeLast());
            } else
                for (int i = 0; i < draw && !stock.isEmpty(); ++i)
                    waste.append(stock.takeLast());
            return true;
        }
        if (stock.size() < 10)
            return false;
        for (int i = 0; i < 10; ++i)
            if (piles[i].isEmpty())
                return false;
        for (int i = 0; i < 10; ++i)
            piles[i].append(stock.takeLast());
    } else {
        if (m.size() != 3 || !legal(m[0], m[1], m[2]))
            return false;
        auto &src = piles[m[0]];
        piles[m[2]] += src.mid(m[1]);
        src.resize(m[1]);
    }
    for (int i = 0; i < columns; i++) {
        auto &p = piles[i];
        if (columns == 10 && p.size() - covered[i] >= 13 && rank(p.last()) == 1) {
            int n = 1;
            while (n < 13 && p[p.size() - 1 - n] == p.last() + n)
                ++n;
            if (n == 13) {
                piles[11] += p.mid(p.size() - 13);
                p.resize(p.size() - 13);
            }
        }
        if (covered[i] && p.size() == covered[i])
            --covered[i];
    }
    return true;
}
int Solitaire::progress() const {
    if (columns == 10)
        return piles[11].size() / 13;
    int count = 0;
    for (int i = 12; i < 16; ++i)
        count += piles[i].size();
    return count;
}
bool Solitaire::won() const { return progress() == (columns == 10 ? 8 : 52); }
Move Solitaire::hint(bool finish) const {
    Move best;
    int score = 0;
    for (int i = 0; i < 12; ++i) {
        const auto &p = piles[i];
        if (i >= columns && !(columns == 8 || (columns == 7 && i == 11)))
            continue;
        for (int at = i < columns ? covered[i] : p.size() - 1; at < p.size(); ++at) {
            if (at < 0)
                continue;
            int c = p[at];
            for (int j = 0; j < 16; ++j) {
                if (!legal(i, at, j))
                    continue;
                if (j >= 12) {
                    // Avoid burying a card still needed to build a lower opposite-colour run.
                    bool safe = true;
                    for (int s = 0; s < 4; ++s)
                        if (red(13 * s) != red(c) && piles[12 + s].size() < rank(c) - 1)
                            safe = false;
                    if (safe)
                        return {i, at, j};
                }
                if (finish || (j >= columns && j < 12 && i >= columns) ||
                    (j < columns && piles[j].isEmpty() && at == 0 && i < columns))
                    continue;
                int value = j >= 12 ? 50 : j >= columns ? 1 : piles[j].isEmpty() ? 10 : 20;
                if (i < columns && at && at == covered[i])
                    value += 40;
                if (i >= columns)
                    value += 15;
                if (columns == 10 && !piles[j].isEmpty() && suit(piles[j].last()) == suit(c))
                    value += 30;
                if (value > score) {
                    best = {i, at, j};
                    score = value;
                }
            }
        }
    }
    if (!finish && best.isEmpty() && columns != 8) {
        auto trial = *this;
        if (trial.apply({-1}))
            return {-1};
    }
    return best;
}
bool Game::start(const QString &game, int number, int option) {
    if (!ids.contains(game) || number < 1 || number > 999999 ||
        !(option == 1 || (game == "spider" && (option == 2 || option == 4)) ||
          (game == "klondike" && option == 3) || ((game == "hearts" || game == "cribbage") && option == 2)))
        return false;
    *this = {};
    id = game;
    seed = number;
    variant = option;
    if (patience())
        solo.deal(id, seed, variant);
    else
        match.deal(id, seed);
    return true;
}
bool Game::play(const Move &m) {
    if (id.isEmpty() || finished())
        return false;
    if (patience())
        return solo.apply(m);
    if (m == Move{-2} && match.phase == "round") {
        ++match.round;
        match.deal(id, seed + quint32(match.round) * 1000003u);
        return true;
    }
    if (id == "hearts")
        return match.hearts(m, variant == 2);
    if (id == "cribbage")
        return match.cribbage(m, variant == 2);
    return match.twentyOne(m);
}
bool Game::won() const {
    if (!finished())
        return false;
    if (patience())
        return true;
    if (id == "hearts")
        return match.points[0] == *std::min_element(match.points.cbegin(), match.points.cend());
    if (id == "cribbage")
        return match.points[0] >= 121;
    return match.points[0] > 0;
}
} // namespace Cards
