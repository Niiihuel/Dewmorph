//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>

namespace dewmorph {

// What the Control Center can have, in the order in which those without a place get one.
enum class Control {
    WiFi,
    Media,
    Bluetooth,
    Focus,
    Dark,
    NightShift,
    Display,
    Sound,
    Screenshot,
    // Out of the grid until the user adds them.
    LowPower,
    MuteMicrophone,
    Lock,
    Timer,
    Clipboard,
    Wallpapers,
    Activity,
    Settings
};

inline constexpr std::array allControls{
    Control::WiFi,
    Control::Media,
    Control::Bluetooth,
    Control::Focus,
    Control::Dark,
    Control::NightShift,
    Control::Display,
    Control::Sound,
    Control::Screenshot,
    Control::LowPower,
    Control::MuteMicrophone,
    Control::Lock,
    Control::Timer,
    Control::Clipboard,
    Control::Wallpapers,
    Control::Activity,
    Control::Settings
};

// Where a control is in the grid, and how much of it it takes.
struct ControlPlace {
    static constexpr int none = -1;

    // Without a column it goes to the first place with room.
    int column = none;
    int row = 0;
    int width = 1;
    int height = 1;
    // It is not in the grid until it is put there again.
    bool isRemoved = false;

    bool operator==(const ControlPlace &) const = default;
};

using ControlPlaces = std::map<Control, ControlPlace>;

inline constexpr int gridColumns = 4;

// Each one in its place, or as near to it as there is room. The grid is as tall as they need.
ControlPlaces arrangeControls(const ControlPlaces &places);

// Puts one of those there are, or another one, in a place. Those that were there go to the place that it
// leaves, or as near as there is room, and the others stay.
ControlPlaces moveControl(ControlPlaces places, Control control, const ControlPlace &to);

// How a place is kept: never 0, which is what was never kept.
int64_t numberOf(const ControlPlace &place);

// Nothing for a number that is not of a place.
std::optional<ControlPlace> controlPlace(int64_t number);

const char *keptName(Control control);

} // namespace dewmorph
