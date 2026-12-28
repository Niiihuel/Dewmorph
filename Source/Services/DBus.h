//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <functional>
#include <gio/gio.h>
#include <memory>
#include <string>

namespace dewmorph::dbus {

struct Release {
    void operator()(GDBusProxy *proxy) const {
        g_object_unref(proxy);
    }

    void operator()(GVariant *value) const {
        g_variant_unref(value);
    }
};

using Proxy = std::unique_ptr<GDBusProxy, Release>;
using Value = std::unique_ptr<GVariant, Release>;

// Of a value of any type, or none: empty, 0 and false when it is not one.

std::string text(GVariant *value);

// No longer than this many characters.
std::string cut(const char *text, glong most);

double number(GVariant *value);

bool isTrue(GVariant *value);

// As the proxy last heard it. Null when it has none.
Value property(GDBusProxy *proxy, const char *name);

// A connection of its own, since the one that libraries share ends the program with the bus. Null when there
// is no bus.
GDBusConnection *connect(GBusType type, GCancellable *cancellable);

// With null when it fails, and not at all once it is cancelled.
using Reply = std::function<void(GVariant *reply)>;

struct Address {
    const char *name;
    std::string path;
    const char *interface;
};

void call(
    GDBusConnection *bus,
    const Address &address,
    const char *method,
    GVariant *arguments,
    GCancellable *cancellable,
    Reply reply = {},
    int timeoutInMilliseconds = -1
);

void setProperty(
    GDBusConnection *bus,
    const Address &address,
    const char *name,
    GVariant *value,
    GCancellable *cancellable,
    Reply reply = {}
);

// Every object of a program that lists them, as NetworkManager and BlueZ do, for as long as this is there. It
// also follows the program when it ends and starts again.
class ManagedObjects final {
    public:
    // `changed` runs on the thread that makes this, a moment after what changed, once for all of it.
    ManagedObjects(
        GDBusConnection *bus,
        const char *name,
        const char *path,
        GCancellable *cancellable,
        std::function<void()> changed
    );

    ~ManagedObjects();

    ManagedObjects(const ManagedObjects &) = delete;

    ManagedObjects &operator=(const ManagedObjects &) = delete;

    Proxy find(const std::string &path, const char *interface) const;

    void forEach(const char *interface, const std::function<void(GDBusProxy *)> &visit) const;

    void changeLater();

    // For the signals of the objects themselves.
    std::function<void(const std::string &path, const std::string &signal)> signaled;

    private:
    GDBusObjectManager *manager_ = nullptr;
    std::function<void()> changed_;
    GSource *pending_ = nullptr;
};

} // namespace dewmorph::dbus
