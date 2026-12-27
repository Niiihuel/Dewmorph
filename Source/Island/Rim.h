//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/ShapeView/ShapeView.h"

namespace dewmorph {

// The line of light around what the shell opens over the desktop, brightest at its bottom.
std::shared_ptr<morphglass::ShapeView> makeRim(double cornerRadius);

} // namespace dewmorph
