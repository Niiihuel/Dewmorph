//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace dewmorph {

struct PowerUse {
    // From 0 to 1.
    double charge = 0;
    bool isPluggedIn = false;
    // In seconds, until it is full or empty, or 0 while that is not known.
    int64_t left = 0;
    // Since it was plugged in, or taken out.
    int64_t since = 0;
    // What it had in the last twelve hours: from 0, when they began, to 1, now.
    std::vector<std::pair<double, double>> history{};
};

constexpr int64_t powerSpan = 12 * 3600;

// A moment of a battery as UPower keeps them: when, its percentage, and its state.
struct PowerMoment {
    uint32_t time = 0;
    double charge = 0;
    uint32_t state = 0;
};

// The newest ones are first. Fills what is of them in `power`.
void readHistory(PowerUse &power, const std::vector<PowerMoment> &moments, int64_t now);

// That of the battery of this computer, or none without one. It waits for UPower.
std::optional<PowerUse> readPower(int64_t now);

// The programs that do not let the computer or its screen sleep.
std::set<int> readKeepingAwake();

} // namespace dewmorph
