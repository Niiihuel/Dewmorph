//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Windows/BareWindow.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

struct ext_idle_notification_v1;
struct ext_idle_notifier_v1;
struct wl_registry;
struct wl_seat;

namespace dewmorph {

// Tells when the user has not touched the computer for some time, through ext-idle-notify. Everything runs on
// the main thread. In a compositor without it, never.
// shortcut: only the programs that ask it of the compositor keep the screen on, as browsers and players do
// with a video; serve org.freedesktop.ScreenSaver too if one that only asks there is ever cut short.
class IdleWatch final {
    public:
    // How many of the times have gone by, and 0 once the user is back.
    using Handler = std::function<void(size_t passed)>;

    // The shortest time first. `heedsPrograms` is whether one that plays a video stops the count.
    IdleWatch(
        SDL_Window *window, std::vector<std::chrono::seconds> times, bool heedsPrograms, Handler changed
    );

    ~IdleWatch();

    IdleWatch(const IdleWatch &) = delete;

    IdleWatch &operator=(const IdleWatch &) = delete;

    private:
    void addGlobal(wl_registry *registry, uint32_t name, const char *interface, uint32_t version);

    void setPassed(size_t passed);

    const Handler handler_;
    wl_seat *seat_ = nullptr;
    ext_idle_notifier_v1 *notifier_ = nullptr;
    // One for each time, in their order.
    std::vector<ext_idle_notification_v1 *> notifications_;
    size_t passed_ = 0;
};

} // namespace dewmorph
