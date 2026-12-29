//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Screenshots/Signature.h"
#include <functional>
#include <memory>
#include <optional>

namespace morphglass {
class ViewController;
}

namespace dewmorph {

// Where a name is signed, for a popover: as the one for the trackpad of a Mac. It tells what was signed, or
// nothing when it was left, and does not go on its own.
std::shared_ptr<morphglass::ViewController>
makeSignaturePad(std::function<void(std::optional<Signature> signature)> finished);

} // namespace dewmorph
