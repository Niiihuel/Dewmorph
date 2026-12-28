//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/LayerWindow.h"
#include <wayland-client.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
// The protocol has an argument of this name, which C++ keeps for itself.
#define namespace name
#include "LayerShell.h"
#undef namespace

namespace dewmorph {
namespace {

bool fail(const char *what) {
    std::fprintf(stderr, "Dewmorph: %s\n", what);
    return false;
}

struct Globals {
    zwlr_layer_shell_v1 *layerShell = nullptr;
    wl_compositor *compositor = nullptr;
};

void bindGlobal(void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
    auto &globals = *static_cast<Globals *>(data);
    if (std::strcmp(interface, zwlr_layer_shell_v1_interface.name) == 0) {
        globals.layerShell = static_cast<zwlr_layer_shell_v1 *>(
            wl_registry_bind(registry, name, &zwlr_layer_shell_v1_interface, std::min(version, 4u))
        );
    } else if (std::strcmp(interface, wl_compositor_interface.name) == 0) {
        globals.compositor =
            static_cast<wl_compositor *>(wl_registry_bind(registry, name, &wl_compositor_interface, 1));
    }
}

constexpr wl_registry_listener registryListener{
    .global = bindGlobal,
    .global_remove = [](void *, wl_registry *, uint32_t) {},
};

} // namespace

std::unique_ptr<LayerWindow> LayerWindow::create(const char *name, int height, int reserved) {
    std::unique_ptr<LayerWindow> window(new LayerWindow());
    return window->open(name, height, reserved) ? std::move(window) : nullptr;
}

LayerWindow::~LayerWindow() {
    // A surface outlives its role.
    if (surface_) {
        zwlr_layer_surface_v1_destroy(surface_);
    }
    if (compositor_) {
        wl_compositor_destroy(compositor_);
    }
    if (window_) {
        SDL_DestroyWindow(window_);
    }
    if (initialized_) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
}

bool LayerWindow::open(const char *name, int height, int reserved) {
    height_ = height;
    reserved_ = reserved;
    // SDL would choose X11 in some sessions, where there are no layers.
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        return fail(SDL_GetError());
    }
    initialized_ = true;

    const SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, name);
    // The compositor says how wide the screen is.
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 1);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, height);
    SDL_SetNumberProperty(
        properties,
        SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER,
        SDL_WINDOW_VULKAN | SDL_WINDOW_TRANSPARENT | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN
    );
    SDL_SetBooleanProperty(properties, SDL_PROP_WINDOW_CREATE_WAYLAND_SURFACE_ROLE_CUSTOM_BOOLEAN, true);
    window_ = SDL_CreateWindowWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (!window_) {
        return fail(SDL_GetError());
    }

    const SDL_PropertiesID created = SDL_GetWindowProperties(window_);
    auto *display = static_cast<wl_display *>(
        SDL_GetPointerProperty(created, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr)
    );
    auto *surface = static_cast<wl_surface *>(
        SDL_GetPointerProperty(created, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr)
    );
    if (!display || !surface) {
        return fail("SDL gives no Wayland surface");
    }
    content_ = surface;
    Globals globals;
    wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registryListener, &globals);
    wl_display_roundtrip(display);
    wl_registry_destroy(registry);
    compositor_ = globals.compositor;
    zwlr_layer_shell_v1 *shell = globals.layerShell;
    if (!shell || !compositor_) {
        return fail("The compositor has no layer shell (wlr-layer-shell), which panels need");
    }

    surface_ =
        zwlr_layer_shell_v1_get_layer_surface(shell, surface, nullptr, ZWLR_LAYER_SHELL_V1_LAYER_TOP, name);
    zwlr_layer_shell_v1_destroy(shell);
    static constexpr zwlr_layer_surface_v1_listener listener{.configure = configure, .closed = closed};
    zwlr_layer_surface_v1_add_listener(surface_, &listener, this);
    zwlr_layer_surface_v1_set_anchor(
        surface_,
        ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
            ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT
    );
    zwlr_layer_surface_v1_set_size(surface_, 0, static_cast<uint32_t>(height));
    zwlr_layer_surface_v1_set_exclusive_zone(surface_, reserved);
    // Nothing may be drawn before the compositor answers this with the size.
    wl_surface_commit(surface);
    while (!configured_ && !closed_) {
        if (wl_display_dispatch(display) < 0) {
            return fail("The connection to the compositor was lost");
        }
    }
    return configured_ || fail("The compositor has no screen for the panel");
}

void LayerWindow::setInputRects(std::vector<SDL_FRect> rects) {
    inputRects_ = std::move(rects);
    updateInput();
}

void LayerWindow::setCapturing(bool capturing) {
    capturing_ = capturing;
    zwlr_layer_surface_v1_set_keyboard_interactivity(
        surface_,
        capturing ? ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE
                  : ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE
    );
    updateInput();
}

void LayerWindow::setTall(bool tall) {
    SDL_Rect screen{};
    // Anchoring it to the bottom edge too would make it reserve nothing.
    const bool isKnown = SDL_GetDisplayBounds(SDL_GetDisplayForWindow(window_), &screen);
    zwlr_layer_surface_v1_set_size(
        surface_, 0, static_cast<uint32_t>(tall && isKnown ? std::max(screen.h, height_) : height_)
    );
}

void LayerWindow::updateInput() {
    if (capturing_) {
        // All of it.
        wl_surface_set_input_region(content_, nullptr);
        return;
    }
    wl_region *region = wl_compositor_create_region(compositor_);
    // Wider than any screen.
    wl_region_add(region, 0, 0, 1 << 16, reserved_);
    for (const SDL_FRect &rect : inputRects_) {
        const int left = static_cast<int>(std::floor(rect.x));
        const int top = static_cast<int>(std::floor(rect.y));
        wl_region_add(
            region,
            left,
            top,
            static_cast<int>(std::ceil(rect.x + rect.w)) - left,
            static_cast<int>(std::ceil(rect.y + rect.h)) - top
        );
    }
    wl_surface_set_input_region(content_, region);
    wl_region_destroy(region);
}

void LayerWindow::configure(
    void *data, zwlr_layer_surface_v1 *surface, uint32_t serial, uint32_t width, uint32_t height
) {
    auto &self = *static_cast<LayerWindow *>(data);
    zwlr_layer_surface_v1_ack_configure(surface, serial);
    SDL_SetWindowSize(self.window_, static_cast<int>(width), static_cast<int>(height));
    self.configured_ = true;
}

// The screen is gone.
// shortcut: this ends the shell, and one panel shows on one screen; keep a panel for each screen when the
// kit's host can run more than one window.
void LayerWindow::closed(void *data, zwlr_layer_surface_v1 *) {
    auto &self = *static_cast<LayerWindow *>(data);
    self.closed_ = true;
    SDL_Event event{};
    event.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&event);
}

} // namespace dewmorph
