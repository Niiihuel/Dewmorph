//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <filesystem>

namespace dewmorph {

// The picture in a file, also in an SVG, which is drawn as large as an icon. Null when it has none, and when
// it is a pipe or a device, which may never end.
std::shared_ptr<const morphglass::Image> loadImage(const std::filesystem::path &path);

} // namespace dewmorph
