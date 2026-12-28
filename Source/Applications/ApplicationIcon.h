//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <string>
#include <vector>

namespace dewmorph {

// The icon of an application known by any of these names: of the icon itself, the program or the application,
// the likeliest first. Null when none is installed.
std::shared_ptr<const morphglass::Image> applicationIcon(const std::vector<std::string> &names);

// How people call the application that Wayland knows by this identifier: the name in its entry in the menus,
// or the end of the identifier when there is none.
std::string applicationName(const std::string &identifier);

} // namespace dewmorph
