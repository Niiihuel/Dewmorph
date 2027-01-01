//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityRows.h"
#include <deque>

namespace dewmorph {

// What the window tells of a resource under its programs: two lists, and a chart.
struct ResourceUse {
    // The colors of the chart, for the numbers that it is of.
    enum class Tint : uint8_t { None, First, Second };

    struct Fact {
        std::string title;
        std::string value;
        Tint tint = Tint::None;
    };

    std::vector<Fact> facts{};
    std::vector<Fact> others{};
    std::string title{};
    // From 0 to 1, the second one in the first. Or what comes and what goes, as many as they are.
    std::vector<double> levels{};
    bool isOfBoth = false;
    // It has no end: the chart is as high as the most of them.
    bool isOfAny = false;
    // Those of the memory and the energy.
    bool startsWithChart = false;
    // Another chart at the end, of where and how high each point is, from 0 to 1.
    std::string pastTitle{};
    std::vector<std::pair<double, double>> past{};
};

// Those of the chart, one for each time.
using Levels = std::deque<std::vector<double>>;

ResourceUse resourceUse(Resource resource, const ComputerUse &use);

} // namespace dewmorph
