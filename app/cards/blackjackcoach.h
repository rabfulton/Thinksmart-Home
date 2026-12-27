#pragma once
#include "rules.h"
#include <QJsonObject>

namespace Cards {
struct BlackjackAdvice {
    // Expected net points for Stand, Hit, Double, in Match::twentyOne order.
    std::array<double, 3> values{};
    double bust = 0;
    int best = 0;
};
// Call only for a playable decision, after the initial blackjack check.
BlackjackAdvice adviseBlackjack(const Hand &visibleHand, int dealerUp);

struct BlackjackTraining {
    int attempts = 0, correct = 0, streak = 0, best = 0;
    int missSeed = 0, missDecision = 0;
    bool assisted = false, lastAssisted = false;
    QString recent;

    void record(bool right, int seed, int decision);
    bool replay(Game &sample) const;
    QJsonObject save() const;
    bool restore(const QJsonObject &data);
};
} // namespace Cards
