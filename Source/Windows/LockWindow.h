//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Windows/BareWindow.h"
#include <cstdint>
#include <functional>
#include <list>
#include <memory>

struct ext_session_lock_manager_v1;
struct ext_session_lock_surface_v1;
struct ext_session_lock_v1;
struct wl_compositor;
struct wl_output;
struct wl_registry;
struct wl_shm;
struct wl_surface;

namespace dewmorph {

// The lock of the session, through ext-session-lock: a window over all of a screen, and black over the
// others. The compositor shows and listens to nothing else until unlock(), also if this program ends before
// it. Everything runs on the main thread.
class LockWindow final {
    public:
    enum class State : uint8_t {
        // The compositor has it, and may lock the session at any time.
        Asked,
        // Nothing of the session is seen from now on.
        Locked,
        // It was unlocked, or the compositor did not want it, as when another program has the lock.
        Unlocked,
        // The screen that the window was on is gone, and the session is still locked.
        Lost
    };

    using Handler = std::function<void(State)>;

    // The window, before anything is locked. Null when it cannot be, which is reported.
    static std::unique_ptr<LockWindow> create(Handler changed);

    // When there is no screen, as with the lid closed, locks the session and waits for one. The session is
    // still locked then, for who is started next. False, at once, when there is a screen or it cannot.
    static bool lockWithoutScreen(const Handler &changed);

    ~LockWindow();

    LockWindow(const LockWindow &) = delete;

    LockWindow &operator=(const LockWindow &) = delete;

    SDL_Window *window() const {
        return bare_->window();
    }

    // Asks for the lock, and waits until the window can be drawn. False when the compositor does not want it.
    bool lock();

    bool hasOneScreen() const {
        return screens_.size() == 1;
    }

    void unlock();

    private:
    // The first one has the window.
    struct Screen {
        LockWindow *owner = nullptr;
        uint32_t name = 0;
        wl_output *output = nullptr;
        wl_surface *surface = nullptr;
        ext_session_lock_surface_v1 *cover = nullptr;
    };

    explicit LockWindow(Handler changed) : handler_(std::move(changed)) {}

    bool open();

    void addGlobal(uint32_t name, const char *interface);

    void removeGlobal(uint32_t name);

    void cover(Screen &screen);

    void configure(Screen &screen, uint32_t serial, uint32_t width, uint32_t height);

    void setState(State state);

    bool hasWindow(const Screen &screen) const;

    void release(Screen &screen) const;

    const Handler handler_;
    std::unique_ptr<BareWindow> bare_;
    wl_registry *registry_ = nullptr;
    wl_compositor *compositor_ = nullptr;
    wl_shm *memory_ = nullptr;
    ext_session_lock_manager_v1 *manager_ = nullptr;
    ext_session_lock_v1 *lock_ = nullptr;
    // They stay where they are, since their events come to them.
    std::list<Screen> screens_;
    State state_ = State::Asked;
    bool isConfigured_ = false;
};

} // namespace dewmorph
