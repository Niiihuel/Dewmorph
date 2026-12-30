//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <cstdint>
#include <string>

namespace dewmorph {

enum class SessionAction : uint8_t { Sleep, Restart, ShutDown, Lock, LogOut, Hibernate };

// What ends or stops the session of the user, through logind. It asks for a password itself, with the agent
// of the desktop, when the user may not do it. The screen is locked by a program of its own, also before the
// computer sleeps, whoever makes it sleep.
class SessionService final : public SystemService {
    public:
    // On the main thread: the computer is about to sleep, for which it waits a few seconds for allowSleep(),
    // or it is awake again.
    using SleepHandler = std::function<void(bool isGoing)>;

    // Locks the screen before the computer sleeps, or leaves it to `sleeps`, unless another one is the guard.
    // `lockChanged` is called on the main thread as the desktop is covered, and as it is seen again.
    explicit SessionService(
        SleepHandler sleeps = {}, std::function<void(bool isLocked)> lockChanged = {}, bool isGuard = true
    )
        : sleeps_(std::move(sleeps)), lockChanged_(std::move(lockChanged)), isGuard_(isGuard) {}

    ~SessionService() override;

    void allowSleep();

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

    void prepareSleep(bool isGoing);

    void setLocked(bool isLocked);

    // logind waits for a moment to sleep while this has its file.
    void delaySleep();

    void letSleep();

    const SleepHandler sleeps_;
    const std::function<void(bool isLocked)> lockChanged_;
    const bool isGuard_;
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
