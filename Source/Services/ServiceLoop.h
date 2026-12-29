//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <atomic>
#include <functional>
#include <gio/gio.h>
#include <thread>

namespace dewmorph {

// A thread with a loop of GLib, for what talks to the rest of the system: the interface never waits for it.
class ServiceLoop final {
    public:
    ServiceLoop();

    ~ServiceLoop();

    ServiceLoop(const ServiceLoop &) = delete;

    ServiceLoop &operator=(const ServiceLoop &) = delete;

    // Calls `open` on the thread, serves until interrupt(), calls `close`, and does it again a moment later.
    // When it could not open, `close` is called too.
    void start(std::function<bool()> open, std::function<void()> close);

    // Closes for good, and waits for it.
    void stop();

    // On the thread: what it was connected to is gone.
    void interrupt();

    // From any thread, always later. Work that is left when it stops is not done.
    void perform(std::function<void()> work, unsigned delayInMilliseconds = 0);

    bool isStopping() const {
        return stops_;
    }

    GMainContext *context() const {
        return context_;
    }

    private:
    GMainContext *const context_;
    GMainLoop *const loop_;
    std::atomic<bool> stops_ = false;
    std::thread thread_;
};

// Work that the end of the program finds waiting is not done.
void performOnMainThread(std::function<void()> work);

} // namespace dewmorph
