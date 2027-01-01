//
//  Created by niihuel on 2027/1/1.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <memory>
#include <string>

namespace dewmorph {

// One of those that the kit does not have, in white for a tile of this color and this side, or null for any
// other: "own.gear", "own.gear.badge", "own.globe", "own.globe.stand", "own.flower", "own.bell.badge",
// "own.appearance", "own.display", "own.lock.dots" and "own.ethernet".
std::shared_ptr<morphglass::View>
makeTileSymbol(const std::string &name, const morphglass::Color &color, double side);

} // namespace dewmorph
