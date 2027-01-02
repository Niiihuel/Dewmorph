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
#include <list>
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

struct Screen {
    wl_output *output = nullptr;
    std::string name{};
};

constexpr wl_output_listener screenListener{
    .geometry = [](void *,
                   wl_output *,
                   int32_t,
                   int32_t,
                   int32_t,
                   int32_t,
                   int32_t,
                   const char *,
                   const char *,
                   int32_t) {},
    .mode = [](void *, wl_output *, uint32_t, int32_t, int32_t, int32_t) {},
    .done = [](void *, wl_output *) {},
    .scale = [](void *, wl_output *, int32_t) {},
    .name = [](void *data, wl_output *, const char *name) { static_cast<Screen *>(data)->name = name; },
    .description = [](void *, wl_output *, const char *) {},
};

struct Globals {
    std::list<Screen> &screens;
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
    } else if (std::strcmp(interface, wl_output_interface.name) == 0 && version >= 4) {
        // Older ones have no name.
        auto *output = static_cast<wl_output *>(wl_registry_bind(registry, name, &wl_output_interface, 4));
        wl_output_add_listener(output, &screenListener, &globals.screens.emplace_back(output));
    }
}

constexpr wl_registry_listener registryListener{
    .global = bindGlobal,
    .global_remove = [](void *, wl_registry *, uint32_t) {},
};

} // namespace

std::unique_ptr<LayerWindow>
LayerWindow::create(const char *name, Place place, const std::string &screen, int height, int reserved) {
    std::unique_ptr<LayerWindow> window(new LayerWindow());
    return window->open(name, place, screen, height, reserved) ? std::move(window) : nullptr;
}

bool LayerWindow::isAvailable() {
    wl_display *display = wl_display_connect(nullptr);
    if (!display) {
        return false;
    }
    static constexpr wl_registry_listener listener{
        .global =
            [](void *found, wl_registry *, uint32_t, const char *interface, uint32_t) {
                if (std::strcmp(interface, zwlr_layer_shell_v1_interface.name) == 0) {
                    *static_cast<bool *>(found) = true;
                }
            },
        .global_remove = [](void *, wl_registry *, uint32_t) {},
    };
    bool isFound = false;
    wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &listener, &isFound);
    wl_display_roundtrip(display);
    wl_registry_destroy(registry);
    wl_display_disconnect(display);
    return isFound;
}

LayerWindow::~LayerWindow() {
    // A surface outlives its role.
    if (surface_) {
        zwlr_layer_surface_v1_destroy(surface_);
    }
    if (compositor_) {
        wl_compositor_destroy(compositor_);
    }
}

bool LayerWindow::open(const char *name, Place place, const std::string &screen, int height, int reserved) {
    place_ = place;
    height_ = height;
    const bool isAside = place == Place::Bottom || place == Place::Left || place == Place::Right;
    taken_ = isAside ? 0 : std::max(reserved, 0);
    bare_ = BareWindow::create(name, height, true);
    if (!bare_) {
        return false;
    }
    wl_display *display = displayOf(window());
    wl_surface *surface = bare_->surface();
    content_ = surface;
    // For as long as the program runs: the compositor may tell the surface of any of them, and SDL falls with
    // one that is gone. Each stays where it is, since its output has it.
    static std::list<Screen> known;
    Globals globals{.screens = known};
    wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registryListener, &globals);
    // The second one brings the names of the screens.
    wl_display_roundtrip(display);
    wl_display_roundtrip(display);
    wl_registry_destroy(registry);
    compositor_ = globals.compositor;
    zwlr_layer_shell_v1 *shell = globals.layerShell;
    if (!shell || !compositor_) {
        return fail("The compositor has no layer shell (wlr-layer-shell), which panels need");
    }

    const auto wanted = std::ranges::find(globals.screens, screen, &Screen::name);
    if (!screen.empty() && wanted == globals.screens.end()) {
        return fail("The screen of the panel is gone");
    }
    const bool isDesktop = place == Place::Desktop;
    const bool isWhole = isDesktop || place == Place::Screen || place == Place::Widgets;
    const auto layer = isDesktop                          ? ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND
                       : place == Place::Widgets          ? ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM
                       : place == Place::Panel || isAside ? ZWLR_LAYER_SHELL_V1_LAYER_TOP
                                                          : ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY;
    surface_ = zwlr_layer_shell_v1_get_layer_surface(
        shell, surface, screen.empty() ? nullptr : wanted->output, layer, name
    );
    zwlr_layer_shell_v1_destroy(shell);
    static constexpr zwlr_layer_surface_v1_listener listener{.configure = configure, .closed = closed};
    zwlr_layer_surface_v1_add_listener(surface_, &listener, this);
    if (isAside) {
        move(place);
    } else {
        zwlr_layer_surface_v1_set_anchor(
            surface_,
            ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
                ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT | (isWhole ? ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM : 0)
        );
        zwlr_layer_surface_v1_set_size(surface_, 0, isWhole ? 0 : static_cast<uint32_t>(height));
    }
    zwlr_layer_surface_v1_set_exclusive_zone(surface_, reserved);
    if (isDesktop || isAside || place == Place::Widgets) {
        updateInput();
    } else if (isWhole) {
        setCapturing(true);
    }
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
    // What it opens is over the Dock, which is a panel too.
    const bool isWidgets = place_ == Place::Widgets;
    if ((place_ == Place::Panel || isWidgets) && zwlr_layer_surface_v1_get_version(surface_) >= 2) {
        const auto rest = isWidgets ? ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM : ZWLR_LAYER_SHELL_V1_LAYER_TOP;
        zwlr_layer_surface_v1_set_layer(surface_, capturing ? ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY : rest);
    }
    updateInput();
}

