//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Images/Image.h"
#include <memory>
#include <stop_token>
#include <string>

namespace dewmorph {

// The picture of a song, and the color that stands out in it, light enough to be seen on black.
struct Artwork {
    std::shared_ptr<const morphglass::Image> image;
    morphglass::Color color;
};

// From a file or from the web, whichever a player names. It waits for it, so it is for another thread. Null
// when there is none or it is stopped.
std::shared_ptr<const Artwork> loadArtwork(const std::string &address, const std::stop_token &stop);

} // namespace dewmorph
