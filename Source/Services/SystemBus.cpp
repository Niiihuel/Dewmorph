//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Services/SystemBus.h"
#include "Services/DBus.h"

namespace dewmorph {

SystemBus::SystemBus(std::vector<SystemService *> services, GBusType type)
    : services_(std::move(services)), type_(type), ending_(g_cancellable_new()) {
    for (SystemService *service : services_) {
        service->loop_ = &loop_;
        service->ending_ = ending_;
    }
    loop_.start([this] { return open(); }, [this] { close(); });
}

SystemBus::~SystemBus() {
    g_cancellable_cancel(ending_);
    loop_.stop();
    g_object_unref(ending_);
}

bool SystemBus::open() {
    bus_ = dbus::connect(type_, ending_);
    if (!bus_) {
        return false;
    }
    g_signal_connect_swapped(
        bus_, "closed", G_CALLBACK(+[](SystemBus *self) { self->loop_.interrupt(); }), this
    );
    for (SystemService *service : services_) {
        service->open(bus_);
    }
    return true;
}

void SystemBus::close() {
    for (SystemService *service : services_) {
        service->close();
    }
    if (bus_) {
        g_signal_handlers_disconnect_by_data(bus_, this);
        g_dbus_connection_close_sync(bus_, nullptr, nullptr);
        g_clear_object(&bus_);
    }
}

} // namespace dewmorph
