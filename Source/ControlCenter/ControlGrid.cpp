//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "ControlCenter/ControlGrid.h"
#include <algorithm>
#include <cstdlib>
#include <vector>

namespace dewmorph {
namespace {

// More than any grid has.
constexpr int mostRows = 100;
constexpr int mostHeight = 2;
// Of a place that is taller than one row, in how it is kept.
constexpr int64_t rowNumber = 100'000;

bool overlap(const ControlPlace &one, const ControlPlace &other) {
    return one.column < other.column + other.width && other.column < one.column + one.width &&
           one.row < other.row + other.height && other.row < one.row + one.height;
}

bool isFree(const ControlPlace &place, const std::vector<ControlPlace> &taken) {
    return place.column >= 0 && place.row >= 0 && place.column + place.width <= gridColumns &&
           std::ranges::none_of(taken, [&](const ControlPlace &other) { return overlap(place, other); });
}

// The nearest one to where it is, or the first one. There is always one under the others.
ControlPlace freePlace(ControlPlace place, const std::vector<ControlPlace> &taken) {
    if (isFree(place, taken)) {
        return place;
    }
    int rows = place.row;
    for (const ControlPlace &other : taken) {
        rows = std::max(rows, other.row + other.height);
    }
    std::optional<ControlPlace> best;
    int least = 0;
    for (int row = 0; row <= rows; ++row) {
        for (int column = 0; column + place.width <= gridColumns; ++column) {
            auto candidate = place;
            candidate.column = column;
            candidate.row = row;
            const int across = column - place.column;
            const int down = row - place.row;
            const int distance = place.column == ControlPlace::none ? 0 : across * across + down * down;
            if ((!best || distance < least) && isFree(candidate, taken)) {
                best = candidate;
                least = distance;
            }
        }
    }
    return *best;
}

} // namespace

ControlPlaces arrangeControls(const ControlPlaces &places) {
    ControlPlaces arranged;
    std::vector<ControlPlace> taken;
    for (const bool hasPlace : {true, false}) {
        for (const auto &[control, place] : places) {
            if (!place.isRemoved && (place.column != ControlPlace::none) == hasPlace) {
                taken.push_back(arranged[control] = freePlace(place, taken));
            }
        }
    }
    return arranged;
}

ControlPlaces moveControl(ControlPlaces places, Control control, const ControlPlace &to) {
    const auto old = places.find(control);
    const auto from = old == places.end() ? to : old->second;
    places[control] = to;
    std::vector<ControlPlace> taken{to};
    std::vector<ControlPlace *> moved;
    for (auto &[other, place] : places) {
        if (other != control) {
            if (overlap(place, to)) {
                moved.push_back(&place);
            } else {
                taken.push_back(place);
            }
        }
    }
    for (ControlPlace *place : moved) {
        auto swapped = *place;
        swapped.column += from.column - to.column;
        swapped.row += from.row - to.row;
        *place = freePlace(isFree(swapped, taken) ? swapped : *place, taken);
        taken.push_back(*place);
    }
    return places;
}

int64_t numberOf(const ControlPlace &place) {
    const int64_t number =
        (place.height - 1) * rowNumber + place.width * 10'000 + place.row * 100 + std::max(place.column, 0);
    return place.isRemoved ? -number : number;
}

std::optional<ControlPlace> controlPlace(int64_t number) {
    // Without the sign, which the least of all cannot lose.
    const bool isRemoved = number < 0;
    if (number <= -mostHeight * rowNumber || number >= mostHeight * rowNumber) {
        return std::nullopt;
    }
    number = std::abs(number);
    const ControlPlace place{
        .column = static_cast<int>(number % 100),
        .row = static_cast<int>(number / 100 % mostRows),
        .width = static_cast<int>(number % rowNumber / 10'000),
        .height = static_cast<int>(number / rowNumber) + 1,
        .isRemoved = isRemoved
    };
    if (place.width < 1 || place.column + place.width > gridColumns) {
        return std::nullopt;
    }
    return place;
}

const char *keptName(Control control) {
    switch (control) {
        case Control::WiFi:
            return "ControlWiFi";
        case Control::Media:
            return "ControlMedia";
        case Control::Bluetooth:
            return "ControlBluetooth";
        case Control::Focus:
            return "ControlFocus";
        case Control::Dark:
            return "ControlDark";
        case Control::NightShift:
            return "ControlNightShift";
        case Control::Display:
            return "ControlDisplay";
        case Control::Sound:
            return "ControlSound";
        case Control::Screenshot:
            return "ControlScreenshot";
        case Control::LowPower:
            return "ControlLowPower";
        case Control::MuteMicrophone:
            return "ControlMuteMicrophone";
        case Control::Lock:
            return "ControlLock";
        case Control::Timer:
            return "ControlTimer";
        case Control::Clipboard:
            return "ControlClipboard";
        case Control::Wallpapers:
            return "ControlWallpapers";
        case Control::Activity:
            return "ControlActivity";
        case Control::Settings:
            return "ControlSettings";
    }
    return "";
}

} // namespace dewmorph
