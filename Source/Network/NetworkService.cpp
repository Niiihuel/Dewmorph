//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// How a network is joined, and its settings kept only once they work, comes from Noctalia's
// NetworkManagerService. Copyright (c) 2026 Noctalia Authors, MIT: see Licenses/Noctalia.txt.

#include "Network/NetworkService.h"
#include "Services/DBus.h"
#include <algorithm>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>

namespace dewmorph {
namespace {

constexpr const char *manager = "org.freedesktop.NetworkManager";
constexpr const char *managerPath = "/org/freedesktop/NetworkManager";
constexpr const char *deviceInterface = "org.freedesktop.NetworkManager.Device";
constexpr const char *wirelessInterface = "org.freedesktop.NetworkManager.Device.Wireless";
constexpr const char *pointInterface = "org.freedesktop.NetworkManager.AccessPoint";
constexpr const char *activeInterface = "org.freedesktop.NetworkManager.Connection.Active";
constexpr const char *settingsInterface = "org.freedesktop.NetworkManager.Settings.Connection";
constexpr const char *addressInterface = "org.freedesktop.NetworkManager.IP4Config";
constexpr const char *securitySetting = "802-11-wireless-security";

// NetworkManager's names for where a device and a connection are.
constexpr int devicePreparing = 40;
constexpr int deviceActivated = 100;
constexpr int connectionActivated = 2;
constexpr int connectionDeactivated = 4;

// What an access point asks for: any key, and of which kinds.
constexpr unsigned privacy = 0x1;
constexpr unsigned sharedKey = 0x100;
constexpr unsigned company = 0x200 | 0x2000;
constexpr unsigned simultaneous = 0x400;
constexpr unsigned opportunistic = 0x800 | 0x1000;

constexpr guint32 saveToDisk = 0x1;
// By then its connection is among the objects, or came and went.
constexpr unsigned settlingTime = 1000;

std::string bytes(GVariant *value) {
    if (!value || !g_variant_is_of_type(value, G_VARIANT_TYPE_BYTESTRING)) {
        return {};
    }
    gsize length = 0;
    const auto *data = static_cast<const char *>(g_variant_get_fixed_array(value, &length, 1));
    return {data, length};
}

// Of what may have several.
std::string firstAddress(GVariant *list) {
    if (!list || !g_variant_is_of_type(list, G_VARIANT_TYPE("aa{sv}")) || g_variant_n_children(list) == 0) {
        return {};
    }
    const dbus::Value first(g_variant_get_child_value(list, 0));
    return dbus::text(dbus::Value(g_variant_lookup_value(first.get(), "address", nullptr)).get());
}

} // namespace

struct NetworkService::AccessPoint {
    std::string path;
    double strength = -1;
    // Null for one that is open, and empty for one that cannot be joined from here.
    const char *keyManagement = nullptr;
    const char *security = "";
    const char *band = "";
};

struct NetworkService::Connection {
    struct Joining {
        std::string network;
        std::string active{};
        // Its settings, when they were made for this.
        std::string added{};
        // It was not known before.
        bool isNew = false;
        bool isSettled = false;
    };

