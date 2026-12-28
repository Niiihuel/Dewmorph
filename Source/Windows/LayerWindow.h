//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
#include <memory>
#include <vector>

struct wl_compositor;
struct wl_surface;
struct zwlr_layer_surface_v1;

namespace dewmorph {

// A panel of the desktop: a transparent window that lies along the top edge of a screen, over the windows.
// Everything runs on the main thread.
class LayerWindow final {
    public:
    // Null when the session's compositor has no layer shell, as GNOME's, which is reported. `name` tells the
    // panel from others in the compositor's own settings. The windows keep out of its first `reserved`
    // points, and lie under the rest of its height.
    static std::unique_ptr<LayerWindow> create(const char *name, int height, int reserved);

    ~LayerWindow();

    LayerWindow(const LayerWindow &) = delete;

    LayerWindow &operator=(const LayerWindow &) = delete;

    SDL_Window *window() const {
        return window_;
    }

    // Where it takes the pointer, from its next frame on: the height it reserves, and these. What is
    // elsewhere under it gets it.
    void setInputRects(std::vector<SDL_FRect> rects);

    // Whether it takes the pointer wherever it is, and the keyboard, as an open menu does.
    void setCapturing(bool capturing);

    // Whether it is as tall as the screen, from the compositor's answer on. What it reserves stays.
    void setTall(bool tall);

    private:
    LayerWindow() = default;

    bool open(const char *name, int height, int reserved);

    void updateInput();

    static void
    configure(void *data, zwlr_layer_surface_v1 *surface, uint32_t serial, uint32_t width, uint32_t height);

    static void closed(void *data, zwlr_layer_surface_v1 *surface);

    bool initialized_ = false;
    SDL_Window *window_ = nullptr;
    int height_ = 0;
    int reserved_ = 0;
    std::vector<SDL_FRect> inputRects_;
    bool capturing_ = false;
    wl_compositor *compositor_ = nullptr;
    wl_surface *content_ = nullptr;
    zwlr_layer_surface_v1 *surface_ = nullptr;
    bool configured_ = false;
    bool closed_ = false;
};

} // namespace dewmorph
