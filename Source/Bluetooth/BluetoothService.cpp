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

// Who BlueZ asks while a device is paired from here. It is not the one of the computer, so those that want to
// be paired by themselves do not come to it. shortcut: it says that it has no screen, so a keyboard whose
// code has to be typed is not paired; show the code in the page of the device when there is one.
constexpr const char *agentPath = "/org/dewmorph/BluetoothAgent";
constexpr const char *agentDescription = R"(<node><interface name="org.bluez.Agent1">
<method name="Release"/><method name="Cancel"/>
<method name="RequestAuthorization"><arg type="o" direction="in"/></method>
<method name="AuthorizeService"><arg type="o" direction="in"/><arg type="s" direction="in"/></method>
</interface></node>)";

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
    guint agent = 0;

    ~Connection() {
        if (agent) {
            g_dbus_connection_unregister_object(bus, agent);
        }
    }
};

BluetoothService::BluetoothService(Handler changed)
    : handler_(std::make_shared<Handler>(std::move(changed))) {}

BluetoothService::~BluetoothService() = default;

void BluetoothService::open(GDBusConnection *bus) {
    connection_ = std::make_unique<Connection>();
    connection_->bus = bus;
    static constexpr GDBusInterfaceVTable methods{
        .method_call = [](GDBusConnection *,
                          const char *,
                          const char *,
                          const char *,
                          const char *,
                          GVariant *parameters,
                          GDBusMethodInvocation *invocation,
                          gpointer self) {
            // What asks for nothing is only told.
            const dbus::Value device{
                g_variant_n_children(parameters) ? g_variant_get_child_value(parameters, 0) : nullptr
            };
            if (!device ||
                static_cast<BluetoothService *>(self)->connecting_.contains(dbus::text(device.get()))) {
                g_dbus_method_invocation_return_value(invocation, nullptr);
            } else {
                g_dbus_method_invocation_return_dbus_error(
                    invocation, "org.bluez.Error.Rejected", "It was not asked for"
                );
            }
        }
    };
    GDBusNodeInfo *node = g_dbus_node_info_new_for_xml(agentDescription, nullptr);
    connection_->agent = g_dbus_connection_register_object(
        bus, agentPath, node->interfaces[0], &methods, this, nullptr, nullptr
    );
    g_dbus_node_info_unref(node);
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
        state.isSearching = isSearchWanted_ && state.isOn;
        objects.forEach(deviceInterface, [&](GDBusProxy *proxy) {
            if (dbus::text(dbus::property(proxy, "Adapter").get()) != adapter) {
                return;
            }
            BluetoothDevice device;
            device.path = g_dbus_proxy_get_object_path(proxy);
            device.isPaired = dbus::isTrue(dbus::property(proxy, "Paired").get());
            // The strength is only of those that are heard now, and many of them do not say what they are.
            if (!device.isPaired && !connecting_.contains(device.path) &&
                (!dbus::property(proxy, "RSSI") || !dbus::property(proxy, "Name"))) {
                return;
            }
            device.name = dbus::text(dbus::property(proxy, "Alias").get());
            device.iconName = dbus::text(dbus::property(proxy, "Icon").get());
            device.isConnected = dbus::isTrue(dbus::property(proxy, "Connected").get());
            device.address = dbus::text(dbus::property(proxy, "Address").get());
            // Such as `bluetooth:v004Cp201Bd242F`, where the last one is its version.
            const std::string model = dbus::text(dbus::property(proxy, "Modalias").get());
            if (const size_t start = model.find(':'); start != std::string::npos) {
                device.model = model.substr(start + 1, model.find('d', start) - start - 1);
            }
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
            return std::tuple(!device.isPaired, device.name, device.path);
        });
    }
    if (connection_ && state.isSearching != state_.isSearching) {
        dbus::call(
            connection_->bus,
            {bluez, connection_->adapter, adapterInterface},
            state.isSearching ? "StartDiscovery" : "StopDiscovery",
            nullptr,
            ending()
        );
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
        const auto proxy = connection_->objects->find(device, deviceInterface);
        if (connected && proxy && !dbus::isTrue(dbus::property(proxy.get(), "Paired").get())) {
            pair(device);
        } else {
            connect(device, connected);
        }
    });
}

void BluetoothService::forget(std::string device) {
    perform([this, device = std::move(device)] {
        if (!connection_ || connection_->adapter.empty()) {
            return;
        }
        dbus::call(
            connection_->bus,
            {bluez, connection_->adapter, adapterInterface},
            "RemoveDevice",
            g_variant_new("(o)", device.c_str()),
            ending(),
            [this, device](GVariant *) { finish(device, false); }
        );
    });
}

void BluetoothService::search(bool on) {
    perform([this, on] {
        isSearchWanted_ = on;
        read();
    });
}

void BluetoothService::pair(const std::string &device) {
    // Every time, since BlueZ may have started again. It does nothing the others.
    dbus::call(
        connection_->bus,
        {bluez, "/org/bluez", "org.bluez.AgentManager1"},
        "RegisterAgent",
        g_variant_new("(os)", agentPath, "NoInputNoOutput"),
        ending()
    );
    dbus::call(
        connection_->bus,
        {bluez, device, deviceInterface},
        "Pair",
        nullptr,
        ending(),
        [this, device](GVariant *reply) {
            if (!reply || !connection_) {
                finish(device, true);
                return;
            }
            // For it to come back by itself.
            dbus::setProperty(
                connection_->bus,
                {bluez, device, deviceInterface},
                "Trusted",
                g_variant_new_boolean(TRUE),
                ending()
            );
            connect(device, true);
        },
        connectingTimeout
    );
}

void BluetoothService::connect(const std::string &device, bool connected) {
    dbus::call(
        connection_->bus,
        {bluez, device, deviceInterface},
        connected ? "Connect" : "Disconnect",
        nullptr,
        ending(),
        [this, device, connected](GVariant *reply) { finish(device, connected && !reply); },
        connectingTimeout
    );
}

void BluetoothService::finish(const std::string &device, bool hasFailed) {
    connecting_.erase(device);
    if (hasFailed) {
        failed_.insert(device);
    }
    read();
}

} // namespace dewmorph
