//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Screenshots/Annotations.h"
#include <optional>

namespace dewmorph {

// The line, arrow, rectangle or oval that a line by hand was meant to be, or nothing when it is like none of
// them. What is almost a square or a circle is one, and what is almost level is.
std::optional<Annotation> recognize(const Annotation &stroke);

} // namespace dewmorph
