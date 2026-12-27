//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
#include <memory>

struct zwlr_layer_surface_v1;

namespace dewmorph {

// A panel of the desktop: a transparent window that lies along the top edge of a screen, over the windows,
// which keep out of its height. Everything runs on the main thread.
class LayerWindow final {
    public:
    // Null when the session's compositor has no layer shell, as GNOME's, which is reported. `name` tells the
    // panel from others in the compositor's own settings.
    static std::unique_ptr<LayerWindow> create(const char *name, int height);

    ~LayerWindow();

    LayerWindow(const LayerWindow &) = delete;

    LayerWindow &operator=(const LayerWindow &) = delete;

    SDL_Window *window() const {
        return window_;
    }

    private:
    LayerWindow() = default;

    bool open(const char *name, int height);

    static void
    configure(void *data, zwlr_layer_surface_v1 *surface, uint32_t serial, uint32_t width, uint32_t height);

    static void closed(void *data, zwlr_layer_surface_v1 *surface);

    bool initialized_ = false;
    SDL_Window *window_ = nullptr;
    zwlr_layer_surface_v1 *surface_ = nullptr;
    bool configured_ = false;
    bool closed_ = false;
};

} // namespace dewmorph
