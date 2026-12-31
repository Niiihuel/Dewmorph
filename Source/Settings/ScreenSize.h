//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <optional>
#include <string>
#include <vector>

namespace dewmorph {

// The one in use, as niri tells of it.
struct Screen {
    // "eDP-1", and what it may be called instead: its maker, its model and its serial.
    std::string name{};
    std::string fullName{};
    // As it is turned.
    int width = 0;
    int height = 0;
    // In millimeters, or 0.
    int length = 0;
    // How many pixels a point has, which is how large everything is.
    double scale = 1;

    bool operator==(const Screen &) const = default;
};

// From the answer of niri, or nothing when it is of no screen.
std::optional<Screen> readScreen(const std::string &answer);

// The one that is as in a Mac, whose screens have about 127 points in an inch.
double usualScale(const Screen &screen);

// To choose from, the largest first: around the usual one, with that of now. All of them leave a whole number
// of points, or the last ones would be half seen.
std::vector<double> screenScales(const Screen &screen);

// "1440 × 900", what the screen looks like.
std::string screenSizeText(const Screen &screen, double scale);

// The same text of a configuration of niri with another scale for the screen, or nothing when it does not
// have the screen.
std::optional<std::string> withScale(const std::string &configuration, const Screen &screen, double scale);

// That of the compositor, or nothing when it cannot be changed from here.
// shortcut: only niri's, and the screen in use; write Hyprland's, or list them all, when somebody misses it.
std::optional<Screen> userScreen();

// In the file of the user that has the screen, of which a copy is left beside it the first time. Says why it
// could not, or nothing. The compositor reads it again by itself, and all the programs follow.
std::string setUserScale(const Screen &screen, double scale);

} // namespace dewmorph
