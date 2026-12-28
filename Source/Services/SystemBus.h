//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/ServiceLoop.h"
#include <gio/gio.h>
#include <memory>
#include <vector>

namespace dewmorph {

// What listens to a program of the system, such as NetworkManager, on the thread of the bus.
class SystemService {
    public:
    virtual ~SystemService() = default;

    protected:
    // On the thread, whenever there is a bus.
    virtual void open(GDBusConnection *bus) = 0;

    // On the thread, and also when there was none: there is nothing on it from now on.
    virtual void close() = 0;

    // For what the interface asks for: `work` runs on the thread, whether there is a bus or not.
    void perform(std::function<void()> work, unsigned delayInMilliseconds = 0) {
        loop_->perform(std::move(work), delayInMilliseconds);
    }

    // Cancelled when the program ends, so that nothing waits.
    GCancellable *ending() const {
        return ending_;
    }

    private:
    friend class SystemBus;

    ServiceLoop *loop_ = nullptr;
    GCancellable *ending_ = nullptr;
};

// The bus of the system, or that of the session, for as long as this is there, with one thread for all that
// listen to it.
class SystemBus final {
    public:
    // The services outlive it.
    explicit SystemBus(std::vector<SystemService *> services, GBusType type = G_BUS_TYPE_SYSTEM);

    ~SystemBus();

    SystemBus(const SystemBus &) = delete;

    SystemBus &operator=(const SystemBus &) = delete;

    private:
    bool open();

    void close();

    const std::vector<SystemService *> services_;
    const GBusType type_;
    GCancellable *const ending_;
    GDBusConnection *bus_ = nullptr;
    ServiceLoop loop_;
};

} // namespace dewmorph
