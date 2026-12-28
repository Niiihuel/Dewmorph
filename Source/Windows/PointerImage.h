//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>

namespace dewmorph {

// What the pointer looks like over the shell. The last ones are for the sides and the corners of what can be
// made larger: `Falling` goes down to the right, and `Rising` up.
enum class Pointer : uint8_t { Arrow, Cross, Camera, Move, LeftRight, UpDown, Falling, Rising };

void showPointer(Pointer pointer);

} // namespace dewmorph
