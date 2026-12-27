#pragma once
#include "rules.h"

namespace Cards {
struct BlackjackAdvice {
    // Expected net points for Stand, Hit, Double, in Match::twentyOne order.
    std::array<double, 3> values{};
    double bust = 0;
    int best = 0;
};
// Call only for a playable decision, after the initial blackjack check.
BlackjackAdvice adviseBlackjack(const Hand &visibleHand, int dealerUp);
} // namespace Cards
