//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <SDL3/SDL.h>
#include <functional>

struct wl_callback;

namespace dewmorph {

// What an ordinary window of the shell has in place of a frame: its edges change its size, what `isGrip` says
// moves it, and what is behind it is seen through it where the compositor can blur that. It comes floating,
// and from then on the compositor does with it as with any other.
class WindowFrame final {
    public:
    // Before the window is seen, which has the size it wants by then. The background is that of the view.
    WindowFrame(
        SDL_Window *window,
        lightmorph::Size least,
        morphglass::View &view,
        const morphglass::Color &background,
        std::function<bool(lightmorph::Point)> isGrip
    );

    ~WindowFrame();

    WindowFrame(const WindowFrame &) = delete;

    WindowFrame &operator=(const WindowFrame &) = delete;

    private:
    static SDL_HitTestResult partAt(SDL_Window *window, const SDL_Point *point, void *frame);

    void loosen();

    SDL_Window *const window_;
    const lightmorph::Size least_;
    const std::function<bool(lightmorph::Point)> isGrip_;
    // Until it is on the screen.
    wl_callback *shown_ = nullptr;
};

} // namespace dewmorph
