//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Battery/BatteryService.h"
#include "Bluetooth/BluetoothService.h"
#include "Menus/MenuController.h"
#include "Network/NetworkService.h"
#include "Session/SessionService.h"
#include "Windows/CompositorService.h"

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
    std::function<void(SessionAction action)> session;
    std::function<void(WindowAction action)> window;
};

// What the menu of a Mac's apple has. What cannot be undone calls `confirm`, for its page.
std::vector<MenuSection> systemMenu(
    const StatusActions &actions,
    const std::function<void()> &openComputer,
    const std::function<void(SessionAction action)> &confirm
);

std::vector<MenuSection> computerPage(const Computer &computer, std::function<void()> back);

std::vector<MenuSection>
confirmationPage(SessionAction action, const StatusActions &actions, std::function<void()> back);

std::vector<MenuSection> applicationMenu(const ApplicationState &state, const StatusActions &actions);

std::vector<MenuSection> windowMenu(const ApplicationState &state, const StatusActions &actions);

// The month of today, and the others.
std::vector<MenuSection> clockMenu();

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
