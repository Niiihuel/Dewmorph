//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/BareWindow.h"
#include "MorphglassSDLHost.h"
#include <cstdio>
#include <cstring>
#include <wayland-client.h>

namespace dewmorph {

std::unique_ptr<BareWindow>
BareWindow::create(const char *name, int height, bool isTransparent, bool isOrdinary) {
    const auto fail = [](const char *what) {
        std::fprintf(stderr, "Dewmorph: %s\n", what);
        return nullptr;
    };
    std::unique_ptr<BareWindow> bare(new BareWindow());
    // SDL would choose X11 in some sessions, where there are no layers.
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland");
    // SDL is for games, and keeps the screen from ever going off while it has a window.
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        return fail(SDL_GetError());
    }
    bare->initialized_ = true;

    const SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, name);
    // The compositor says how wide the screen is.
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 1);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, height);
    SDL_SetNumberProperty(
        properties,
        SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER,
        SDL_WINDOW_VULKAN | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN |
            (isTransparent ? SDL_WINDOW_TRANSPARENT : 0)
    );
    SDL_SetBooleanProperty(
        properties, SDL_PROP_WINDOW_CREATE_WAYLAND_SURFACE_ROLE_CUSTOM_BOOLEAN, !isOrdinary
    );
    bare->window_ = morphglass::SDLHost::createWindow(properties);
    SDL_DestroyProperties(properties);
    if (!bare->window_) {
        return fail(SDL_GetError());
    }
    if (!displayOf(bare->window_) || !bare->surface()) {
        return fail("SDL gives no Wayland surface");
    }
    return bare;
}

BareWindow::~BareWindow() {
    if (window_) {
        SDL_DestroyWindow(window_);
    }
    if (initialized_) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
}

wl_surface *BareWindow::surface() const {
    return surfaceOf(window_);
}

wl_surface *surfaceOf(SDL_Window *window) {
    return static_cast<wl_surface *>(SDL_GetPointerProperty(
        SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr
    ));
}

wl_display *displayOf(SDL_Window *window) {
    return static_cast<wl_display *>(SDL_GetPointerProperty(
        SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr
    ));
}

bool readEvents(wl_display *display) {
    return (wl_display_prepare_read(display) != 0 || wl_display_read_events(display) >= 0) &&
           wl_display_dispatch_pending(display) >= 0;
}

int countScreens() {
    wl_display *display = wl_display_connect(nullptr);
    if (!display) {
        return -1;
    }
    int count = 0;
    static constexpr wl_registry_listener globals{
        .global = [](
                      void *count, wl_registry *, uint32_t, const char *interface, uint32_t
                  ) { *static_cast<int *>(count) += std::strcmp(interface, wl_output_interface.name) == 0; },
        .global_remove = [](void *, wl_registry *, uint32_t) {},
    };
    wl_registry_add_listener(wl_display_get_registry(display), &globals, &count);
    const bool isThere = wl_display_roundtrip(display) >= 0;
    wl_display_disconnect(display);
    return isThere ? count : -1;
}

} // namespace dewmorph
