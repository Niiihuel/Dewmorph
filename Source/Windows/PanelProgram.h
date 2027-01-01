//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Services/ServiceLoop.h"
#include <functional>
#include <gio/gio.h>
#include <map>
#include <memory>
#include <string>

namespace dewmorph {

// Has a part of the desktop there, or not: a program of its own, `dewmorph PROGRAM SCREEN`, since the kit draws
// a single window. It is there until its input ends, and writes to it what it asks the shell for.
class PanelProgram final {
    public:
    // `told` is called on the main thread with each line.
    PanelProgram(
        std::string program, std::string screen, std::function<void(const std::string &word)> told
    );

    ~PanelProgram();

    PanelProgram(const PanelProgram &) = delete;

    PanelProgram &operator=(const PanelProgram &) = delete;

    void setShown(bool isShown);

    // A line for it, in place of the one that began with the same word: one that starts again is told all.
    void say(const std::string &word, std::string rest);

    private:
    // All of it on the thread.
    void start();

    void hangUp();

    void listen();

    void tell(const std::string &word, const std::string &rest);

    const std::string name_;
    const std::string screen_;
    const std::shared_ptr<std::function<void(const std::string &word)>> handler_;
    std::map<std::string, std::string> said_;
    bool isShown_ = false;
    GSubprocess *program_ = nullptr;
    // Its input, which it also writes to. Both are gone together.
    GSocketConnection *line_ = nullptr;
    GDataInputStream *words_ = nullptr;
    GCancellable *ending_ = nullptr;
    ServiceLoop loop_;
};

} // namespace dewmorph
