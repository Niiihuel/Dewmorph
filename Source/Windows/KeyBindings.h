//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace dewmorph {

struct KeyBinding {
    // "Super + Shift + S".
    std::string keys;
    // The title that the user gave it, or else what it does.
    std::string title;
};

// Those of niri's configuration and of the files that it includes, in their order.
// shortcut: only a bind written on one line, and only niri's; read Hyprland's from its own when it is used again.
std::vector<KeyBinding> keyBindings(const std::filesystem::path &config);

// Where niri looks for it.
std::filesystem::path niriConfig();

} // namespace dewmorph
