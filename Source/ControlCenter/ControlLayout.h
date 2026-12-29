//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "ControlCenter/ControlGrid.h"
#include "Services/Kept.h"
#include <array>
#include <string>
#include <vector>

namespace dewmorph {

// An icon at the right of the header, by a name that is the same the next time.
struct HeaderPlace {
    std::string name;
    bool isIn = true;

    bool operator==(const HeaderPlace &) const = default;
};

// Where the user has put everything that can be moved. What is not told of is where it is at first.
struct ControlLayout {
    static constexpr size_t mostPanels = 4;

    // The first one is always there. Each of the others is while it has a control.
    std::array<ControlPlaces, mostPanels> panels;
    // From left to right.
    std::vector<HeaderPlace> header;

    bool operator==(const ControlLayout &) const = default;
};

// With all the controls out of it.
ControlPlaces emptyPanel();

// One of the others, that has nothing to show.
bool isEmptyPanel(const ControlPlaces &places);

// The icons as they are `now`, and those of the programs that do not run beside the ones that they were with.
std::vector<HeaderPlace>
mergedHeader(const std::vector<HeaderPlace> &before, const std::vector<HeaderPlace> &now);

// What was kept of the icons of the header, with those that were not told of where they are at first. The
// names of those that the user can take away are all in it.
std::vector<HeaderPlace> wholeHeader(const std::vector<HeaderPlace> &kept);

void keep(const ControlLayout &layout, const std::filesystem::path &folder = keptFolder());

ControlLayout keptControlLayout(const std::filesystem::path &folder = keptFolder());

} // namespace dewmorph
