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

} // namespace dewmorph
