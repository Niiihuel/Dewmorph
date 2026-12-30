//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Calculator/Calculation.h"
#include <cstdint>
#include <filesystem>
#include <vector>

namespace dewmorph {

struct PastCalculation {
    // In seconds since 1970.
    int64_t time = 0;
    Calculation::Record record;

    bool operator==(const PastCalculation &) const = default;
};

// The last one goes first. What is not one of them is left out.
std::vector<PastCalculation> readPast(const std::filesystem::path &file);

// Only the last ones of them are kept.
void writePast(const std::filesystem::path &file, const std::vector<PastCalculation> &past);

// "Today", "Yesterday" or "December 28".
std::string dayText(int64_t time, int64_t now);

} // namespace dewmorph
