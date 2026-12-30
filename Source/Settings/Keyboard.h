//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dewmorph {

// As xkb knows it: "us", and "dvorak" or nothing.
struct KeyboardLayout {
    std::string name;
    std::string variant{};

    bool operator==(const KeyboardLayout &) const = default;
};

struct LayoutName {
    KeyboardLayout layout;
    // "English (Dvorak)".
    std::string title;
};

struct Keyboard {
    // xkb has room for four.
    static constexpr size_t mostLayouts = 4;

    // The first one is what the session begins with.
    std::vector<KeyboardLayout> layouts{};
    // Those of xkb, "grp:alt_shift_toggle", in the order that they were written.
    std::vector<std::string> options{};
    // Until a key repeats, in milliseconds, and how many times in a second. Those of niri.
    int delay = 600;
    int rate = 25;

    bool operator==(const Keyboard &) const = default;

    // The one that begins with one of these, "grp:", or nothing.
    std::string option(const std::vector<std::string> &kinds) const;

    // In the place of those, or none of them.
    void setOption(const std::vector<std::string> &kinds, const std::string &option);
};

// What the text of a configuration of niri says of it. Of what is there twice, the last.
Keyboard readKeyboard(const std::string &configuration);

// The text of a file with only that.
std::string writtenKeyboard(const Keyboard &keyboard);

// All that there are, from the list of xkb, by their titles.
std::vector<LayoutName> readLayoutNames(const std::string &rules);

std::vector<LayoutName> layoutNames();

std::string layoutTitle(const std::vector<LayoutName> &names, const KeyboardLayout &layout);

// That of the compositor, or nothing when it cannot be changed from here.
// shortcut: only niri's; write Hyprland's in Lua when it is used again.
std::optional<Keyboard> userKeyboard();

// In a file of its own, dewmorph.kdl, which the configuration of the user includes from then on. Says why it
// could not, or nothing. The compositor reads it again by itself.
std::string setUserKeyboard(const Keyboard &keyboard);

} // namespace dewmorph
