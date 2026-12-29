//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

struct SDL_Window;

namespace dewmorph {

// Asks the compositor to blur what is behind a window, where the window lets it through. False when it
// does not do it: what the window shows is better opaque then.
bool blurBehind(SDL_Window *window);

} // namespace dewmorph
