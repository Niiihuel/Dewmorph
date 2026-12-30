//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <SDL3/SDL.h>
#include <memory>

struct wl_display;
struct wl_surface;

namespace dewmorph {

// A window of SDL on Wayland without a role, for a protocol of the desktop to give it one: a panel, or the
// lock of the screen. Or an ordinary one. It is hidden until it has something to show.
class BareWindow final {
    public:
    // Null when there is no Wayland, which is reported.
    static std::unique_ptr<BareWindow>
    create(const char *name, int height, bool isTransparent, bool isOrdinary = false);

    ~BareWindow();

    BareWindow(const BareWindow &) = delete;

    BareWindow &operator=(const BareWindow &) = delete;

    SDL_Window *window() const {
        return window_;
    }

    wl_surface *surface() const;

    private:
    BareWindow() = default;

    bool initialized_ = false;
    SDL_Window *window_ = nullptr;
};

// The connection of a window. What listens on it is told on the main thread.
wl_display *displayOf(SDL_Window *window);

wl_surface *surfaceOf(SDL_Window *window);

// What has come on a connection, without waiting for more: some of it is only for the library, and there may
// be nothing after it for hours. False once the connection is lost.
bool readEvents(wl_display *display);

// How many screens the compositor has, which may be none with the lid closed, or -1 without a compositor.
int countScreens();

} // namespace dewmorph
