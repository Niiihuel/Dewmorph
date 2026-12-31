//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <cstdint>
#include <filesystem>
#include <vector>

namespace dewmorph {

// The pixels of the largest icon of a notification, at twice its size.
inline constexpr int usualVectorSide = 72;

// The picture in a file, also in an SVG, which is drawn with these pixels at each side. Null when it has
// none, and when it is a pipe or a device, which may never end.
std::shared_ptr<const morphglass::Image>
loadImage(const std::filesystem::path &path, int vectorSide = usualVectorSide);

// The bytes of its PNG. None when there is no memory for it.
std::vector<uint8_t> encode(const morphglass::Image &picture);

// An icon of a single gray takes the color of what is beside it, since it may be black. The others stay.
std::shared_ptr<const morphglass::Image> tinted(const std::shared_ptr<const morphglass::Image> &icon);

// As large as this at its longest side, in points, each pixel the average of those it stands for: a picture
// of the whole screen would lose most of them. One that is smaller stays as it is, and one that could not be
// read is still none.
std::shared_ptr<const morphglass::Image>
shrunk(const std::shared_ptr<const morphglass::Image> &picture, double longestSide);

} // namespace dewmorph
