//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/EnergyWatch.h"
#include "Island/ShelfItem.h"
#include "Windows/KeyBindings.h"
#include "Authorization/AuthorizationService.h"
#include "Audio/AudioService.h"
#include "Battery/BatteryService.h"
#include "Audio/ReceiverService.h"
#include "Bluetooth/BluetoothService.h"
#include "Calls/Calls.h"
#include "Clipboard/ClipboardService.h"
#include "ControlCenter/ControlLayout.h"
#include "Media/ItemPlayer.h"
#include "Menus/MenuController.h"
#include "Network/NetworkService.h"
#include "Notifications/CenterWidgets.h"
#include "Notifications/NotificationService.h"
#include "Plugins/PluginTypes.h"
#include "Screenshots/CaptureOptions.h"
#include "Session/SessionService.h"
#include "Tray/TrayService.h"
#include "Wallpaper/Wallpaper.h"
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
    std::function<void(bool isLimited)> setChargeLimited;
    std::function<void(bool on)> setWiFi;
    std::function<void()> scan;
    std::function<void(const std::string &network, const std::string &password)> join;
    std::function<void()> leave;
    std::function<void(const std::string &network)> forget;
    std::function<void(const IPSettings &wanted)> setAddresses{};
    std::function<void(bool on)> setBluetooth;
    std::function<void(const std::string &device, bool connected)> setConnected;
    // It is no longer paired.
    std::function<void(const std::string &device)> forgetDevice{};
    // Looks for the applications that take much of the battery, or no longer.
    std::function<void(bool on)> watchEnergy{};
    // Looks for the devices that are near, or no longer.
    std::function<void(bool on)> search;
    std::function<void(SessionAction action)> session;
    // Of what closes the applications: it asks first, in the middle of the screen. The header does this one
    // itself.
    std::function<void(SessionAction action)> askToLeave{};
    std::function<void(WindowAction action)> window;
    std::function<void(const std::string &id)> goToWorkspace{};
    std::function<void(double level)> setBrightness;
    std::function<void(const std::vector<uint32_t> &nodes, double volume)> setVolume;
    std::function<void(uint32_t node)> setOutput;
    std::function<void(const std::vector<uint32_t> &nodes, bool isMuted)> setMuted{};
    std::function<void(const std::string &node)> setInput{};
    MediaActions media;
    NotificationActions notifications;
    TrayActions tray;
    PluginActions plugins{};
    std::function<void(bool isDark)> setDark;
    std::function<void(bool on)> setNightShift;
    // The header does this one itself. What is here is told of it, to keep it.
    std::function<void(Quiet until)> setDoNotDisturb{};
    // Opens what chooses it, once the menus are gone. The header does this one too, with what follows.
    std::function<void()> takeScreenshot{};
    CaptureActions capture{};
    // Where the user has put the controls and the icons, to keep it. The header does this one itself too.
    std::function<void(const ControlLayout &layout)> placeControls{};
    // The same with what the notification center has.
    std::function<void(const CenterLayout &layout)> arrangeCenter{};
    // Opens the panel with the applications. The header does this one too.
    std::function<void()> showApplications{};
    std::function<void(const std::string &id)> openApplication{};
    // The last ones that were opened, to keep them.
    std::function<void(const std::vector<std::string> &ids)> keepRecent{};
    // The Dock has behind it what the applications have over the whole screen.
    std::function<void(bool isThere)> veilDock{};
    std::function<void(bool isList)> keepApplicationList{};
    // Of the administrator, for the one that is asked for.
    std::function<void(uint32_t request, const std::string &password)> authorize{};
    std::function<void(uint32_t request)> refuseToAuthorize{};
    // For another program to paste it.
    std::function<void(const Clipping &clipping)> copy{};
    // Those of the user's, read when they are asked for.
    std::function<std::vector<KeyBinding>()> keys{};
    // At one of its parts, or at all of them.
    std::function<void(const std::string &part)> openSettings{};
    std::function<void()> openActivity{};
    // Opens what chooses the wallpaper. The header does this one too.
    std::function<void()> showWallpapers{};
    WallpaperActions wallpapers{};
    // Does what the header does at one of the words that it is told. The header does this one too.
    std::function<void(const std::string &word)> hear{};
    // The bell of the timer, once each time, or no longer.
    std::function<void(bool isOn)> ring{};
    // The files of a disk, and to be able to unplug it.
    std::function<void(const std::string &drive)> openDrive{};
    std::function<void(const std::string &drive)> ejectDrive{};
    // To another program, with the press that goes on. False when there is none, and `ended` is not called;
    // otherwise it tells whether someone took it.
    std::function<bool(const ShelfItem &item, std::function<void(bool isTaken)> ended)> drag{};
    // With its picture, if it is one.
    std::function<void(ShelfItem item, std::function<void(ShelfItem item)> loaded)> load{};
    std::function<void(const std::string &uri)> openUri{};
    std::function<void(const Call &call)> showCall{};
};

