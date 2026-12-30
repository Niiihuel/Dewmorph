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

    // A share of what there is, or of what went through.
    struct Part {
        std::string title;
        std::string value;
        double share = 0;
    };

    std::string value;
    // Which one the computer has.
    std::string about;
    // At the side of the window, where there is little room.
    std::string brief;
    // For the chart. The disk and the network have two: what comes, and what goes.
    std::vector<double> levels;
    std::vector<Fact> facts;
    // Of the second chart: what each core does, or the parts of a ring, with what is in its middle.
    std::string partsTitle{};
    std::vector<double> cores{};
    std::vector<Part> parts{};
    std::string whole{};
};

// Those of the chart, one for each time.
using Levels = std::deque<std::vector<double>>;

ResourceUse resourceUse(Resource resource, const ComputerUse &use);

// The end of a chart of bytes: the next round number, for its middle to be one too.
double chartEnd(double most);

std::string timeText(double seconds);

} // namespace dewmorph
