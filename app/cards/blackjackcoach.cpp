#include "blackjackcoach.h"
#include <algorithm>
#include <map>

namespace Cards {
namespace {
struct Total {
    int low = 0;
    bool ace = false;
    int value() const { return ace && low <= 11 ? low + 10 : low; }
    Total add(int p) const { return {low + p, ace || p == 1}; }
};

struct Table {
    // Counts by point value. The unseen pool includes the dealer's hidden card.
    using Pool = std::array<int, 11>;
    Pool pool{0, 4, 4, 4, 4, 4, 4, 4, 4, 4, 16};
    std::map<Pool, BlackjackAdvice> memo;
    const int up, excluded;

    explicit Table(int up) : up(up), excluded(up == 1 ? 10 : up == 10 ? 1 : 0) { --pool[up]; }

    double dealer(Total hand, int remaining, int player) {
        const int total = hand.value();
        if (total >= 17)
            return total > 21 || player > total ? 1 : player == total ? 0 : -1;
        double sum = 0;
        for (int p = 1; p <= 10; ++p) {
            if (!pool[p])
                continue;
            const int ways = pool[p]--;
            sum += ways * dealer(hand.add(p), remaining - 1, player);
            ++pool[p];
        }
        return sum / remaining;
    }

    BlackjackAdvice play(Total hand, int remaining, bool canDouble) {
        // For a fixed starting hand, the remaining counts also identify the player's total.
        if (auto it = memo.find(pool); it != memo.end())
            return it->second;
        BlackjackAdvice result;
        auto &[stand, hit, twice] = result.values;
        const int hidden = remaining - pool[excluded];
        for (int p = 1; p <= 10; ++p) {
            if (!pool[p] || p == excluded)
                continue;
            const int ways = pool[p]--;
            stand += ways * dealer(Total{}.add(up).add(p), remaining - 1, hand.value());
            ++pool[p];
        }
        stand /= hidden;
        if (hand.value() == 21)
            return result;

        for (int p = 1; p <= 10; ++p) {
            if (!pool[p])
                continue;
            // Count possible (draw, hidden card) pairs. Neither the player nor
            // the coach gets to know which eligible card the dealer holds.
            const double chance = double(pool[p]) * (hidden - (p != excluded)) / (hidden * (remaining - 1));
            const Total next = hand.add(p);
            if (next.value() > 21) {
                result.bust += chance;
                hit -= chance;
                twice -= 2 * chance;
                continue;
            }
            --pool[p];
            const auto continuation = play(next, remaining - 1, false);
            ++pool[p];
            hit += chance * continuation.values[continuation.best];
            twice += 2 * chance * continuation.values[0];
        }
        result.best = int(std::max_element(result.values.begin(), result.values.begin() + (canDouble ? 3 : 2))
                          - result.values.begin());
        memo.emplace(pool, result);
        return result;
    }
};
} // namespace

BlackjackAdvice adviseBlackjack(const Hand &visibleHand, int dealerUp) {
    Table table(pip(dealerUp));
    Total total;
    for (int c : visibleHand) {
        total = total.add(pip(c));
        --table.pool[pip(c)];
    }
    return table.play(total, 51 - int(visibleHand.size()), visibleHand.size() == 2);
}

void BlackjackTraining::record(bool right, int seed, int decision) {
    lastAssisted = assisted;
    if (assisted) {
        assisted = false;
        return;
    }
    ++attempts;
    if (right) {
        ++correct;
        best = std::max(best, ++streak);
    } else {
        streak = 0;
        missSeed = seed;
        missDecision = decision;
    }
    recent = (recent + (right ? '1' : '0')).right(10);
}

bool BlackjackTraining::replay(Game &sample) const {
    if (!sample.start("blackjack", missSeed, 1) || missDecision < 0 || missDecision > 10)
        return false;
    // The only play that can lead to another decision is Hit.
    for (int i = 0; i < missDecision; ++i)
        if (!sample.play({1}))
            return false;
    return !sample.finished();
}

QJsonObject BlackjackTraining::save() const {
    return {{"attempts", attempts}, {"correct", correct}, {"streak", streak}, {"best", best},
            {"recent", recent}, {"assisted", assisted}, {"lastAssisted", lastAssisted},
            {"missSeed", missSeed}, {"missDecision", missDecision}};
}

bool BlackjackTraining::restore(const QJsonObject &data) {
    attempts = data["attempts"].toInt(-1);
    correct = data["correct"].toInt(-1);
    streak = data["streak"].toInt(-1);
    best = data["best"].toInt(-1);
    recent = data["recent"].toString();
    assisted = data["assisted"].toBool();
    lastAssisted = data["lastAssisted"].toBool();
    missSeed = data["missSeed"].toInt(-1);
    missDecision = data["missDecision"].toInt(-1);
    Game sample;
    return data["recent"].isString() && data["lastAssisted"].isBool() &&
           attempts <= 100000000 && correct <= attempts && best <= correct && streak <= best && streak >= 0 &&
           recent.size() == std::min(attempts, 10) && recent.count('1') + recent.count('0') == recent.size() &&
           data["assisted"].isBool() && (correct == attempts ? missSeed == 0 && missDecision == 0 : replay(sample));
}
} // namespace Cards