    GDBusConnection *bus = nullptr;
    std::unique_ptr<dbus::ManagedObjects> objects;
    std::string device;
    // The strongest of each network.
    std::map<std::string, AccessPoint> points;
    // The network of each settings, empty for what is not Wi-Fi.
    std::map<std::string, std::string> known;
    std::optional<Joining> joining;
    std::string failed;
};

NetworkService::NetworkService(Handler changed) : handler_(std::make_shared<Handler>(std::move(changed))) {}

NetworkService::~NetworkService() = default;

void NetworkService::open(GDBusConnection *bus) {
    connection_ = std::make_unique<Connection>();
    connection_->bus = bus;
    connection_->objects =
        std::make_unique<dbus::ManagedObjects>(bus, manager, "/org/freedesktop", ending(), [this] {
            read();
        });
    connection_->objects->signaled = [this](const std::string &path, const std::string &signal) {
        if (signal == "Updated") {
            learn(path);
        }
    };
}

void NetworkService::close() {
    connection_.reset();
    read();
}

void NetworkService::call(
    const std::string &path,
    const char *interface,
    const char *method,
    GVariant *arguments,
    std::function<void(GVariant *)> reply
) {
    dbus::call(
        connection_->bus,
        {manager, path, interface},
        method,
        arguments,
        ending(),
        [this, reply = std::move(reply), from = connection_.get()](GVariant *value) {
            // Not that of a bus that is gone.
            if (reply && connection_.get() == from) {
                reply(value);
            }
        }
    );
}

void NetworkService::learn() {
    std::map<std::string, std::string> known;
    connection_->objects->forEach(settingsInterface, [&](GDBusProxy *proxy) {
        const std::string path = g_dbus_proxy_get_object_path(proxy);
        const auto before = connection_->known.find(path);
        if (before == connection_->known.end()) {
            learn(path);
        }
        known[path] = before != connection_->known.end() ? before->second : "";
    });
    connection_->known = std::move(known);
}

void NetworkService::learn(const std::string &path) {
    call(path, settingsInterface, "GetSettings", nullptr, [this, path](GVariant *reply) {
        const auto entry = connection_->known.find(path);
        if (!reply || entry == connection_->known.end()) {
            return;
        }
        const dbus::Value settings(g_variant_get_child_value(reply, 0));
        const dbus::Value wireless(
            g_variant_lookup_value(settings.get(), "802-11-wireless", G_VARIANT_TYPE_VARDICT)
        );
        const dbus::Value name(wireless ? g_variant_lookup_value(wireless.get(), "ssid", nullptr) : nullptr);
        if (std::string network = bytes(name.get()); network != entry->second) {
            entry->second = std::move(network);
            read();
        }
    });
}

void NetworkService::read() {
    NetworkState state;
    if (connection_) {
        const dbus::ManagedObjects &objects = *connection_->objects;
        learn();
        if (const auto proxy = objects.find(managerPath, manager)) {
            state.isOn = dbus::isTrue(dbus::property(proxy.get(), "WirelessEnabled").get());
        }

        // shortcut: the first device, as with Bluetooth's.
        dbus::Proxy wireless;
        objects.forEach(wirelessInterface, [&](GDBusProxy *proxy) {
            if (!wireless || std::string_view(g_dbus_proxy_get_object_path(proxy)) <
                                 g_dbus_proxy_get_object_path(wireless.get())) {
                wireless.reset(static_cast<GDBusProxy *>(g_object_ref(proxy)));
            }
        });
        state.isPresent = wireless != nullptr;
        connection_->device = wireless ? g_dbus_proxy_get_object_path(wireless.get()) : "";
        const auto device = objects.find(connection_->device, deviceInterface);
        const double does = device ? dbus::number(dbus::property(device.get(), "State").get()) : 0;
        const std::string active =
            wireless ? dbus::text(dbus::property(wireless.get(), "ActiveAccessPoint").get()) : "";

        connection_->points.clear();
        std::string activeNetwork;
        const char *activeBand = "";
        const dbus::Value list = wireless ? dbus::property(wireless.get(), "AccessPoints") : nullptr;
        const gsize count = list && g_variant_is_of_type(list.get(), G_VARIANT_TYPE_OBJECT_PATH_ARRAY)
                                ? g_variant_n_children(list.get())
                                : 0;
        for (gsize index = 0; state.isOn && index < count; ++index) {
            const char *path = nullptr;
            g_variant_get_child(list.get(), index, "&o", &path);
            const auto proxy = objects.find(path, pointInterface);
            const std::string name = proxy ? bytes(dbus::property(proxy.get(), "Ssid").get()) : "";
            // Hidden ones have no name.
            if (name.empty()) {
                continue;
            }
            const auto flags = [&](const char *property) {
                return static_cast<unsigned>(dbus::number(dbus::property(proxy.get(), property).get()));
            };
            const unsigned asks = flags("WpaFlags") | flags("RsnFlags");
            AccessPoint point{path, dbus::number(dbus::property(proxy.get(), "Strength").get())};
            // One that takes a password too is joined with it.
            point.keyManagement = asks & sharedKey                               ? "wpa-psk"
                                  : asks & simultaneous                          ? "sae"
                                  : asks & company                               ? ""
                                  : asks & opportunistic                         ? "owe"
                                  : asks != 0 || (flags("Flags") & privacy) != 0 ? ""
                                                                                 : nullptr;
            const bool takesBoth = (asks & sharedKey) && (asks & simultaneous);
            point.security = asks & company         ? "Enterprise"
                             : takesBoth            ? "WPA2/WPA3 Personal"
                             : asks & simultaneous  ? "WPA3 Personal"
                             : asks & sharedKey     ? flags("RsnFlags") ? "WPA2 Personal" : "WPA Personal"
                             : asks & opportunistic ? "Enhanced Open"
                             : point.keyManagement  ? "WEP"
                                                    : "None";
            const unsigned megahertz = flags("Frequency");
            point.band = megahertz >= 5925   ? "6 GHz"
                         : megahertz >= 4900 ? "5 GHz"
                         : megahertz > 0     ? "2.4 GHz"
                                             : "";
            if (point.path == active) {
                activeNetwork = name;
                activeBand = point.band;
            }
            auto &strongest = connection_->points[name];
            if (point.strength > strongest.strength) {
                strongest = std::move(point);
            }
        }

        if (auto &joining = connection_->joining; joining && !joining->active.empty()) {
            const auto proxy = objects.find(joining->active, activeInterface);
            const int at = proxy ? static_cast<int>(dbus::number(dbus::property(proxy.get(), "State").get()))
                           : joining->isSettled ? connectionDeactivated
                                                : 0;
            if (at == connectionActivated || at == connectionDeactivated) {
                finishJoining(at == connectionActivated);
            }
        }

        for (const auto &[name, point] : connection_->points) {
            WiFiNetwork network;
            network.name = name;
            network.strength = point.strength >= 67 ? 3 : point.strength >= 34 ? 2 : 1;
            network.isSecured = point.keyManagement && std::string_view(point.keyManagement) != "owe";
            const bool isAsked = connection_->joining && connection_->joining->network == name;
            const bool isNew = isAsked && connection_->joining->isNew;
            network.isKnown = !isNew && std::ranges::any_of(connection_->known, [&](const auto &entry) {
                return entry.second == name;
            });
            network.canJoin = network.isKnown || !point.keyManagement || *point.keyManagement;
            const bool isActive = name == activeNetwork;
            network.isJoined = isActive && does == deviceActivated;
            // While it goes from one to another, the device is still at the first.
            network.isJoining =
                !network.isJoined && (isAsked || (!connection_->joining && isActive &&
                                                  does >= devicePreparing && does < deviceActivated));
            network.hasFailed = !network.isJoined && !network.isJoining && connection_->failed == name;
            network.security = point.security;
            network.band = isActive ? activeBand : point.band;
            if (const auto addresses =
                    network.isJoined
                        ? objects.find(
                              dbus::text(dbus::property(device.get(), "Ip4Config").get()), addressInterface
                          )
                        : nullptr) {
                network.address = firstAddress(dbus::property(addresses.get(), "AddressData").get());
                network.router = dbus::text(dbus::property(addresses.get(), "Gateway").get());
            }
            state.networks.push_back(std::move(network));
        }
        std::ranges::sort(state.networks, {}, [](const WiFiNetwork &network) {
            return std::tuple(!network.isJoined, -network.strength, std::string_view(network.name));
        });
    }
    if (state != state_) {
        state_ = state;
        performOnMainThread([handler = handler_, state = std::move(state)] { (*handler)(state); });
    }
}

void NetworkService::setOn(bool on) {
    perform([this, on] {
        if (!connection_) {
            return;
        }
        dbus::setProperty(
            connection_->bus,
            {manager, managerPath, manager},
            "WirelessEnabled",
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

void NetworkService::scan() {
    perform([this] {
        if (connection_ && !connection_->device.empty()) {
            call(connection_->device, wirelessInterface, "RequestScan", g_variant_new("(a{sv})", nullptr));
        }
    });
}

void NetworkService::leave() {
    perform([this] {
        if (connection_ && !connection_->device.empty()) {
            call(connection_->device, deviceInterface, "Disconnect", nullptr);
        }
    });
}

void NetworkService::forget(std::string network) {
    perform([this, network = std::move(network)] {
        if (!connection_) {
            return;
        }
        for (const auto &[settings, name] : connection_->known) {
            if (name == network) {
                call(settings, settingsInterface, "Delete", nullptr);
            }
        }
    });
}

void NetworkService::join(std::string network, std::string password) {
    perform([this, network = std::move(network), password = std::move(password)] {
        const auto found =
            connection_ ? connection_->points.find(network) : decltype(connection_->points.end()){};
        if (!connection_ || found == connection_->points.end()) {
            return;
        }
        const AccessPoint point = found->second;
        if (connection_->joining) {
            // The other one gives way, and its settings must not stay.
            finishJoining(false);
        }
        connection_->failed.clear();
        const auto known = std::ranges::find_if(connection_->known, [&](const auto &entry) {
            return entry.second == network;
        });
        connection_->joining = {.network = network, .isNew = known == connection_->known.end()};
        if (connection_->joining->isNew) {
            add(point, password);
        } else if (password.empty()) {
            // The best of its settings, which NetworkManager chooses.
            activate("/", point);
        } else {
            changePassword(known->first, password, [this, settings = known->first, point] {
                activate(settings, point);
            });
        }
        read();
    });
}

void NetworkService::activate(const std::string &settings, const AccessPoint &point) {
    call(
        managerPath,
        manager,
        "ActivateConnection",
        g_variant_new("(ooo)", settings.c_str(), connection_->device.c_str(), point.path.c_str()),
        [this, network = connection_->joining->network](GVariant *reply) {
            const char *active = "";
            if (reply) {
                g_variant_get(reply, "(&o)", &active);
            }
            if (connection_->joining && connection_->joining->network == network) {
                joining(active, "");
            }
        }
    );
}

void NetworkService::add(const AccessPoint &point, const std::string &password) {
    // NetworkManager fills in the rest from the access point.
    GVariantBuilder settings;
    g_variant_builder_init(&settings, G_VARIANT_TYPE("a{sa{sv}}"));
    if (point.keyManagement) {
        GVariantBuilder security;
        g_variant_builder_init(&security, G_VARIANT_TYPE_VARDICT);
        g_variant_builder_add(&security, "{sv}", "key-mgmt", g_variant_new_string(point.keyManagement));
        if (!password.empty()) {
            g_variant_builder_add(&security, "{sv}", "psk", g_variant_new_string(password.c_str()));
        }
        g_variant_builder_add(&settings, "{sa{sv}}", securitySetting, &security);
    }
    // They are only kept once they work.
    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&options, "{sv}", "persist", g_variant_new_string("memory"));
    call(
        managerPath,
        manager,
        "AddAndActivateConnection2",
        g_variant_new(
            "(a{sa{sv}}ooa{sv})", &settings, connection_->device.c_str(), point.path.c_str(), &options
        ),
        [this, network = connection_->joining->network](GVariant *reply) {
            const char *added = "";
            const char *active = "";
            if (reply) {
                g_variant_get(reply, "(&o&oa{sv})", &added, &active, nullptr);
            }
            if (connection_->joining && connection_->joining->network == network) {
                joining(active, added);
            } else if (*added) {
                call(added, settingsInterface, "Delete", nullptr);
            }
        }
    );
}

void NetworkService::changePassword(
    const std::string &settings, const std::string &password, std::function<void()> then
) {
    const auto fail = [this, network = connection_->joining->network] {
        if (connection_->joining && connection_->joining->network == network) {
            joining("", "");
        }
    };
    call(settings, settingsInterface, "GetSettings", nullptr, [=, this](GVariant *reply) {
        if (!reply) {
            fail();
            return;
        }
        // The same ones, but for the password.
        GVariantBuilder changed;
        g_variant_builder_init(&changed, G_VARIANT_TYPE("a{sa{sv}}"));
        const dbus::Value all(g_variant_get_child_value(reply, 0));
        for (gsize index = 0; index < g_variant_n_children(all.get()); ++index) {
            const char *name = nullptr;
            GVariant *setting = nullptr;
            g_variant_get_child(all.get(), index, "{&s@a{sv}}", &name, &setting);
            const dbus::Value owned(setting);
            if (std::string_view(name) == securitySetting) {
                GVariantDict security;
                g_variant_dict_init(&security, setting);
                g_variant_dict_insert(&security, "psk", "s", password.c_str());
                g_variant_dict_remove(&security, "psk-flags");
                g_variant_builder_add(&changed, "{s@a{sv}}", name, g_variant_dict_end(&security));
            } else {
                g_variant_builder_add(&changed, "{s@a{sv}}", name, setting);
            }
        }
        call(
            settings,
            settingsInterface,
            "Update",
            g_variant_new("(a{sa{sv}})", &changed),
            [=](GVariant *reply) { reply ? then() : fail(); }
        );
    });
}

void NetworkService::joining(const std::string &active, const std::string &added) {
    auto &joining = *connection_->joining;
    joining.active = active;
    joining.added = added;
    if (active.empty()) {
        finishJoining(false);
    } else {
        perform(
            [this, active] {
                if (connection_ && connection_->joining && connection_->joining->active == active) {
                    connection_->joining->isSettled = true;
                    read();
                }
            },
            settlingTime
        );
    }
    read();
}

void NetworkService::finishJoining(bool joined) {
    const Connection::Joining joining = *std::exchange(connection_->joining, std::nullopt);
    if (!joined) {
        connection_->failed = joining.network;
    }
    if (joining.added.empty()) {
        return;
    }
    if (joined) {
        call(
            joining.added,
            settingsInterface,
            "Update2",
            g_variant_new("(a{sa{sv}}ua{sv})", nullptr, saveToDisk, nullptr)
        );
    } else {
        // Until it is gone.
        connection_->known[joining.added].clear();
        call(joining.added, settingsInterface, "Delete", nullptr);
    }
}

} // namespace dewmorph
