//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Network/Addresses.h"
#include "Services/SystemBus.h"
#include <map>
#include <string>
#include <vector>

namespace dewmorph {

struct WiFiNetwork {
    // As it is told, which is what it is known by. It may not be text.
    std::string name;
    // From 1 to 3.
    int strength = 1;
    bool isSecured = false;
    // It was joined before, and needs no password.
    bool isKnown = false;
    // shortcut: false for the ones of companies, that ask for a user too, unless they are known; ask for one
    // when somebody has to join one from here.
    bool canJoin = true;
    bool isJoined = false;
    bool isJoining = false;
    // The last time that it was asked for here.
    bool hasFailed = false;
    // As a Mac tells them: `WPA2 Personal`, `5 GHz`.
    std::string security{};
    std::string band{};
    // Of the one in use, once it has them.
    std::string address{};
    std::string router{};
    IPSettings ip{};

    bool operator==(const WiFiNetwork &) const = default;
};

// A socket for a cable.
struct WiredLink {
    // As the kernel calls it, `enp3s0`.
    std::string name;
    bool isPlugged = false;
    bool isConnected = false;
    bool isConnecting = false;
    // "1 Gb/s", once there is a cable.
    std::string speed{};
    std::string address{};
    std::string router{};
    IPSettings ip{};

    bool operator==(const WiredLink &) const = default;
};

// A private network that goes through the others: a VPN.
struct Tunnel {
    // Of its settings in NetworkManager, which it is known by.
    std::string path;
    std::string name;
    // "WireGuard".
    std::string kind;
    bool isOn = false;
    bool isChanging = false;
    // The last time that it was asked for here.
    bool hasFailed = false;
    // Whether it is of those that ask who the user is, and what is not known of that.
    // shortcut: only OpenVPN's name and password; ask for what another plugin wants when somebody has one.
    bool hasPassword = false;
    bool needsUser = false;
    bool needsPassword = false;

    bool operator==(const Tunnel &) const = default;
};

struct NetworkState {
    // Whether there is who tells of them.
    bool isManaged = false;
    std::vector<WiredLink> wired{};
    // By name.
    std::vector<Tunnel> tunnels{};
    // Whether the computer has Wi-Fi.
    bool isPresent = false;
    bool isOn = false;
    // While it looks for the networks that there are, as it was asked to.
    bool isScanning = false;
    // The one in use, then the ones with more signal, and by name.
    std::vector<WiFiNetwork> networks{};

    // Of those settings, or null when no network that there is now has them.
    const IPSettings *addresses(const std::string &path) const;

    bool operator==(const NetworkState &) const = default;
};

// The Wi-Fi networks nearby, through NetworkManager.
class NetworkService final : public SystemService {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const NetworkState &)>;

    explicit NetworkService(Handler changed);

    ~NetworkService() override;

    void setOn(bool on);

    // Looks for the networks that there are now.
    void scan();

    // Without a password for one that is known or open. With one, a known network keeps it from now on.
    void join(std::string network, std::string password);

    // It does not come back to it by itself.
    void leave();

    // Its password goes too, and it is left if it is the one in use.
    void forget(std::string network);

    // Kept, and at once in the network that is in use, which is not left for it.
    void setAddresses(IPSettings wanted);

    void setWired(std::string name, bool isOn);

    void setTunnel(std::string path, bool isOn);

    // Who the user is there. With the password it is tried at once.
    void setTunnelUser(std::string path, std::string user);

    void setTunnelPassword(std::string path, std::string password);

    void removeTunnel(std::string path);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    struct Connection;
    struct AccessPoint;

    void read();

    // What networks are known, which only their settings say.
    void learn();

    void learn(const std::string &settings);

    void readWired(NetworkState &state);

    void readTunnels(NetworkState &state);

    // The ones in use, and how they are given.
    void readAddresses(GDBusProxy *device, std::string &address, std::string &router, IPSettings &ip);

    // Of the network that a device is in.
    std::string settingsOf(GDBusProxy *device) const;

    void applyAddresses(const std::string &path);

    void raise(const std::string &path);

    // One of the data of a tunnel, or of its secrets, which are not told with the others.
    void changeTunnel(
        const std::string &path,
        const char *name,
        const std::string &value,
        bool isSecret,
        std::function<void()> then
    );

    void changePassword(const std::string &settings, const std::string &password, std::function<void()> then);

    void activate(const std::string &settings, const AccessPoint &point);

    void add(const AccessPoint &point, const std::string &password);

    // The answer to what was asked for last, and what came of it.
    void joining(const std::string &active, const std::string &added);

    void finishJoining(bool joined);

    // That of this number, a moment later. The next one has another.
    void finishScan(uint64_t scan, unsigned delayInMilliseconds);

    void call(
        const std::string &path,
        const char *interface,
        const char *method,
        GVariant *arguments,
        std::function<void(GVariant *)> reply = {}
    );

    const std::shared_ptr<Handler> handler_;
    NetworkState state_;
    std::unique_ptr<Connection> connection_;
};

// Has NetworkManager take the settings of a VPN from a file, of WireGuard or of OpenVPN. Says why it could
// not, or nothing. It waits for it.
std::string importTunnel(const std::string &file);

} // namespace dewmorph
