//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Windows/BareWindow.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct wl_compositor;
struct wl_surface;
struct zwlr_layer_surface_v1;

namespace dewmorph {

// A part of the desktop: a transparent window that the compositor puts in its place, and not among the
// others. Everything runs on the main thread.
class LayerWindow final {
    public:
    enum class Place : uint8_t {
        // Along the top edge of a screen, over the windows.
        Panel,
        // The same, over the panels and what is in the full screen too.
        Cover,
        // The same over all of the screen, whatever its height, with the pointer and the keyboard.
        Screen,
        // All of the screen, behind the windows, whatever its height. It never takes the pointer.
        Desktop,
        // All of the screen too, over that one and behind the windows. It takes the pointer, and while it
        // captures it is over everything.
        Widgets,
        // Along another edge, over the windows, where its height is how far it goes into the screen. It takes
        // the pointer only where it is told.
        Bottom,
        Left,
        Right
    };

    // Null when the session's compositor has no layer shell, as GNOME's, which is reported. `name` tells the
    // panel from others in the compositor's own settings. The windows keep out of the first `reserved` points
    // of a panel, and lie under the rest of its height. `screen` is its name, or empty for the one in use.
    static std::unique_ptr<LayerWindow>
    create(const char *name, Place place, const std::string &screen, int height, int reserved = -1);

    // Whether there is a compositor with one, without a window for it.
    static bool isAvailable();

    ~LayerWindow();

    LayerWindow(const LayerWindow &) = delete;

    LayerWindow &operator=(const LayerWindow &) = delete;

    SDL_Window *window() const {
        return bare_->window();
    }

    // Where it takes the pointer, from its next frame on: the height it reserves, and these. What is
    // elsewhere under it gets it.
    void setInputRects(std::vector<SDL_FRect> rects);

    // Whether it takes the pointer wherever it is, and the keyboard, as an open menu does.
    void setCapturing(bool capturing);

    // The windows keep out of the first `reserved` points, and it takes the pointer in the first `taken`,
    // from its next frame on.
    void setEdge(int reserved, int taken);

    // Whether it is as tall as the screen, from the compositor's answer on. What it reserves stays.
    void setTall(bool tall);

    // The depth at its edge when nothing needs the whole screen. What it reserves stays.
    void setRestingDepth(int depth);

    // Told the size that the compositor gives it, which is less than what was asked for where a header is.
    void setAnswered(std::function<void(int width, int height)> answered) {
        answered_ = std::move(answered);
    }

    // Another one of the last three, on the same surface.
    void move(Place place);

    private:
    LayerWindow() = default;

    bool open(const char *name, Place place, const std::string &screen, int height, int reserved);

    void updateInput();

    static void
    configure(void *data, zwlr_layer_surface_v1 *surface, uint32_t serial, uint32_t width, uint32_t height);

    static void closed(void *data, zwlr_layer_surface_v1 *surface);

    std::unique_ptr<BareWindow> bare_;
    Place place_ = Place::Panel;
    int height_ = 0;
    bool isTall_ = false;
    // What it got the last time that it was tall.
    int tallest_ = 0;
    std::function<void(int width, int height)> answered_;
    // Where it always takes the pointer.
    int taken_ = 0;
    std::vector<SDL_FRect> inputRects_;
    bool capturing_ = false;
    wl_compositor *compositor_ = nullptr;
    wl_surface *content_ = nullptr;
    zwlr_layer_surface_v1 *surface_ = nullptr;
    bool configured_ = false;
    bool closed_ = false;
};

} // namespace dewmorph
