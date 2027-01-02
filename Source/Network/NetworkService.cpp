//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// How a network is joined, and its settings kept only once they work, comes from Noctalia's
// NetworkManagerService. Copyright (c) 2026 Noctalia Authors, MIT: see Licenses/Noctalia.txt.

#include "Network/NetworkService.h"
#include "Language/Language.h"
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
constexpr const char *wiredInterface = "org.freedesktop.NetworkManager.Device.Wired";
constexpr const char *openVPN = "org.freedesktop.NetworkManager.openvpn";
constexpr const char *securitySetting = "802-11-wireless-security";

// NetworkManager's names for where a device and a connection are.
constexpr int devicePreparing = 40;
constexpr int deviceActivated = 100;
constexpr int deviceUnplugged = 20;
constexpr double deviceOfCable = 1;
constexpr int connectionActivating = 1;
constexpr int connectionActivated = 2;
constexpr int connectionDeactivating = 3;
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
// A look that ends at once is seen too, and one that never ends is over by then.
constexpr unsigned scanSeen = 1200;
constexpr unsigned longestScan = 15000;

std::string bytes(GVariant *value) {
    if (!value || !g_variant_is_of_type(value, G_VARIANT_TYPE_BYTESTRING)) {
        return {};
    }
    gsize length = 0;
    const auto *data = static_cast<const char *>(g_variant_get_fixed_array(value, &length, 1));
    return {data, length};
}

// Those of one of the lists of a network in use.
std::vector<dbus::Value> itemsOf(const dbus::Value &list) {
    std::vector<dbus::Value> items;
    if (list && g_variant_is_of_type(list.get(), G_VARIANT_TYPE("aa{sv}"))) {
        for (gsize index = 0; index < g_variant_n_children(list.get()); ++index) {
            items.emplace_back(g_variant_get_child_value(list.get(), index));
        }
    }
    return items;
}

double lastScanOf(GDBusProxy *wireless) {
    return dbus::number(dbus::property(wireless, "LastScan").get());
}

std::string textIn(GVariant *settings, const char *name) {
    return settings ? dbus::text(dbus::Value(g_variant_lookup_value(settings, name, nullptr)).get()) : "";
}

// Nothing for the settings of something else.
std::optional<Tunnel> tunnelOf(const std::string &path, GVariant *settings) {
    const dbus::Value connection(g_variant_lookup_value(settings, "connection", G_VARIANT_TYPE_VARDICT));
    const std::string type = textIn(connection.get(), "type");
    Tunnel tunnel{.path = path, .name = textIn(connection.get(), "id"), .kind = "WireGuard"};
    if (type == "wireguard") {
        return tunnel;
    }
    if (type != "vpn") {
        return std::nullopt;
    }
    const dbus::Value plugin(g_variant_lookup_value(settings, "vpn", G_VARIANT_TYPE_VARDICT));
    const std::string service = textIn(plugin.get(), "service-type");
    tunnel.kind = service.substr(service.rfind('.') + 1);
    if (service == openVPN) {
        const dbus::Value data(g_variant_lookup_value(plugin.get(), "data", G_VARIANT_TYPE("a{ss}")));
        const auto has = [&](const char *name) {
            const char *value = "";
            return data && g_variant_lookup(data.get(), name, "&s", &value) ? std::string_view(value) : "";
        };
        tunnel.kind = "OpenVPN";
        tunnel.hasPassword = has("connection-type").starts_with("password");
        tunnel.needsUser = tunnel.hasPassword && has("username").empty();
        // Of the others NetworkManager would ask a program that asks the user.
        tunnel.needsPassword = tunnel.hasPassword && has("password-flags") != "0";
    }
    return tunnel;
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
    struct Scan {
        uint64_t number = 0;
        // When the one before ended, as the device tells it.
        double before = 0;
        bool isEnding = false;
    };
    std::optional<Scan> scan;
    uint64_t lastScan = 0;
    std::string failed;

    // The one that was asked for last, until it is on or is not.
    struct Raising {
        std::string path;
        std::string active{};
        bool isSettled = false;
    };

    // Of each settings, but for the tunnels.
    std::map<std::string, IPSettings> addresses;
    std::string failedAddresses;

    std::map<std::string, Tunnel> tunnels;
    std::optional<Raising> raising;
    std::string failedTunnel;
};

