//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <cstdint>
#include <string>

namespace dewmorph {

enum class SessionAction : uint8_t { Sleep, Restart, ShutDown, Lock, LogOut };

// What ends or stops the session of the user, through logind. It asks for a password itself, with the agent
// of the desktop, when the user may not do it.
class SessionService final : public SystemService {
    public:
    void perform(SessionAction action);

    protected:
    void open(GDBusConnection *bus) override {
        bus_ = bus;
    }

    void close() override {
        bus_ = nullptr;
    }

    private:
    GDBusConnection *bus_ = nullptr;
};

// What the computer is.
struct Computer {
    std::string name;
    std::string processor;
    std::string memory;
    std::string system;
    std::string kernel;
};

Computer thisComputer();

} // namespace dewmorph
