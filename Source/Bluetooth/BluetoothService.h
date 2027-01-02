//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace dewmorph {

struct BluetoothDevice {
    // What BlueZ knows it by.
    std::string path;
    std::string name;
    // Of the icon naming specification, such as `audio-headset`.
    std::string iconName;
    bool isConnected = false;
    // Because it was asked for here.
    bool isConnecting = false;
    // The last time that it was asked for here.
    bool hasFailed = false;
    // Of its radio, such as `38:18:4C:00:00:00`.
    std::string address{};
    // From 0 to 100.
    std::optional<int> battery{};
    // The others are only near, and are paired when they are connected.
    bool isPaired = true;
    // Who made it and which one it is, such as `v004Cp201B`, when it says so.
    std::string model{};

    bool operator==(const BluetoothDevice &) const = default;
};

struct BluetoothState {
    // Whether the computer has it.
    bool isPresent = false;
    bool isOn = false;
    // Whether it looks for those that are near.
    bool isSearching = false;
    // The ones that are paired, by name, and then those that are near.
    std::vector<BluetoothDevice> devices{};

    bool operator==(const BluetoothState &) const = default;
};

// The devices that were paired with the computer and those that can be, through BlueZ.
class BluetoothService final : public SystemService {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const BluetoothState &)>;

    explicit BluetoothService(Handler changed);

    ~BluetoothService() override;

    void setOn(bool on);

    // It takes from the radio what the sound of a device needs, so only while somebody looks.
    void search(bool on);

    // One that is not paired is paired first.
    void setConnected(std::string device, bool connected);

    // It is disconnected, and no longer paired.
    void forget(std::string device);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    struct Connection;

    void read();

    void pair(const std::string &device);

    void connect(const std::string &device, bool connected);

    void finish(const std::string &device, bool hasFailed);

    const std::shared_ptr<Handler> handler_;
    BluetoothState state_;
    std::set<std::string> connecting_;
    std::set<std::string> failed_;
    bool isSearchWanted_ = false;
    std::unique_ptr<Connection> connection_;
};

} // namespace dewmorph
