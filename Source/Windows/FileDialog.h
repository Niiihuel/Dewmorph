//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <SDL3/SDL.h>
#include <functional>
#include <optional>
#include <string>

namespace dewmorph {

// Asks for a file of this kind, whose extensions are apart by semicolons. On the main thread, and only when there
// is one.
void chooseFile(SDL_Window *window, const char *kind, const char *extensions, std::function<void(std::string)> done);

// The same before the window is seen: waits for it.
std::optional<std::string> waitForFile(SDL_Window *window, const char *kind, const char *extensions);

} // namespace dewmorph