void LayerWindow::setEdge(int reserved, int taken) {
    taken_ = taken;
    zwlr_layer_surface_v1_set_exclusive_zone(surface_, reserved);
    updateInput();
}

void LayerWindow::setRestingDepth(int depth) {
    if (depth > 0 && depth != height_) {
        height_ = depth;
        if (!isTall_) {
            setTall(false);
        }
    }
}

void LayerWindow::setTall(bool tall) {
    SDL_Rect screen{};
    // Anchoring it to the bottom edge too would make it reserve nothing.
    const bool isKnown = SDL_GetDisplayBounds(SDL_GetDisplayForWindow(window()), &screen);
    const bool isUpright = place_ == Place::Left || place_ == Place::Right;
    const int most = isUpright ? screen.w : screen.h;
    const auto size = static_cast<uint32_t>(tall && isKnown ? std::max(most, height_) : height_);
    zwlr_layer_surface_v1_set_size(surface_, isUpright ? size : 0, isUpright ? 0 : size);
    // Both go with the next frame, which is drawn for this: a picture of the size before would be for a
    // moment at the other end of the new one.
    int width = 0;
    int height = 0;
    SDL_GetWindowSize(window(), &width, &height);
    isTall_ = tall;
    (isUpright ? width : height) = tall && tallest_ ? tallest_ : static_cast<int>(size);
    SDL_SetWindowSize(window(), width, height);
}

void LayerWindow::move(Place place) {
    place_ = place;
    tallest_ = 0;
    constexpr uint32_t sides = ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT;
    constexpr uint32_t ends = ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM;
    zwlr_layer_surface_v1_set_anchor(
        surface_,
        place == Place::Bottom ? sides | ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM
        : place == Place::Left ? ends | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT
                               : ends | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT
    );
    setTall(false);
    // The compositor knows how long that side is. The first time it is asked by `open`.
    if (configured_) {
        wl_surface_commit(content_);
    }
}

void LayerWindow::updateInput() {
    if (capturing_ || place_ == Place::Widgets) {
        // All of it.
        wl_surface_set_input_region(content_, nullptr);
        return;
    }
    wl_region *region = wl_compositor_create_region(compositor_);
    // Wider than any screen.
    if (taken_ > 0) {
        wl_region_add(region, 0, 0, 1 << 16, taken_);
    }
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
    SDL_SetWindowSize(self.window(), static_cast<int>(width), static_cast<int>(height));
    self.configured_ = true;
    const bool isUpright = self.place_ == Place::Left || self.place_ == Place::Right;
    const auto size = static_cast<int>(isUpright ? width : height);
    if (self.isTall_ && size > self.height_) {
        self.tallest_ = size;
    }
    if (self.answered_) {
        self.answered_(static_cast<int>(width), static_cast<int>(height));
    }
}

// The screen is gone, and this program is only for it.
void LayerWindow::closed(void *data, zwlr_layer_surface_v1 *) {
    auto &self = *static_cast<LayerWindow *>(data);
    self.closed_ = true;
    SDL_Event event{};
    event.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&event);
}

} // namespace dewmorph
