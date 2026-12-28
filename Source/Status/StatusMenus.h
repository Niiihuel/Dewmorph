//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Battery/BatteryService.h"
#include "Bluetooth/BluetoothService.h"
#include "ControlCenter/ControlGrid.h"
#include "Media/ItemPlayer.h"
#include "Menus/MenuController.h"
#include "Network/NetworkService.h"
#include "Notifications/NotificationService.h"
#include "Screenshots/ScreenshotService.h"
#include "Session/SessionService.h"
#include "Tray/TrayService.h"
#include "Windows/CompositorService.h"
#include <chrono>
#include <filesystem>
#include <optional>

namespace dewmorph {

// Until when notifications do not disturb, or nothing while they do. `untilTurnedOff` has no end.
using Quiet = std::optional<std::chrono::local_seconds>;

inline constexpr std::chrono::local_seconds untilTurnedOff = std::chrono::local_seconds::max();

// A program that uses a microphone or a camera of the computer now.
struct Capture {
    std::string program;
    bool hasMicrophone = false;
    bool hasCamera = false;

    bool operator==(const Capture &) const = default;
};

// What the menus ask for. They show it once the services tell that it is so.
struct StatusActions {
    std::function<void(const std::string &mode)> setPowerMode;
    std::function<void(bool on)> setWiFi;
    std::function<void()> scan;
    std::function<void(const std::string &network, const std::string &password)> join;
    std::function<void()> leave;
    std::function<void(const std::string &network)> forget;
    std::function<void(bool on)> setBluetooth;
    std::function<void(const std::string &device, bool connected)> setConnected;
    std::function<void(SessionAction action)> session;
    std::function<void(WindowAction action)> window;
    std::function<void(double level)> setBrightness;
    std::function<void(const std::vector<uint32_t> &nodes, double volume)> setVolume;
    std::function<void(uint32_t node)> setOutput;
    MediaActions media;
    NotificationActions notifications;
    TrayActions tray;
    std::function<void(bool isDark)> setDark;
    std::function<void(bool on)> setNightShift;
    // The header does this one itself. What is here is told of it, to keep it.
    std::function<void(Quiet until)> setDoNotDisturb{};
    // Of the whole screen, once the menus are gone. The header does this one too, with the others.
    std::function<void()> takeScreenshot{};
    // Calls `saved` with where it is and a small one, if it can be kept.
    std::function<void(std::shared_ptr<const morphglass::Image> picture, ScreenshotService::Handler saved)>
        saveScreenshot{};
    std::function<void(const std::filesystem::path &file)> openScreenshot{};
    // Where the user has put the controls, to keep it. The header does this one itself too.
    std::function<void(const ControlPlaces &places)> placeControls{};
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

std::vector<MenuSection>
batteryMenu(const BatteryState &state, const StatusActions &actions, const std::function<void()> &openHealth);

// What the battery is like, or nothing when it does not say.
std::vector<MenuSection> batteryPage(const BatteryState &state, std::function<void()> back);

// A network calls `open`, for its page.
std::vector<MenuSection> networkMenu(
    const NetworkState &state,
    const StatusActions &actions,
    const std::function<void(const std::string &network)> &open
);

// What can be done with a network.
std::vector<MenuSection> networkPage(
    const WiFiNetwork &network,
    const StatusActions &actions,
    std::function<void()> back,
    std::function<void()> forget
);

// Asks before the network is forgotten.
std::vector<MenuSection>
forgettingPage(const WiFiNetwork &network, const StatusActions &actions, std::function<void()> back);

std::vector<MenuSection> bluetoothMenu(
    const BluetoothState &state,
    const StatusActions &actions,
    const std::function<void(const std::string &device)> &open
);

std::vector<MenuSection>
devicePage(const BluetoothDevice &device, const StatusActions &actions, std::function<void()> back);

// `volume` is the slider of the sound.
std::vector<MenuSection> soundMenu(
    const std::vector<AudioOutput> &outputs,
    const StatusActions &actions,
    std::shared_ptr<morphglass::View> volume
);

// "Discord is using the microphone".
std::string captureText(const Capture &capture);

// "Until 19:00", or "On" when it has no end.
std::string quietText(std::chrono::local_seconds until, std::chrono::local_seconds now);

// Turns Do Not Disturb on and off, or on for a while.
std::vector<MenuSection>
focusMenu(const Quiet &quiet, std::chrono::local_seconds now, const StatusActions &actions);

// What a program put in the menu of its icon. A row with others in it calls `open`, for its page.
std::vector<MenuSection>
trayMenu(const TrayItem &item, const TrayActions &actions, const std::function<void(int row)> &open);

// The ones that are in a row, or nothing once it is gone.
std::vector<MenuSection> trayPage(
    const TrayItem &item,
    int row,
    const TrayActions &actions,
    std::function<void()> back,
    const std::function<void(int row)> &open
);

} // namespace dewmorph
