//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <SDL3/SDL.h>
#include <memory>

namespace dewmorph {

// What the screen of a window shows now in the part of it that is there, in points, the window included. It
// waits for the compositor's next frame, and keeps nothing. Null when the compositor does not let a program
// see the screen, or does not answer soon.
std::shared_ptr<const morphglass::Image> pictureOfScreen(SDL_Window *window, SDL_Rect part);

} // namespace dewmorph
