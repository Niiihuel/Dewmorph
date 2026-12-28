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

    bool operator==(const BluetoothDevice &) const = default;
};

struct BluetoothState {
    // Whether the computer has it.
    bool isPresent = false;
    bool isOn = false;
    // The ones that are paired, by name.
    std::vector<BluetoothDevice> devices{};

    bool operator==(const BluetoothState &) const = default;
};

// The devices that were paired with the computer, through BlueZ.
class BluetoothService final : public SystemService {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const BluetoothState &)>;

    explicit BluetoothService(Handler changed);

    ~BluetoothService() override;

    void setOn(bool on);

    void setConnected(std::string device, bool connected);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    struct Connection;

    void read();

    const std::shared_ptr<Handler> handler_;
    BluetoothState state_;
    std::set<std::string> connecting_;
    std::set<std::string> failed_;
    std::unique_ptr<Connection> connection_;
};

} // namespace dewmorph