// Of the names that BlueZ gives to the kinds of devices.
const char *deviceSymbol(const std::string &icon);

// Whether it is something to hear with.
bool isHeard(const BluetoothDevice &device);

// What the menu of a Mac's apple has, with how many updates there are.
std::vector<MenuSection>
systemMenu(const StatusActions &actions, size_t updates, const std::function<void()> &openComputer);

// The question before what closes the applications.
AuthorizationRequest leaveRequest(SessionAction action);

std::vector<MenuSection> computerPage(const Computer &computer, std::function<void()> back);

// What cannot be undone is asked for twice.
std::vector<MenuSection> confirmationPage(
    std::string title,
    std::string warning,
    std::string button,
    std::function<void()> action,
    std::function<void()> back
);

std::vector<MenuSection> applicationMenu(const ApplicationState &state, const StatusActions &actions);

// The month of today, and the others.
std::vector<MenuSection>
batteryMenu(const BatteryState &state, const StatusActions &actions, const std::function<void()> &openHealth);

// That of the header, as on a Mac. Nothing is known yet of what takes much of it without `hungry`.
std::vector<MenuSection> batteryPanel(
    const BatteryState &state,
    const std::optional<std::vector<HungryApplication>> &hungry,
    const StatusActions &actions
);

// What the battery is like, or nothing when it does not say.
std::vector<MenuSection> batteryPage(const BatteryState &state, std::function<void()> back);

// A network calls `open`, for its page.
std::vector<MenuSection> networkMenu(
    const NetworkState &state,
    const StatusActions &actions,
    const std::function<void(const std::string &network)> &open
);

// That of the header, as on a Mac: a press joins a network or leaves it. `open`, for its page, is for those
// that want a password, or at a press of the other button. The ones that are not known are seen with
// `showsOthers`, which `toggle` changes.
std::vector<MenuSection> networkPanel(
    const NetworkState &state,
    const StatusActions &actions,
    bool showsOthers,
    std::function<void()> toggle,
    const std::function<void(const std::string &network)> &open
);

// What can be done with a network.
std::vector<MenuSection> networkPage(
    const WiFiNetwork &network,
    const StatusActions &actions,
    std::function<void()> back,
    std::function<void()> forget,
    const std::function<void(const std::string &settings)> &openAddresses
);

// How it gets its address, which opens where it is changed.
MenuRow addressesRow(
    const IPSettings &settings, const std::function<void(const std::string &settings)> &openAddresses
);

// What is being written, until it is saved.
using WantedAddresses = std::shared_ptr<std::optional<IPSettings>>;

// Where they are changed. `refresh` makes the page again, with what is written now.
std::vector<MenuSection> addressesPage(
    const IPSettings &settings,
    const WantedAddresses &wanted,
    const StatusActions &actions,
    std::function<void()> refresh,
    std::function<void()> back
);

// Asks before the network is forgotten.
std::vector<MenuSection>
forgettingPage(const WiFiNetwork &network, const StatusActions &actions, std::function<void()> back);

std::vector<MenuSection> bluetoothMenu(
    const BluetoothState &state,
    const StatusActions &actions,
    const std::function<void(const std::string &device)> &open
);

// That of the header, as on a Mac: the ones that are paired. The other button calls `open`.
std::vector<MenuSection> bluetoothPanel(
    const BluetoothState &state,
    const StatusActions &actions,
    const std::function<void(const std::string &device)> &open
);

std::vector<MenuSection>
devicePage(
    const BluetoothDevice &device,
    const StatusActions &actions,
    std::function<void()> forget,
    std::function<void()> back
);

// Asks before the device is forgotten.
std::vector<MenuSection>
forgettingPage(const BluetoothDevice &device, const StatusActions &actions, std::function<void()> back);

// Whether it is something to hear with.
bool isHeard(const BluetoothDevice &device);

// Where the sound goes, and where it could go: the Bluetooth devices, which call `connect`, and those of the
// network. `volume` is the slider of the sound.
std::vector<MenuSection> soundMenu(
    const std::vector<AudioOutput> &outputs,
    const BluetoothState &bluetooth,
    const std::vector<Receiver> &receivers,
    const std::function<void(uint32_t node)> &choose,
    const std::function<void(const BluetoothDevice &device)> &connect,
    std::shared_ptr<morphglass::View> volume
);

// "Discord is using the microphone".
std::string captureText(const Capture &capture);

// "Until 19:00", or "On" when it has no end.
std::string quietText(std::chrono::local_seconds until, std::chrono::local_seconds now);

// Turns Do Not Disturb on and off, or on for a while.
std::vector<MenuSection>
focusMenu(const Quiet &quiet, std::chrono::local_seconds now, const StatusActions &actions);

// That of the header, as on a Mac. For how long is there while it is on, or with `showsTimes`, which the
// other button changes with `toggle`.
std::vector<MenuSection> focusPanel(
    const Quiet &quiet,
    std::chrono::local_seconds now,
    const StatusActions &actions,
    bool showsTimes,
    std::function<void()> toggle
);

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
