//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <optional>
#include <string>
#include <vector>

namespace dewmorph {

// The icon of an application known by any of these names: of the icon itself, the program or the application,
// the likeliest first. Null when none is installed.
std::shared_ptr<const morphglass::Image> applicationIcon(const std::vector<std::string> &names);

// The icon of this name, or a file. Before those of the theme that the user chose come those of `folder`,
// where a program says that its own are. The best one for this many pixels is taken: those at first are sharp
// in the header at twice its size, and nearly so in a notification.
std::shared_ptr<const morphglass::Image>
themeIcon(const std::string &name, const std::string &folder = "", int size = 64);

// The name in the entry of the menus that this identifier or program has, if any.
std::optional<std::string> installedName(const std::string &identifier);

// How people call the application that Wayland knows by this identifier: the name in its entry in the menus,
// or the end of the identifier when there is none.
std::string applicationName(const std::string &identifier);

} // namespace dewmorph
