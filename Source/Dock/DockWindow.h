//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Services/ServiceLoop.h"
#include <gio/gio.h>
#include <memory>
#include <string>

namespace dewmorph {

// What `dewmorph dock SCREEN` does: the Dock, on the screen of this name, until its input ends. It is a
// program of its own, as the kit draws a single window, and writes there what it asks the shell for: a word
// of those that the keys say.
int showDock(const std::string &screen);

// Has the Dock there, or not.
class DockService final {
    public:
    // `told` is called on the main thread with each word.
    DockService(std::string screen, std::function<void(const std::string &word)> told);

    ~DockService();

    DockService(const DockService &) = delete;

    DockService &operator=(const DockService &) = delete;

    void setShown(bool isShown);

    private:
    // All of it on the thread.
    void start();

    void hangUp();

    void listen();

    const std::string screen_;
    const std::shared_ptr<std::function<void(const std::string &word)>> handler_;
    bool isShown_ = false;
    GSubprocess *program_ = nullptr;
    // Its input, which it also writes to. Both are gone together.
    GSocketConnection *line_ = nullptr;
    GDataInputStream *words_ = nullptr;
    GCancellable *ending_ = nullptr;
    ServiceLoop loop_;
};

} // namespace dewmorph
