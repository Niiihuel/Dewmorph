//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Display/NightLight.h"
#include "GammaControl.h"
#include "Windows/BareWindow.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <glib-unix.h>
#include <sys/mman.h>
#include <unistd.h>
#include <utility>
#include <wayland-client.h>

namespace dewmorph {
namespace {

// The white of a black body at 2700 K, as warm as a Mac goes, beside that at 6500 K, which is a screen's, in the
// values of sRGB. The half of it is about that of 4000 K.
constexpr double warmWhite[] = {1, 0.696, 0.35};

// It takes a second.
constexpr int steps = 30;
constexpr unsigned stepInMilliseconds = 33;

constexpr uint32_t largestTable = 65536;

} // namespace

std::vector<uint16_t> colorTable(uint32_t size, double warmth) {
    std::vector<uint16_t> table;
    table.reserve(size_t(size) * 3);
    for (const double white : warmWhite) {
        const double most = 65535 * (1 + (white - 1) * warmth);
        for (uint32_t index = 0; index < size; ++index) {
            table.push_back(static_cast<uint16_t>(std::lround(most * index / (size - 1))));
        }
    }
    return table;
}

NightLight::NightLight(Handler changed, bool isOn, double strength)
    : handler_(std::make_shared<Handler>(std::move(changed))), isOn_(isOn), strength_(strength) {
    loop_.start([this] { return open(); }, [this] { close(); });
}

NightLight::~NightLight() {
    loop_.stop();
}

void NightLight::setOn(bool isOn) {
    loop_.perform([this, isOn] {
        isOn_ = isOn;
        for (Screen &screen : screens_) {
            screen.isRefused = false;
        }
        publish();
        move();
    });
}

void NightLight::setStrength(double strength) {
    loop_.perform([this, strength] {
        strength_ = strength;
        update();
    });
}

bool NightLight::open() {
    display_ = wl_display_connect(nullptr);
    if (!display_) {
        return false;
    }
    static constexpr wl_registry_listener listener{
        .global = [](
                      void *self, wl_registry *registry, uint32_t name, const char *interface, uint32_t
                  ) { static_cast<NightLight *>(self)->addGlobal(registry, name, interface); },
        .global_remove = [](void *self,
                            wl_registry *,
                            uint32_t name) { static_cast<NightLight *>(self)->removeGlobal(name); },
    };
    registry_ = wl_display_get_registry(display_);
    wl_registry_add_listener(registry_, &listener, this);
    if (wl_display_roundtrip(display_) < 0) {
        return false;
    }
    events_ = g_unix_fd_source_new(
        wl_display_get_fd(display_), static_cast<GIOCondition>(G_IO_IN | G_IO_ERR | G_IO_HUP)
    );
    const GUnixFDSourceFunc read = [](int, GIOCondition, void *data) -> gboolean {
        auto &self = *static_cast<NightLight *>(data);
        if (!readEvents(self.display_)) {
            self.loop_.interrupt();
            return G_SOURCE_REMOVE;
        }
        self.update();
        return G_SOURCE_CONTINUE;
    };
    g_source_set_callback(events_, G_SOURCE_FUNC(read), this, nullptr);
    g_source_attach(events_, loop_.context());
    publish();
    move();
    return true;
}

void NightLight::close() {
    if (events_) {
        g_source_destroy(events_);
        g_source_unref(std::exchange(events_, nullptr));
    }
    for (Screen &screen : screens_) {
        release(screen);
        wl_output_destroy(screen.output);
    }
    screens_.clear();
    level_ = 0;
    if (manager_) {
        zwlr_gamma_control_manager_v1_destroy(std::exchange(manager_, nullptr));
    }
    if (registry_) {
        wl_registry_destroy(std::exchange(registry_, nullptr));
    }
    if (display_) {
        wl_display_disconnect(std::exchange(display_, nullptr));
    }
    publish();
}

void NightLight::addGlobal(wl_registry *registry, uint32_t name, const char *interface) {
    if (std::strcmp(interface, zwlr_gamma_control_manager_v1_interface.name) == 0) {
        manager_ = static_cast<zwlr_gamma_control_manager_v1 *>(
            wl_registry_bind(registry, name, &zwlr_gamma_control_manager_v1_interface, 1)
        );
    } else if (std::strcmp(interface, wl_output_interface.name) == 0) {
        auto *output = static_cast<wl_output *>(wl_registry_bind(registry, name, &wl_output_interface, 1));
        screens_.push_back({.name = name, .output = output});
    }
}

void NightLight::removeGlobal(uint32_t name) {
    std::erase_if(screens_, [name](Screen &screen) {
        const bool isGone = screen.name == name;
        if (isGone) {
            release(screen);
            wl_output_destroy(screen.output);
        }
        return isGone;
    });
}

void NightLight::release(Screen &screen) {
    if (screen.control) {
        zwlr_gamma_control_v1_destroy(std::exchange(screen.control, nullptr));
    }
    screen.size = 0;
    screen.shown = 0;
}

void NightLight::update() {
    if (!manager_) {
        return;
    }
    static constexpr zwlr_gamma_control_v1_listener listener{
        .gamma_size = [](void *screen,
                         zwlr_gamma_control_v1 *,
                         uint32_t size) { static_cast<Screen *>(screen)->size = size; },
        .failed =
            [](void *data, zwlr_gamma_control_v1 *) {
                auto &screen = *static_cast<Screen *>(data);
                release(screen);
                screen.isRefused = true;
            },
    };
    const double warmth = strength_ * level_ / steps;
    for (Screen &screen : screens_) {
        if (level_ == 0) {
            // The compositor puts back what there was.
            release(screen);
        } else if (!screen.control && !screen.isRefused) {
            screen.control = zwlr_gamma_control_manager_v1_get_gamma_control(manager_, screen.output);
            zwlr_gamma_control_v1_add_listener(screen.control, &listener, &screen);
        } else if (screen.shown != warmth && screen.size > 1 && screen.size <= largestTable) {
            const auto table = colorTable(screen.size, warmth);
            const size_t bytes = table.size() * sizeof(table[0]);
            const int file = memfd_create("dewmorph", MFD_CLOEXEC);
            // Without moving in it: the compositor reads from where it is.
            if (file >= 0 && pwrite(file, table.data(), bytes, 0) == static_cast<ssize_t>(bytes)) {
                zwlr_gamma_control_v1_set_gamma(screen.control, file);
                screen.shown = warmth;
            }
            if (file >= 0) {
                ::close(file);
            }
        }
    }
    wl_display_flush(display_);
    if (isOn_ && !screens_.empty() && std::ranges::all_of(screens_, &Screen::isRefused)) {
        isOn_ = false;
        publish();
        move();
    }
}

void NightLight::move() {
    const int wanted = isOn_ && manager_ ? steps : 0;
    if (isMoving_ || level_ == wanted) {
        return;
    }
    level_ += wanted > level_ ? 1 : -1;
    update();
    isMoving_ = true;
    loop_.perform(
        [this] {
            isMoving_ = false;
            move();
        },
        stepInMilliseconds
    );
}

void NightLight::publish() {
    const auto isOn = manager_ ? std::optional(isOn_) : std::nullopt;
    if (isOn == published_ || loop_.isStopping()) {
        return;
    }
    published_ = isOn;
    performOnMainThread([handler = std::weak_ptr(handler_), isOn] {
        if (const auto changed = handler.lock()) {
            (*changed)(isOn);
        }
    });
}

} // namespace dewmorph
