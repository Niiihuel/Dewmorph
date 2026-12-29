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
// of the desktop, when the user may not do it. The screen is locked by a program of its own, also before the
// computer sleeps, whoever makes it sleep.
class SessionService final : public SystemService {
    public:
    ~SessionService() override;

    void perform(SessionAction action);

    // On the main thread, once nothing of the session is seen, or when this cannot lock it, as while another
    // program has it locked.
    using LockHandler = std::function<void(bool isLocked)>;

    void lock(LockHandler then);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    // All of it on the thread.
    void lockNow(LockHandler then);

    void startLocker();

    void readLocker();

    // A line of it, or null at its end.
    void lockerSaid(const char *line);

    void endWaiting();

    // logind waits for a moment to sleep while this has its file.
    void delaySleep();

    void letSleep();

    GDBusConnection *bus_ = nullptr;
    unsigned sleeping_ = 0;
    int delay_ = -1;
    GSubprocess *locker_ = nullptr;
    GDataInputStream *lockerLines_ = nullptr;
    bool isLocked_ = false;
    std::vector<LockHandler> waiting_;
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
