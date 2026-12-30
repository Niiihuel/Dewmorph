//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityRows.h"
#include <deque>

namespace dewmorph {

// What the window tells of a resource, in words and in numbers for its charts.
struct ResourceUse {
    struct Fact {
        std::string title;
        std::string value;
    };

    std::string value;
    // Which one the computer has.
    std::string about;
    // For the chart. The disk and the network have two: what comes, and what goes.
    std::vector<double> levels;
    // Three for each side of the chart.
    std::vector<Fact> facts;
};

// Those of the chart, one for each time.
using Levels = std::deque<std::vector<double>>;

ResourceUse resourceUse(Resource resource, const ComputerUse &use);

// The end of a chart of bytes: the next round number, for its middle to be one too.
double chartEnd(double most);

std::string timeText(double seconds);

} // namespace dewmorph
