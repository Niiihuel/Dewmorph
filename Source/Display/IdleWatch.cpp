//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Display/IdleWatch.h"
#include "IdleNotify.h"
#include <algorithm>
#include <cstring>
#include <utility>
#include <wayland-client.h>

namespace dewmorph {

IdleWatch::IdleWatch(
    SDL_Window *window, std::vector<std::chrono::seconds> times, bool heedsPrograms, Handler changed
)
    : handler_(std::move(changed)) {
    static constexpr wl_registry_listener globals{
        .global =
            [](void *self, wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
                static_cast<IdleWatch *>(self)->addGlobal(registry, name, interface, version);
            },
        .global_remove = [](void *, wl_registry *, uint32_t) {},
    };
    wl_display *display = displayOf(window);
    wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &globals, this);
    wl_display_roundtrip(display);
    wl_registry_destroy(registry);
    if (!seat_ || !notifier_) {
        return;
    }
    static constexpr ext_idle_notification_v1_listener listener{
        .idled =
            [](void *data, ext_idle_notification_v1 *which) {
                auto &self = *static_cast<IdleWatch *>(data);
                const auto place = std::ranges::find(self.notifications_, which);
                self.setPassed(
                    std::max(self.passed_, static_cast<size_t>(place - self.notifications_.begin()) + 1)
                );
            },
        .resumed = [](void *data,
                      ext_idle_notification_v1 *) { static_cast<IdleWatch *>(data)->setPassed(0); },
    };
    const bool canIgnore = ext_idle_notifier_v1_get_version(notifier_) >=
                           EXT_IDLE_NOTIFIER_V1_GET_INPUT_IDLE_NOTIFICATION_SINCE_VERSION;
    const auto make = heedsPrograms || !canIgnore ? ext_idle_notifier_v1_get_idle_notification
                                                  : ext_idle_notifier_v1_get_input_idle_notification;
    for (const std::chrono::milliseconds time : times) {
        notifications_.push_back(make(notifier_, static_cast<uint32_t>(time.count()), seat_));
        ext_idle_notification_v1_add_listener(notifications_.back(), &listener, this);
    }
}

IdleWatch::~IdleWatch() {
    for (ext_idle_notification_v1 *notification : notifications_) {
        ext_idle_notification_v1_destroy(notification);
    }
    if (notifier_) {
        ext_idle_notifier_v1_destroy(notifier_);
    }
    if (seat_) {
        wl_seat_destroy(seat_);
    }
}

void IdleWatch::addGlobal(wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
    if (!notifier_ && std::strcmp(interface, ext_idle_notifier_v1_interface.name) == 0) {
        notifier_ = static_cast<ext_idle_notifier_v1 *>(
            wl_registry_bind(registry, name, &ext_idle_notifier_v1_interface, std::min(version, 2u))
        );
    } else if (!seat_ && std::strcmp(interface, wl_seat_interface.name) == 0) {
        seat_ = static_cast<wl_seat *>(wl_registry_bind(registry, name, &wl_seat_interface, 1));
    }
}

void IdleWatch::setPassed(size_t passed) {
    if (std::exchange(passed_, passed) != passed) {
        handler_(passed);
    }
}

} // namespace dewmorph