const IPSettings *NetworkState::addresses(const std::string &path) const {
    const auto isIt = [&](const auto &each) { return !path.empty() && each.ip.path == path; };
    const auto network = std::ranges::find_if(networks, isIt);
    if (network != networks.end()) {
        return &network->ip;
    }
    const auto link = std::ranges::find_if(wired, isIt);
    return link != wired.end() ? &link->ip : nullptr;
}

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
    const auto isGone = [&](const auto &each) { return !connection_->known.contains(each.first); };
    std::erase_if(connection_->tunnels, isGone);
    std::erase_if(connection_->addresses, isGone);
}

void NetworkService::learn(const std::string &path) {
    call(path, settingsInterface, "GetSettings", nullptr, [this, path](GVariant *reply) {
        const auto entry = connection_->known.find(path);
        if (!reply || entry == connection_->known.end()) {
            return;
        }
        const dbus::Value settings(g_variant_get_child_value(reply, 0));
        if (auto tunnel = tunnelOf(path, settings.get())) {
            connection_->tunnels[path] = std::move(*tunnel);
            read();
            return;
        }
        const dbus::Value addresses(g_variant_lookup_value(settings.get(), "ipv4", G_VARIANT_TYPE_VARDICT));
        IPSettings ip = dewmorph::readAddresses(addresses.get());
        ip.path = path;
        const dbus::Value wireless(
            g_variant_lookup_value(settings.get(), "802-11-wireless", G_VARIANT_TYPE_VARDICT)
        );
        const dbus::Value name(wireless ? g_variant_lookup_value(wireless.get(), "ssid", nullptr) : nullptr);
        std::string network = bytes(name.get());
        if (IPSettings &before = connection_->addresses[path]; network != entry->second || ip != before) {
            entry->second = std::move(network);
            before = std::move(ip);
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
            state.isManaged = true;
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
        if (auto &scan = connection_->scan) {
            if (!state.isOn || !wireless) {
                scan.reset();
            } else if (!scan->isEnding && lastScanOf(wireless.get()) != scan->before) {
                scan->isEnding = true;
                finishScan(scan->number, scanSeen);
            }
        }
        state.isScanning = connection_->scan.has_value();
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
            point.security = asks & company         ? tr("Enterprise")
                             : takesBoth            ? "WPA2/WPA3 Personal"
                             : asks & simultaneous  ? "WPA3 Personal"
                             : asks & sharedKey     ? flags("RsnFlags") ? "WPA2 Personal" : "WPA Personal"
                             : asks & opportunistic ? tr("Enhanced Open")
                             : point.keyManagement  ? "WEP"
                                                    : tr("None");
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
            if (network.isJoined) {
                readAddresses(device.get(), network.address, network.router, network.ip);
            } else if (!isNew) {
                const auto settings = std::ranges::find_if(connection_->addresses, [&](const auto &each) {
                    const auto known = connection_->known.find(each.first);
                    return known != connection_->known.end() && known->second == name;
                });
                network.ip = settings != connection_->addresses.end() ? settings->second : IPSettings{};
                network.ip.hasFailed =
                    !network.ip.path.empty() && network.ip.path == connection_->failedAddresses;
            }
            state.networks.push_back(std::move(network));
        }
        std::ranges::sort(state.networks, {}, [](const WiFiNetwork &network) {
            return std::tuple(!network.isJoined, -network.strength, std::string_view(network.name));
        });
    }
    if (connection_ && state.isManaged) {
        readWired(state);
        readTunnels(state);
    }
    if (state != state_) {
        state_ = state;
        performOnMainThread([handler = handler_, state = std::move(state)] { (*handler)(state); });
    }
}

void NetworkService::readWired(NetworkState &state) {
    const dbus::ManagedObjects &objects = *connection_->objects;
    objects.forEach(wiredInterface, [&](GDBusProxy *cable) {
        const auto device = objects.find(g_dbus_proxy_get_object_path(cable), deviceInterface);
        const auto number = [](const dbus::Proxy &proxy, const char *name) {
            return dbus::number(dbus::property(proxy.get(), name).get());
        };
        // Those of virtual machines and of containers have one too.
        if (!device || number(device, "DeviceType") != deviceOfCable) {
            return;
        }
        const double at = number(device, "State");
        WiredLink link{
            .name = dbus::text(dbus::property(device.get(), "Interface").get()),
            .isPlugged = at > deviceUnplugged,
            .isConnected = at == deviceActivated,
            .isConnecting = at >= devicePreparing && at < deviceActivated
        };
        const auto speed = static_cast<int>(dbus::number(dbus::property(cable, "Speed").get()));
        if (link.isPlugged && speed > 0) {
            g_autofree char *text =
                speed < 1000 ? g_strdup_printf("%d Mb/s", speed) : g_strdup_printf("%g Gb/s", speed / 1000.0);
            link.speed = text;
        }
        if (link.isConnected) {
            readAddresses(device.get(), link.address, link.router, link.ip);
        }
        state.wired.push_back(std::move(link));
    });
    std::ranges::sort(state.wired, {}, &WiredLink::name);
}

std::string NetworkService::settingsOf(GDBusProxy *device) const {
    const auto active = connection_->objects->find(
        dbus::text(dbus::property(device, "ActiveConnection").get()), activeInterface
    );
    return active ? dbus::text(dbus::property(active.get(), "Connection").get()) : "";
}

void NetworkService::readAddresses(
    GDBusProxy *device, std::string &address, std::string &router, IPSettings &ip
) {
    const std::string path = settingsOf(device);
    if (const auto found = connection_->addresses.find(path); found != connection_->addresses.end()) {
        ip = found->second;
        ip.hasFailed = path == connection_->failedAddresses;
    }
    const auto used =
        connection_->objects->find(dbus::text(dbus::property(device, "Ip4Config").get()), addressInterface);
    if (!used) {
        return;
    }
    router = dbus::text(dbus::property(used.get(), "Gateway").get());
    for (const auto &server : itemsOf(dbus::property(used.get(), "NameserverData"))) {
        ip.given += (ip.given.empty() ? "" : ", ") + textIn(server.get(), "address");
    }
    const auto all = itemsOf(dbus::property(used.get(), "AddressData"));
    if (all.empty()) {
        return;
    }
    address = textIn(all.front().get(), "address");
    if (!ip.isManual) {
        const dbus::Value prefix(g_variant_lookup_value(all.front().get(), "prefix", nullptr));
        ip.address = address;
        ip.mask = maskOf(static_cast<unsigned>(dbus::number(prefix.get())));
        ip.router = router;
    }
}

void NetworkService::setAddresses(IPSettings wanted) {
    perform([this, wanted = std::move(wanted)] {
        if (!connection_ || !connection_->addresses.contains(wanted.path) || wrongIn(wanted).any()) {
            return;
        }
        connection_->failedAddresses.clear();
        const auto fail = [this, path = wanted.path] {
            connection_->failedAddresses = path;
            read();
        };
        call(wanted.path, settingsInterface, "GetSettings", nullptr, [=, this](GVariant *reply) {
            if (!reply) {
                fail();
                return;
            }
            // Its password does not come with them, and NetworkManager keeps the one that it has.
            const dbus::Value all(g_variant_get_child_value(reply, 0));
            const dbus::Value before(g_variant_lookup_value(all.get(), "ipv4", G_VARIANT_TYPE_VARDICT));
            GVariantBuilder settings;
            g_variant_builder_init(&settings, G_VARIANT_TYPE("a{sa{sv}}"));
            for (gsize index = 0; index < g_variant_n_children(all.get()); ++index) {
                const dbus::Value entry(g_variant_get_child_value(all.get(), index));
                const dbus::Value name(g_variant_get_child_value(entry.get(), 0));
                if (dbus::text(name.get()) != "ipv4") {
                    g_variant_builder_add_value(&settings, entry.get());
                }
            }
            g_variant_builder_add(&settings, "{s@a{sv}}", "ipv4", writeAddresses(before.get(), wanted));
            call(
                wanted.path,
                settingsInterface,
                "Update",
                g_variant_new("(a{sa{sv}})", &settings),
                [=, this](GVariant *reply) { reply ? applyAddresses(wanted.path) : fail(); }
            );
        });
    });
}

void NetworkService::applyAddresses(const std::string &path) {
    std::string device;
    connection_->objects->forEach(deviceInterface, [&](GDBusProxy *proxy) {
        if (settingsOf(proxy) == path) {
            device = g_dbus_proxy_get_object_path(proxy);
        }
    });
    if (device.empty()) {
        return;
    }
    // Those that it has now, of any version.
    call(
        device,
        deviceInterface,
        "Reapply",
        g_variant_new("(a{sa{sv}}tu)", nullptr, guint64{0}, 0U),
        [this, path, device](GVariant *reply) {
            if (!reply) {
                // It has to be joined again for some.
                call(
                    managerPath,
                    manager,
                    "ActivateConnection",
                    g_variant_new("(ooo)", path.c_str(), device.c_str(), "/")
                );
            }
        }
    );
}

void NetworkService::readTunnels(NetworkState &state) {
    const dbus::ManagedObjects &objects = *connection_->objects;
    std::map<std::string, int> active;
    objects.forEach(activeInterface, [&](GDBusProxy *proxy) {
        active[dbus::text(dbus::property(proxy, "Connection").get())] =
            static_cast<int>(dbus::number(dbus::property(proxy, "State").get()));
    });
    const auto stateOf = [&](const std::string &path) {
        const auto found = active.find(path);
        return found == active.end() ? 0 : found->second;
    };
    if (auto &raising = connection_->raising; raising && !raising->active.empty()) {
        const int at = stateOf(raising->path);
        if (at == connectionActivated) {
            raising.reset();
        } else if (at == connectionDeactivated || (at == 0 && raising->isSettled)) {
            connection_->failedTunnel = raising->path;
            raising.reset();
        }
    }
    for (const auto &[path, known] : connection_->tunnels) {
        Tunnel tunnel = known;
        const int at = stateOf(path);
        tunnel.isOn = at == connectionActivated;
        tunnel.isChanging = at == connectionActivating || at == connectionDeactivating ||
                            (connection_->raising && connection_->raising->path == path);
        tunnel.hasFailed = !tunnel.isOn && !tunnel.isChanging && connection_->failedTunnel == path;
        state.tunnels.push_back(std::move(tunnel));
    }
    std::ranges::sort(state.tunnels, {}, [](const Tunnel &each) { return std::tie(each.name, each.path); });
}

void NetworkService::setWired(std::string name, bool isOn) {
    perform([this, name = std::move(name), isOn] {
        if (!connection_) {
            return;
        }
        std::string path;
        connection_->objects->forEach(deviceInterface, [&](GDBusProxy *proxy) {
            if (dbus::text(dbus::property(proxy, "Interface").get()) == name) {
                path = g_dbus_proxy_get_object_path(proxy);
            }
        });
        if (path.empty()) {
            return;
        }
        if (isOn) {
            // NetworkManager chooses its settings.
            call(managerPath, manager, "ActivateConnection", g_variant_new("(ooo)", "/", path.c_str(), "/"));
        } else {
            call(path, deviceInterface, "Disconnect", nullptr);
        }
    });
}

void NetworkService::setTunnel(std::string path, bool isOn) {
    perform([this, path = std::move(path), isOn] {
        if (!connection_ || !connection_->tunnels.contains(path)) {
            return;
        }
        if (isOn) {
            raise(path);
            return;
        }
        connection_->raising.reset();
        connection_->objects->forEach(activeInterface, [&](GDBusProxy *proxy) {
            if (dbus::text(dbus::property(proxy, "Connection").get()) == path) {
                call(
                    managerPath,
                    manager,
                    "DeactivateConnection",
                    g_variant_new("(o)", g_dbus_proxy_get_object_path(proxy))
                );
            }
        });
        read();
    });
}

void NetworkService::raise(const std::string &path) {
    connection_->failedTunnel.clear();
    connection_->raising = {.path = path};
    call(
        managerPath,
        manager,
        "ActivateConnection",
        g_variant_new("(ooo)", path.c_str(), "/", "/"),
        [this, path](GVariant *reply) {
            auto &raising = connection_->raising;
            if (!raising || raising->path != path) {
                return;
            }
            if (!reply) {
                connection_->failedTunnel = path;
                raising.reset();
                read();
                return;
            }
            const char *active = "";
            g_variant_get(reply, "(&o)", &active);
            raising->active = active;
            perform(
                [this, active = raising->active] {
                    if (connection_ && connection_->raising && connection_->raising->active == active) {
                        connection_->raising->isSettled = true;
                        read();
                    }
                },
                settlingTime
            );
            read();
        }
    );
    read();
}

void NetworkService::setTunnelUser(std::string path, std::string user) {
    perform([this, path = std::move(path), user = std::move(user)] {
        if (connection_ && connection_->tunnels.contains(path)) {
            changeTunnel(path, "username", user, false, [] {});
        }
    });
}

void NetworkService::setTunnelPassword(std::string path, std::string password) {
    perform([this, path = std::move(path), password = std::move(password)] {
        if (connection_ && connection_->tunnels.contains(path)) {
            changeTunnel(path, "password", password, true, [this, path] { raise(path); });
        }
    });
}

void NetworkService::removeTunnel(std::string path) {
    perform([this, path = std::move(path)] {
        if (connection_ && connection_->tunnels.contains(path)) {
            call(path, settingsInterface, "Delete", nullptr);
        }
    });
}

void NetworkService::changeTunnel(
    const std::string &path,
    const char *name,
    const std::string &value,
    bool isSecret,
    std::function<void()> then
) {
    const auto change = [=, this](const dbus::Value &all, GVariant *kept) {
        GVariantBuilder changed;
        g_variant_builder_init(&changed, G_VARIANT_TYPE("a{sa{sv}}"));
        for (gsize index = 0; index < g_variant_n_children(all.get()); ++index) {
            const char *setting = nullptr;
            GVariant *values = nullptr;
            g_variant_get_child(all.get(), index, "{&s@a{sv}}", &setting, &values);
            const dbus::Value owned(values);
            if (std::string_view(setting) != "vpn") {
                g_variant_builder_add(&changed, "{s@a{sv}}", setting, values);
                continue;
            }
            const auto with = [&](GVariant *from, const std::map<std::string, std::string> &more) {
                std::map<std::string, std::string> texts;
                const dbus::Value list(from);
                for (gsize each = 0; list && each < g_variant_n_children(list.get()); ++each) {
                    const char *key = "";
                    const char *text = "";
                    g_variant_get_child(list.get(), each, "{&s&s}", &key, &text);
                    texts[key] = text;
                }
                for (const auto &[key, text] : more) {
                    texts[key] = text;
                }
                GVariantBuilder builder;
                g_variant_builder_init(&builder, G_VARIANT_TYPE("a{ss}"));
                for (const auto &[key, text] : texts) {
                    g_variant_builder_add(&builder, "{ss}", key.c_str(), text.c_str());
                }
                return g_variant_builder_end(&builder);
            };
            const auto lookUp = [](GVariant *from, const char *key) {
                return from ? g_variant_lookup_value(from, key, G_VARIANT_TYPE("a{ss}")) : nullptr;
            };
            const dbus::Value before(
                kept ? g_variant_lookup_value(kept, "vpn", G_VARIANT_TYPE_VARDICT) : nullptr
            );
            using Texts = std::map<std::string, std::string>;
            GVariantDict plugin;
            g_variant_dict_init(&plugin, values);
            // Without this NetworkManager does not keep it.
            g_variant_dict_insert_value(
                &plugin,
                "data",
                with(
                    lookUp(values, "data"),
                    isSecret ? Texts{{std::string(name) + "-flags", "0"}} : Texts{{name, value}}
                )
            );
            g_variant_dict_insert_value(
                &plugin,
                "secrets",
                with(lookUp(before.get(), "secrets"), isSecret ? Texts{{name, value}} : Texts{})
            );
            g_variant_builder_add(&changed, "{s@a{sv}}", setting, g_variant_dict_end(&plugin));
        }
        call(
            path,
            settingsInterface,
            "Update",
            g_variant_new("(a{sa{sv}})", &changed),
            [then](GVariant *reply) {
                if (reply) {
                    then();
                }
            }
        );
    };
    call(path, settingsInterface, "GetSettings", nullptr, [=, this](GVariant *reply) {
        if (!reply) {
            return;
        }
        // Its other secrets would be lost, since the settings come without them.
        const std::shared_ptr<GVariant> all(g_variant_get_child_value(reply, 0), g_variant_unref);
        call(
            path,
            settingsInterface,
            "GetSecrets",
            g_variant_new("(s)", "vpn"),
            [change, all](GVariant *secrets) {
                const dbus::Value kept(secrets ? g_variant_get_child_value(secrets, 0) : nullptr);
                change(dbus::Value(g_variant_ref(all.get())), kept.get());
            }
        );
    });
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
        if (!connection_ || connection_->device.empty() || connection_->scan) {
            return;
        }
        const auto wireless = connection_->objects->find(connection_->device, wirelessInterface);
        const uint64_t number = ++connection_->lastScan;
        connection_->scan = {.number = number, .before = wireless ? lastScanOf(wireless.get()) : 0};
        call(
            connection_->device,
            wirelessInterface,
            "RequestScan",
            g_variant_new("(a{sv})", nullptr),
            [this, number](GVariant *reply) {
                if (!reply) {
                    // It has just looked, and what it knows is what there is.
                    finishScan(number, scanSeen);
                }
            }
        );
        finishScan(number, longestScan);
        read();
    });
}

