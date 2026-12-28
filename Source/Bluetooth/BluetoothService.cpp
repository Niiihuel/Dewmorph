//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// How the radio is let on before BlueZ turns it on comes from Noctalia's BluetoothService.
// Copyright (c) 2026 Noctalia Authors, MIT: see Licenses/Noctalia.txt.

#include "Bluetooth/BluetoothService.h"
#include "Services/DBus.h"
#include <algorithm>
#include <cmath>
#include <fcntl.h>
#include <linux/rfkill.h>
#include <tuple>
#include <unistd.h>

namespace dewmorph {
namespace {

constexpr const char *bluez = "org.bluez";
constexpr const char *adapterInterface = "org.bluez.Adapter1";
constexpr const char *deviceInterface = "org.bluez.Device1";
constexpr const char *batteryInterface = "org.bluez.Battery1";

// A device that is far away answers late, and one that is off never does.
constexpr int connectingTimeout = 60'000;

// A switch of the system that comes before BlueZ's, which cannot turn on what this keeps off.
void unblock() {
    const int file = ::open("/dev/rfkill", O_WRONLY | O_CLOEXEC | O_NONBLOCK);
    if (file < 0) {
        return;
    }
    rfkill_event event{};
    event.type = RFKILL_TYPE_BLUETOOTH;
    event.op = RFKILL_OP_CHANGE_ALL;
    event.soft = 0;
    // When it fails BlueZ fails too, and the switch goes back.
    [[maybe_unused]] const ssize_t written = write(file, &event, sizeof(event));
    ::close(file);
}

} // namespace

struct BluetoothService::Connection {
    GDBusConnection *bus = nullptr;
    std::unique_ptr<dbus::ManagedObjects> objects;
    std::string adapter;
};

BluetoothService::BluetoothService(Handler changed)
    : handler_(std::make_shared<Handler>(std::move(changed))) {}

BluetoothService::~BluetoothService() = default;

void BluetoothService::open(GDBusConnection *bus) {
    connection_ = std::make_unique<Connection>();
    connection_->bus = bus;
    connection_->objects =
        std::make_unique<dbus::ManagedObjects>(bus, bluez, "/", ending(), [this] { read(); });
}

void BluetoothService::close() {
    connection_.reset();
    connecting_.clear();
    failed_.clear();
    read();
}

void BluetoothService::read() {
    BluetoothState state;
    if (connection_) {
        const dbus::ManagedObjects &objects = *connection_->objects;
        // shortcut: the first one, which is the only one of most computers; choose the default one if a
        // second one is ever plugged in.
        std::string adapter;
        objects.forEach(adapterInterface, [&](GDBusProxy *proxy) {
            const std::string path = g_dbus_proxy_get_object_path(proxy);
            if (adapter.empty() || path < adapter) {
                adapter = path;
                state.isPresent = true;
                state.isOn = dbus::isTrue(dbus::property(proxy, "Powered").get());
            }
        });
        connection_->adapter = adapter;
        objects.forEach(deviceInterface, [&](GDBusProxy *proxy) {
            if (dbus::text(dbus::property(proxy, "Adapter").get()) != adapter ||
                !dbus::isTrue(dbus::property(proxy, "Paired").get())) {
                return;
            }
            BluetoothDevice device;
            device.path = g_dbus_proxy_get_object_path(proxy);
            device.name = dbus::text(dbus::property(proxy, "Alias").get());
            device.iconName = dbus::text(dbus::property(proxy, "Icon").get());
            device.isConnected = dbus::isTrue(dbus::property(proxy, "Connected").get());
            device.address = dbus::text(dbus::property(proxy, "Address").get());
            device.isConnecting = !device.isConnected && connecting_.contains(device.path);
            device.hasFailed = !device.isConnected && !device.isConnecting && failed_.contains(device.path);
            if (const auto battery = objects.find(device.path, batteryInterface);
                battery && device.isConnected) {
                device.battery =
                    static_cast<int>(dbus::number(dbus::property(battery.get(), "Percentage").get()));
            }
            state.devices.push_back(std::move(device));
        });
        std::ranges::sort(state.devices, {}, [](const auto &device) {
            return std::tie(device.name, device.path);
        });
    }
    if (state != state_) {
        state_ = state;
        performOnMainThread([handler = handler_, state = std::move(state)] { (*handler)(state); });
    }
}

void BluetoothService::setOn(bool on) {
    perform([this, on] {
        if (!connection_ || connection_->adapter.empty()) {
            return;
        }
        const auto adapter = connection_->objects->find(connection_->adapter, adapterInterface);
        if (on && adapter && dbus::text(dbus::property(adapter.get(), "PowerState").get()) == "off-blocked") {
            unblock();
        }
        dbus::setProperty(
            connection_->bus,
            {bluez, connection_->adapter, adapterInterface},
            "Powered",
            g_variant_new_boolean(on),
            ending(),
            [this](GVariant *reply) {
                if (!reply) {
                    // The interface went ahead.
                    performOnMainThread([handler = handler_, state = state_] { (*handler)(state); });
                }
            }
        );
    });
}

void BluetoothService::setConnected(std::string device, bool connected) {
    perform([this, device = std::move(device), connected] {
        if (!connection_ || (connected && !connecting_.insert(device).second)) {
            return;
        }
        failed_.erase(device);
        read();
        dbus::call(
            connection_->bus,
            {bluez, device, deviceInterface},
            connected ? "Connect" : "Disconnect",
            nullptr,
            ending(),
            [this, device, connected](GVariant *reply) {
                connecting_.erase(device);
                if (connected && !reply) {
                    failed_.insert(device);
                }
                read();
            },
            connectingTimeout
        );
    });
}

} // namespace dewmorph
