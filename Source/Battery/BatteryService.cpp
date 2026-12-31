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
constexpr const char *asus = "xyz.ljones.Asusd";
constexpr const char *asusPath = "/xyz/ljones";
constexpr const char *asusPlatform = "xyz.ljones.Platform";
constexpr const char *asusLimit = "ChargeControlEndThreshold";

// What UPower has for nearly every battery, for an Asus that it says nothing of.
constexpr double usualLimit = 0.8;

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
    // The battery itself: the sum does not tell how old it is.
    dbus::Proxy cell;
    // It writes its own limit again each time that it starts, over that of UPower.
    dbus::Proxy asus;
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
    connection_->asus = follow(asus, asusPath, asusPlatform);
    // shortcut: the first battery of those there are when this starts; follow `DeviceAdded` and add them up
    // for a computer with two, or whose battery is changed while it is on.
    const dbus::Value devices(
        connection_->power ? g_dbus_proxy_call_sync(
                                 connection_->power.get(),
                                 "EnumerateDevices",
                                 nullptr,
                                 G_DBUS_CALL_FLAGS_NONE,
                                 -1,
                                 ending(),
                                 nullptr
                             )
                           : nullptr
    );
    if (devices) {
        const dbus::Value paths(g_variant_get_child_value(devices.get(), 0));
        for (gsize index = 0; !connection_->cell && index < g_variant_n_children(paths.get()); ++index) {
            const char *path = nullptr;
            g_variant_get_child(paths.get(), index, "&o", &path);
            // The mouse has one too, and does not feed the computer.
            dbus::Proxy device = follow(upower, path, upowerDevice);
            if (device && dbus::isTrue(dbus::property(device.get(), "PowerSupply").get()) &&
                dbus::number(dbus::property(device.get(), "Type").get()) == batteryType) {
                connection_->cell = std::move(device);
            } else if (device) {
                g_signal_handlers_disconnect_by_data(device.get(), this);
            }
        }
    }
    read();
}

void BatteryService::close() {
    if (connection_) {
        for (const auto *proxy :
             {&connection_->power,
              &connection_->battery,
              &connection_->modes,
              &connection_->cell,
              &connection_->asus}) {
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

        const auto ofCell = [&](const char *name) {
            return dbus::number(property(connection_->cell, name).get());
        };
        state.health = std::clamp(ofCell("Capacity") / 100, 0.0, 1.0);
        state.fullCharge = ofCell("EnergyFull");
        state.designCharge = ofCell("EnergyFullDesign");
        state.cycles = std::max(static_cast<int>(ofCell("ChargeCycles")), 0);
        state.power = std::round(ofCell("EnergyRate") * 10) / 10;
        if (dbus::isTrue(property(connection_->cell, "ChargeThresholdSupported").get())) {
            state.canLimitCharge = true;
            state.isChargeLimited = dbus::isTrue(property(connection_->cell, "ChargeThresholdEnabled").get());
            state.chargeLimit = std::clamp(ofCell("ChargeEndThreshold") / 100, 0.0, 1.0);
        }
        if (const dbus::Value limit = property(connection_->asus, asusLimit)) {
            const double end = dbus::number(limit.get()) / 100;
            state.canLimitCharge = true;
            state.isChargeLimited = end > 0 && end < 1;
            if (state.isChargeLimited) {
                state.chargeLimit = end;
            } else if (state.chargeLimit <= 0) {
                state.chargeLimit = usualLimit;
            }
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

void BatteryService::setChargeLimited(bool isLimited) {
    perform([this, isLimited] {
        if (!connection_) {
            return;
        }
        // Both keep it for the next time that the computer starts, so both are told the same.
        if (connection_->cell &&
            dbus::isTrue(dbus::property(connection_->cell.get(), "ChargeThresholdSupported").get())) {
            dbus::call(
                connection_->bus,
                {upower, g_dbus_proxy_get_object_path(connection_->cell.get()), upowerDevice},
                "EnableChargeThreshold",
                g_variant_new("(b)", isLimited),
                ending()
            );
        }
        if (connection_->asus && dbus::property(connection_->asus.get(), asusLimit)) {
            const double end = isLimited ? state_.chargeLimit : 1;
            dbus::setProperty(
                connection_->bus,
                {asus, asusPath, asusPlatform},
                asusLimit,
                g_variant_new_byte(static_cast<guint8>(std::lround(end * 100))),
                ending()
            );
        }
    });
}

} // namespace dewmorph
