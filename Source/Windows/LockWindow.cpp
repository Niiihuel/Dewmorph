//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/LockWindow.h"
#include "SessionLock.h"
#include <cstdio>
#include <cstring>
#include <sys/mman.h>
#include <unistd.h>
#include <utility>
#include <wayland-client.h>

namespace dewmorph {
namespace {

bool fail(const char *what) {
    std::fprintf(stderr, "Dewmorph: %s\n", what);
    return false;
}

} // namespace

std::unique_ptr<LockWindow> LockWindow::create(Handler changed) {
    std::unique_ptr<LockWindow> window(new LockWindow(std::move(changed)));
    return window->open() ? std::move(window) : nullptr;
}

bool LockWindow::lockWithoutScreen(const Handler &changed) {
    struct Session {
        const Handler &changed;
        ext_session_lock_manager_v1 *manager = nullptr;
        bool hasScreen = false;
        bool isRefused = false;
    } session{changed};

    wl_display *display = wl_display_connect(nullptr);
    if (!display) {
        return false;
    }
    static constexpr wl_registry_listener globals{
        .global =
            [](void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t) {
                auto &session = *static_cast<Session *>(data);
                if (std::strcmp(interface, wl_output_interface.name) == 0) {
                    session.hasScreen = true;
                } else if (std::strcmp(interface, ext_session_lock_manager_v1_interface.name) == 0) {
                    session.manager = static_cast<ext_session_lock_manager_v1 *>(
                        wl_registry_bind(registry, name, &ext_session_lock_manager_v1_interface, 1)
                    );
                }
            },
        .global_remove = [](void *, wl_registry *, uint32_t) {},
    };
    wl_registry_add_listener(wl_display_get_registry(display), &globals, &session);
    wl_display_roundtrip(display);
    const bool isAlone = !session.hasScreen && session.manager;
    if (isAlone) {
        changed(State::Asked);
        static constexpr ext_session_lock_v1_listener listener{
            .locked = [](void *data,
                         ext_session_lock_v1 *) { static_cast<Session *>(data)->changed(State::Locked); },
            .finished = [](void *data,
                           ext_session_lock_v1 *) { static_cast<Session *>(data)->isRefused = true; },
        };
        ext_session_lock_v1_add_listener(
            ext_session_lock_manager_v1_lock(session.manager), &listener, &session
        );
        while (!session.hasScreen && !session.isRefused && wl_display_dispatch(display) >= 0) {
        }
        if (session.isRefused) {
            changed(State::Unlocked);
        }
    }
    // Without unlocking it, for which the compositor keeps it locked.
    wl_display_disconnect(display);
    return isAlone && !session.isRefused;
}

LockWindow::~LockWindow() {
    for (Screen &screen : screens_) {
        release(screen);
    }
    if (lock_ && state_ == State::Asked) {
        ext_session_lock_v1_destroy(lock_);
    }
    if (manager_) {
        ext_session_lock_manager_v1_destroy(manager_);
    }
    if (memory_) {
        wl_shm_destroy(memory_);
    }
    if (compositor_) {
        wl_compositor_destroy(compositor_);
    }
    if (registry_) {
        wl_registry_destroy(registry_);
    }
}

bool LockWindow::open() {
    bare_ = BareWindow::create("dewmorph-lock", 1, false);
    if (!bare_) {
        return false;
    }
    static constexpr wl_registry_listener globals{
        .global = [](
                      void *self, wl_registry *, uint32_t name, const char *interface, uint32_t
                  ) { static_cast<LockWindow *>(self)->addGlobal(name, interface); },
        .global_remove = [](void *self,
                            wl_registry *,
                            uint32_t name) { static_cast<LockWindow *>(self)->removeGlobal(name); },
    };
    wl_display *display = displayOf(window());
    registry_ = wl_display_get_registry(display);
    wl_registry_add_listener(registry_, &globals, this);
    wl_display_roundtrip(display);
    if (!manager_ || !compositor_ || !memory_) {
        return fail("The compositor cannot lock the screen (ext-session-lock)");
    }
    if (screens_.empty()) {
        return fail("There is no screen to lock");
    }
    return true;
}

bool LockWindow::lock() {
    handler_(State::Asked);
    static constexpr ext_session_lock_v1_listener listener{
        .locked = [](void *self,
                     ext_session_lock_v1 *) { static_cast<LockWindow *>(self)->setState(State::Locked); },
        .finished = [](void *self, ext_session_lock_v1 *) { static_cast<LockWindow *>(self)->unlock(); },
    };
    lock_ = ext_session_lock_manager_v1_lock(manager_);
    ext_session_lock_v1_add_listener(lock_, &listener, this);
    for (Screen &screen : screens_) {
        cover(screen);
    }
    // Nothing may be drawn before the compositor tells the size.
    wl_display *display = displayOf(window());
    while (!isConfigured_ && lock_) {
        if (wl_display_dispatch(display) < 0) {
            return fail("The connection to the compositor was lost");
        }
    }
    return lock_ != nullptr;
}

void LockWindow::unlock() {
    if (!lock_) {
        return;
    }
    if (state_ == State::Asked) {
        ext_session_lock_v1_destroy(lock_);
    } else {
        ext_session_lock_v1_unlock_and_destroy(lock_);
    }
    lock_ = nullptr;
    // The compositor may not hear of it from a program that ends before.
    wl_display_roundtrip(displayOf(window()));
    setState(State::Unlocked);
}

void LockWindow::setState(State state) {
    state_ = state;
    handler_(state);
}

void LockWindow::addGlobal(uint32_t name, const char *interface) {
    const auto bind = [&]<class Proxy>(Proxy *&proxy, const wl_interface &wanted) {
        if (std::strcmp(interface, wanted.name) == 0) {
            proxy = static_cast<Proxy *>(wl_registry_bind(registry_, name, &wanted, 1));
        }
    };
    bind(manager_, ext_session_lock_manager_v1_interface);
    bind(compositor_, wl_compositor_interface);
    bind(memory_, wl_shm_interface);
    wl_output *output = nullptr;
    bind(output, wl_output_interface);
    if (output) {
        screens_.push_back({.owner = this, .name = name, .output = output});
        // One that is plugged in while it is locked.
        if (lock_) {
            cover(screens_.back());
        }
    }
}

void LockWindow::removeGlobal(uint32_t name) {
    for (auto screen = screens_.begin(); screen != screens_.end(); ++screen) {
        if (screen->name == name) {
            const bool isLost = hasWindow(*screen);
            release(*screen);
            screens_.erase(screen);
            if (isLost) {
                setState(State::Lost);
            }
            return;
        }
    }
}

bool LockWindow::hasWindow(const Screen &screen) const {
    return screen.surface == bare_->surface();
}

void LockWindow::release(Screen &screen) const {
    if (screen.cover) {
        ext_session_lock_surface_v1_destroy(screen.cover);
    }
    if (screen.surface && !hasWindow(screen)) {
        wl_surface_destroy(screen.surface);
    }
    wl_output_destroy(screen.output);
}

void LockWindow::cover(Screen &screen) {
    static constexpr ext_session_lock_surface_v1_listener listener{
        .configure =
            [](void *data, ext_session_lock_surface_v1 *, uint32_t serial, uint32_t width, uint32_t height) {
                auto &screen = *static_cast<Screen *>(data);
                screen.owner->configure(screen, serial, width, height);
            },
    };
    screen.surface = bare_->surface();
    if (&screen != &screens_.front()) {
        screen.surface = wl_compositor_create_surface(compositor_);
        // The compositor chooses which screen gets the keyboard. SDL knows its windows by these two, so what
        // is typed on this one goes to the window too.
        const char *const *tag = wl_proxy_get_tag(reinterpret_cast<wl_proxy *>(bare_->surface()));
        wl_proxy_set_tag(reinterpret_cast<wl_proxy *>(screen.surface), tag);
        wl_surface_set_user_data(screen.surface, wl_surface_get_user_data(bare_->surface()));
    }
    screen.cover = ext_session_lock_v1_get_lock_surface(lock_, screen.surface, screen.output);
    ext_session_lock_surface_v1_add_listener(screen.cover, &listener, &screen);
}

void LockWindow::configure(Screen &screen, uint32_t serial, uint32_t width, uint32_t height) {
    ext_session_lock_surface_v1_ack_configure(screen.cover, serial);
    if (hasWindow(screen)) {
        SDL_SetWindowSize(window(), static_cast<int>(width), static_cast<int>(height));
        isConfigured_ = true;
        return;
    }
    // A file is of zeros until it is written, which are black.
    const auto stride = static_cast<int32_t>(width * 4);
    const auto bytes = static_cast<int32_t>(height) * stride;
    const int file = memfd_create("dewmorph", MFD_CLOEXEC);
    if (file >= 0 && bytes > 0 && ftruncate(file, bytes) == 0) {
        wl_shm_pool *pool = wl_shm_create_pool(memory_, file, bytes);
        wl_buffer *black = wl_shm_pool_create_buffer(
            pool, 0, static_cast<int32_t>(width), static_cast<int32_t>(height), stride, WL_SHM_FORMAT_XRGB8888
        );
        wl_shm_pool_destroy(pool);
        static constexpr wl_buffer_listener listener{.release = [](void *, wl_buffer *buffer) {
            wl_buffer_destroy(buffer);
        }};
        wl_buffer_add_listener(black, &listener, nullptr);
        wl_surface_attach(screen.surface, black, 0, 0);
        wl_surface_damage(screen.surface, 0, 0, static_cast<int32_t>(width), static_cast<int32_t>(height));
        wl_surface_commit(screen.surface);
    }
    if (file >= 0) {
        ::close(file);
    }
}

} // namespace dewmorph
