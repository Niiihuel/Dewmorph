//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Battery/BatteryService.h"
#include "Bluetooth/BluetoothService.h"
#include "Menus/MenuController.h"
#include "Network/NetworkService.h"

namespace dewmorph {

// What the menus ask for. They show it once the services tell that it is so.
struct StatusActions {
    std::function<void(const std::string &mode)> setPowerMode;
    std::function<void(bool on)> setWiFi;
    std::function<void()> scan;
    std::function<void(const std::string &network, const std::string &password)> join;
    std::function<void()> leave;
    std::function<void(bool on)> setBluetooth;
    std::function<void(const std::string &device, bool connected)> setConnected;
};

std::vector<MenuSection> batteryMenu(const BatteryState &state, const StatusActions &actions);

// A network calls `open`, for its page.
std::vector<MenuSection> networkMenu(
    const NetworkState &state,
    const StatusActions &actions,
    const std::function<void(const std::string &network)> &open
);

// What can be done with a network.
std::vector<MenuSection>
networkPage(const WiFiNetwork &network, const StatusActions &actions, std::function<void()> back);

std::vector<MenuSection> bluetoothMenu(const BluetoothState &state, const StatusActions &actions);

} // namespace dewmorph
