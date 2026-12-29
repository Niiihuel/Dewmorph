//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/BackgroundBlur.h"
#include "BackgroundEffect.h"
#include "Windows/BareWindow.h"
#include <algorithm>
#include <cstring>
#include <wayland-client.h>

namespace dewmorph {
namespace {

struct Found {
    ext_background_effect_manager_v1 *manager = nullptr;
    wl_compositor *compositor = nullptr;
    bool blurs = false;
};

void addGlobal(void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t) {
    static constexpr ext_background_effect_manager_v1_listener listener{
        .capabilities = [](void *data, ext_background_effect_manager_v1 *, uint32_t all) {
            static_cast<Found *>(data)->blurs = all & EXT_BACKGROUND_EFFECT_MANAGER_V1_CAPABILITY_BLUR;
        },
    };
    auto &found = *static_cast<Found *>(data);
    if (std::strcmp(interface, ext_background_effect_manager_v1_interface.name) == 0) {
        found.manager = static_cast<ext_background_effect_manager_v1 *>(
            wl_registry_bind(registry, name, &ext_background_effect_manager_v1_interface, 1)
        );
        ext_background_effect_manager_v1_add_listener(found.manager, &listener, data);
    } else if (std::strcmp(interface, wl_compositor_interface.name) == 0) {
        found.compositor =
            static_cast<wl_compositor *>(wl_registry_bind(registry, name, &wl_compositor_interface, 1));
    }
}

} // namespace

bool blurBehind(SDL_Window *window) {
    static constexpr wl_registry_listener globals{
        .global = addGlobal,
        .global_remove = [](void *, wl_registry *, uint32_t) {},
    };
    // Its listener has it for as long as the program runs.
    static Found found;
    wl_display *display = displayOf(window);
    wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &globals, &found);
    wl_display_roundtrip(display);
    // What it can do comes after it is taken.
    wl_display_roundtrip(display);
    wl_registry_destroy(registry);
    if (!found.blurs || !found.compositor) {
        return false;
    }
    // The compositor cuts it to the window, whatever its size is by then.
    constexpr int32_t all = 1 << 20;
    wl_region *region = wl_compositor_create_region(found.compositor);
    wl_region_add(region, 0, 0, all, all);
    // It is there with the next picture, and until the window is not.
    ext_background_effect_surface_v1_set_blur_region(
        ext_background_effect_manager_v1_get_background_effect(found.manager, surfaceOf(window)), region
    );
    wl_region_destroy(region);
    return true;
}

} // namespace dewmorph
