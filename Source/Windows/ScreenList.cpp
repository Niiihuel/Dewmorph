//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/ScreenList.h"
#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <poll.h>
#include <unistd.h>
#include <utility>
#include <wayland-client.h>

namespace dewmorph {

struct ScreenList::State {
    struct Screen {
        uint32_t global = 0;
        wl_output *output = nullptr;
        std::string name{};
    };

    wl_display *display = nullptr;
    // Each stays where it is, since its output has it.
    std::vector<std::unique_ptr<Screen>> screens{};
};

namespace {

constexpr wl_output_listener outputListener{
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
    .name = [](void *data, wl_output *, const char *name) { *static_cast<std::string *>(data) = name; },
    .description = [](void *, wl_output *, const char *) {},
};

} // namespace

ScreenList::ScreenList(wl_display *display) : state_(new State{.display = display}) {
    static constexpr wl_registry_listener listener{
        .global =
            [](void *data, wl_registry *registry, uint32_t global, const char *interface, uint32_t version) {
                if (std::strcmp(interface, wl_output_interface.name) != 0) {
                    return;
                }
                auto &screens = static_cast<State *>(data)->screens;
                auto *output = static_cast<wl_output *>(
                    wl_registry_bind(registry, global, &wl_output_interface, std::min(version, 4U))
                );
                screens.push_back(std::make_unique<State::Screen>(State::Screen{global, output}));
                wl_output_add_listener(output, &outputListener, &screens.back()->name);
            },
        .global_remove =
            [](void *data, wl_registry *, uint32_t global) {
                std::erase_if(static_cast<State *>(data)->screens, [&](const auto &screen) {
                    if (screen->global != global) {
                        return false;
                    }
                    wl_output_destroy(screen->output);
                    return true;
                });
            },
    };
    wl_registry_add_listener(wl_display_get_registry(display), &listener, state_.get());
}

std::unique_ptr<ScreenList> ScreenList::connect() {
    wl_display *display = wl_display_connect(nullptr);
    if (!display) {
        return nullptr;
    }
    std::unique_ptr<ScreenList> list(new ScreenList(display));
    // The second one brings their names.
    return wl_display_roundtrip(display) >= 0 && wl_display_roundtrip(display) >= 0 ? std::move(list)
                                                                                    : nullptr;
}

ScreenList::~ScreenList() {
    if (state_->display) {
        wl_display_disconnect(state_->display);
    }
}

void ScreenList::abandon() {
    close(wl_display_get_fd(std::exchange(state_->display, nullptr)));
}

std::vector<std::string> ScreenList::names() const {
    std::vector<std::string> names;
    for (const auto &screen : state_->screens) {
        names.push_back(screen->name);
    }
    return names;
}

bool ScreenList::wait(const timespec *time) {
    wl_display *display = state_->display;
    while (wl_display_prepare_read(display) != 0) {
        if (wl_display_dispatch_pending(display) < 0) {
            return false;
        }
    }
    wl_display_flush(display);
    pollfd socket{.fd = wl_display_get_fd(display), .events = POLLIN, .revents = 0};
    sigset_t none;
    sigemptyset(&none);
    if (ppoll(&socket, 1, time, &none) <= 0) {
        wl_display_cancel_read(display);
        return true;
    }
    // The first one asks for the names of the new ones, and the second one brings them.
    return wl_display_read_events(display) >= 0 && wl_display_roundtrip(display) >= 0 &&
           wl_display_roundtrip(display) >= 0;
}

std::string mainScreen(const std::vector<std::string> &screens, const std::optional<std::string> &before) {
    if (screens.empty() || (before && std::ranges::find(screens, *before) != screens.end())) {
        return before.value_or("");
    }
    const auto own = std::ranges::find_if(screens, [](const std::string &name) {
        return name.starts_with("eDP") || name.starts_with("LVDS") || name.starts_with("DSI");
    });
    return own == screens.end() ? screens.front() : *own;
}

} // namespace dewmorph
