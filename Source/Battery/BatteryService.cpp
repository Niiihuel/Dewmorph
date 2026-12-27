//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// What tells that the computer is plugged in comes from Noctalia's UPowerService.
// Copyright (c) 2026 Noctalia Authors, MIT: see Licenses/Noctalia.txt.

#include "Battery/BatteryService.h"
#include "Services/DBus.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {

constexpr const char *upower = "org.freedesktop.UPower";
constexpr const char *upowerDevice = "org.freedesktop.UPower.Device";
constexpr const char *profiles = "org.freedesktop.UPower.PowerProfiles";
constexpr const char *profilesPath = "/org/freedesktop/UPower/PowerProfiles";

// UPower's names for what a battery does, and for what kind it is.
constexpr int charging = 1;
constexpr int discharging = 2;
constexpr int fullyCharged = 4;
constexpr int batteryType = 2;

} // namespace

struct BatteryService::Connection {
    GDBusConnection *bus = nullptr;
    // UPower itself, the sum of its batteries, and the modes.
    dbus::Proxy power;
    dbus::Proxy battery;
    dbus::Proxy modes;
};

BatteryService::BatteryService(Handler changed) : handler_(std::make_shared<Handler>(std::move(changed))) {}

BatteryService::~BatteryService() = default;

void BatteryService::open(GDBusConnection *bus) {
    connection_ = std::make_unique<Connection>();
    connection_->bus = bus;
    const auto follow = [&](const char *name, const char *path, const char *interface) {
        // It also follows the program when it ends and starts again.
        GDBusProxy *proxy = g_dbus_proxy_new_sync(
            bus, G_DBUS_PROXY_FLAGS_NONE, nullptr, name, path, interface, ending(), nullptr
        );
        if (proxy) {
            const auto changed = G_CALLBACK(+[](BatteryService *self) { self->read(); });
            g_signal_connect_swapped(proxy, "g-properties-changed", changed, this);
            g_signal_connect_swapped(proxy, "notify::g-name-owner", changed, this);
        }
        return dbus::Proxy(proxy);
    };
    connection_->power = follow(upower, "/org/freedesktop/UPower", upower);
    connection_->battery = follow(upower, "/org/freedesktop/UPower/devices/DisplayDevice", upowerDevice);
    connection_->modes = follow(profiles, profilesPath, profiles);
    read();
}

void BatteryService::close() {
    if (connection_) {
        for (const auto *proxy : {&connection_->power, &connection_->battery, &connection_->modes}) {
            if (*proxy) {
                g_signal_handlers_disconnect_by_data(proxy->get(), this);
            }
        }
        connection_.reset();
    }
    read();
}

void BatteryService::read() {
    BatteryState state;
    const auto property = [](const dbus::Proxy &proxy, const char *name) {
        return proxy ? dbus::property(proxy.get(), name) : nullptr;
    };
    if (connection_) {
        const dbus::Proxy &battery = connection_->battery;
        state.isPresent = dbus::isTrue(property(battery, "IsPresent").get()) &&
                          dbus::number(property(battery, "Type").get()) == batteryType;
        // A full battery may say that it is not charging while the power is there, so that is asked for.
        state.isPluggedIn = !dbus::isTrue(property(connection_->power, "OnBattery").get());
        const int does = static_cast<int>(dbus::number(property(battery, "State").get()));
        state.level = std::clamp(dbus::number(property(battery, "Percentage").get()) / 100, 0.0, 1.0);
        state.isCharging = does == charging;
        state.isFull = does == fullyCharged;
        const char *left = does == charging ? "TimeToFull" : does == discharging ? "TimeToEmpty" : nullptr;
        if (left) {
            state.minutesLeft =
                static_cast<int>(std::lround(dbus::number(property(battery, left).get()) / 60));
        }

        const dbus::Value list = property(connection_->modes, "Profiles");
        if (list && g_variant_is_of_type(list.get(), G_VARIANT_TYPE("aa{sv}"))) {
            for (gsize index = 0; index < g_variant_n_children(list.get()); ++index) {
                const dbus::Value mode(g_variant_get_child_value(list.get(), index));
                const char *name = nullptr;
                if (g_variant_lookup(mode.get(), "Profile", "&s", &name)) {
                    state.modes.emplace_back(name);
                }
            }
            state.mode = dbus::text(property(connection_->modes, "ActiveProfile").get());
        }
    }
    if (state != state_) {
        state_ = state;
        performOnMainThread([handler = handler_, state = std::move(state)] { (*handler)(state); });
    }
}

void BatteryService::setMode(std::string mode) {
    perform([this, mode = std::move(mode)] {
        if (connection_) {
            dbus::setProperty(
                connection_->bus,
                {profiles, profilesPath, profiles},
                "ActiveProfile",
                g_variant_new_string(mode.c_str()),
                ending()
            );
        }
    });
}

} // namespace dewmorph
