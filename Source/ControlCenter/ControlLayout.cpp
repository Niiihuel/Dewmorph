//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "ControlCenter/ControlLayout.h"
#include <algorithm>
#include <sstream>

namespace dewmorph {
namespace {

constexpr const char *headerName = "HeaderIcons";

std::string panelName(Control control, size_t panel) {
    return keptName(control) + (panel ? std::to_string(panel + 1) : "");
}

} // namespace

ControlPlaces emptyPanel() {
    ControlPlaces places;
    for (const Control control : allControls) {
        // No width is one of its own, so it has the one that it has at first.
        places[control] = {.width = 0, .isRemoved = true};
    }
    return places;
}

bool isEmptyPanel(const ControlPlaces &places) {
    return std::ranges::all_of(places, [](const auto &each) { return each.second.isRemoved; });
}

std::vector<HeaderPlace>
mergedHeader(const std::vector<HeaderPlace> &before, const std::vector<HeaderPlace> &now) {
    std::vector<HeaderPlace> merged = now;
    // After the one that it was after, or the first.
    auto place = merged.begin();
    for (const HeaderPlace &each : before) {
        const auto same = std::ranges::find(merged, each.name, &HeaderPlace::name);
        place = std::next(same == merged.end() ? merged.insert(place, each) : same);
    }
    return merged;
}

std::vector<HeaderPlace> wholeHeader(const std::vector<HeaderPlace> &kept) {
    // As StatusBar::create adds them.
    static const std::vector<HeaderPlace> usual{
        {"media", false},
        {"screenshot", false},
        {"display", false},
        {"sound", false},
        {"focus", false},
        {"night-shift", false},
        {"dark-mode", false},
        {"bluetooth"},
        {"battery"},
        {"wifi"}
    };
    return mergedHeader(usual, kept);
}

void keep(const ControlLayout &layout, const std::filesystem::path &folder) {
    std::vector<std::pair<std::string, int64_t>> numbers;
    for (size_t panel = 0; panel < layout.panels.size(); ++panel) {
        for (const Control control : allControls) {
            const auto place = layout.panels[panel].find(control);
            numbers.emplace_back(
                panelName(control, panel), place == layout.panels[panel].end() ? 0 : numberOf(place->second)
            );
        }
    }
    std::string header;
    for (const HeaderPlace &each : layout.header) {
        header += (each.isIn ? "+" : "-") + each.name + "\n";
    }
    keep(numbers, folder, {{headerName, header}});
}

ControlLayout keptControlLayout(const std::filesystem::path &folder) {
    ControlLayout layout;
    for (size_t panel = 0; panel < layout.panels.size(); ++panel) {
        ControlPlaces places;
        for (const Control control : allControls) {
            if (const auto place = controlPlace(kept(panelName(control, panel).c_str(), folder))) {
                places[control] = *place;
            }
        }
        if (panel && !isEmptyPanel(places)) {
            // One that was not told of, as those of a later version, is not in it.
            places.merge(emptyPanel());
        }
        if (!panel || !isEmptyPanel(places)) {
            layout.panels[panel] = places;
        }
    }
    std::istringstream header(keptText(headerName, folder));
    for (std::string line; std::getline(header, line);) {
        if (line.size() > 1) {
            layout.header.push_back({line.substr(1), line.front() != '-'});
        }
    }
    return layout;
}

} // namespace dewmorph