void NetworkService::finishScan(uint64_t scan, unsigned delayInMilliseconds) {
    perform(
        [this, scan] {
            if (connection_ && connection_->scan && connection_->scan->number == scan) {
                connection_->scan.reset();
                read();
            }
        },
        delayInMilliseconds
    );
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

std::string importTunnel(const std::string &file) {
    g_autofree char *text = nullptr;
    if (!g_file_get_contents(file.c_str(), &text, nullptr, nullptr)) {
        return tr("The file cannot be read");
    }
    const bool isWireGuard = std::string_view(text).find("[Interface]") != std::string_view::npos;
    const auto run = [](std::vector<const char *> words, std::string &said) {
        words.insert(words.begin(), "nmcli");
        words.push_back(nullptr);
        g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(
            static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_MERGE)
        );
        g_subprocess_launcher_setenv(launcher, "LC_ALL", "C.UTF-8", true);
        g_autoptr(GSubprocess) program = g_subprocess_launcher_spawnv(launcher, words.data(), nullptr);
        g_autofree char *output = nullptr;
        if (!program ||
            !g_subprocess_communicate_utf8(program, nullptr, nullptr, &output, nullptr, nullptr)) {
            said = tr("NetworkManager is not there");
            return false;
        }
        said = output ? g_strstrip(output) : "";
        return g_subprocess_get_if_exited(program) && g_subprocess_get_exit_status(program) == 0;
    };
    std::string said;
    if (!run(
            {"connection", "import", "type", isWireGuard ? "wireguard" : "openvpn", "file", file.c_str()},
            said
        )) {
        return said.starts_with("Error: ") ? said.substr(7) : said;
    }
    // "Connection 'home' (0d5…) successfully added." It is on only when it is asked for, and not from now on.
    const size_t start = said.rfind(" (");
    const size_t end = said.find(')', start);
    if (start != std::string::npos && end != std::string::npos) {
        const std::string id = said.substr(start + 2, end - start - 2);
        run({"connection", "modify", "uuid", id.c_str(), "connection.autoconnect", "no"}, said);
    }
    return "";
}

} // namespace dewmorph
