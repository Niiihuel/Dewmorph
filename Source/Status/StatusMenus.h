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

std::vector<MenuItem> batteryMenu(const BatteryState &state, const StatusActions &actions);

// `asking` is the network whose password it asks for, or empty. A network that needs one calls `ask`.
std::vector<MenuItem> networkMenu(
    const NetworkState &state,
    const StatusActions &actions,
    const std::string &asking,
    const std::function<void(const std::string &network)> &ask
);

std::vector<MenuItem> bluetoothMenu(const BluetoothState &state, const StatusActions &actions);

} // namespace dewmorph
