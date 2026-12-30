//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityRows.h"

namespace dewmorph {

// What the window tells of a resource, in words and in numbers for its charts.
struct ResourceUse {
    struct Fact {
        std::string title;
        std::string value;
    };

    // One of those that make a whole, from 0 to 1.
    struct Part {
        const char *title;
        std::string value;
        double share = 0;
    };

    std::string value;
    std::string detail;
    // Which one the computer has.
    std::string about;
    // For the charts. The disk and the network have two: what comes, and what goes.
    std::vector<double> levels;
    // Six of them, or fewer.
    std::vector<Fact> facts;
    std::vector<Part> parts;
    std::vector<double> cores;
    std::string note;
};

ResourceUse resourceUse(Resource resource, const ComputerUse &use);

// The end of a chart of bytes: the next round number, for its middle to be one too.
double chartEnd(double most);

std::string timeText(double seconds);

} // namespace dewmorph
