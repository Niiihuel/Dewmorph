//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/StatusMenus.h"
#include "Morphglass/Views/CalendarView/CalendarView.h"
#include "Status/Clock.h"
#include <algorithm>
#include <cmath>
#include <ranges>

namespace dewmorph {
namespace {

using Kind = MenuRow::Kind;
using Mark = MenuRow::Mark;

std::string timeText(int minutes) {
    const std::string rest = std::to_string(minutes % 60);
    return std::to_string(minutes / 60) + (rest.size() < 2 ? ":0" : ":") + rest;
}

// As a Mac calls them.
std::string modeName(const std::string &mode) {
    return mode == "power-saver"   ? "Low Power"
           : mode == "balanced"    ? "Automatic"
           : mode == "performance" ? "High Power"
                                   : mode;
}

// Of the names that BlueZ gives to the kinds of devices.
const char *deviceSymbol(const std::string &icon) {
    const auto starts = [&](const char *prefix) { return icon.starts_with(prefix); };
    return starts("audio-head")       ? "headphones"
           : starts("audio-input")    ? "mic.fill"
           : starts("audio")          ? "speaker.wave.3.fill"
           : starts("input-mouse")    ? "computermouse.fill"
           : starts("input-keyboard") ? "keyboard.fill"
           : starts("input-gaming")   ? "gamecontroller.fill"
           : starts("phone")          ? "iphone"
           : starts("computer")       ? "laptopcomputer"
                                      : "bluetooth";
}

// Networks may have names that are not text.
std::string shown(const std::string &name) {
    g_autofree char *valid = g_utf8_make_valid(name.data(), static_cast<gssize>(name.size()));
    return valid;
}

std::string stateOf(const WiFiNetwork &network) {
    return network.isJoining   ? "Connecting…"
           : network.hasFailed ? "Could not connect"
           : network.isJoined  ? "Connected"
                               : "";
}

const char *sessionName(SessionAction action) {
    switch (action) {
        case SessionAction::Sleep:
            return "Sleep";
        case SessionAction::Restart:
            return "Restart";
        case SessionAction::ShutDown:
            return "Shut Down";
        case SessionAction::Lock:
            return "Lock Screen";
        case SessionAction::LogOut:
            return "Log Out";
    }
    return "";
}

MenuRow windowRow(const char *title, const char *icon, WindowAction action, const StatusActions &actions) {
    return {.id = title, .title = title, .icon = icon, .action = [ask = actions.window, action] {
                ask(action);
            }};
}

} // namespace

std::vector<MenuSection> systemMenu(
    const StatusActions &actions,
    const std::function<void()> &openComputer,
    const std::function<void(SessionAction action)> &confirm
) {
    const auto row = [&](SessionAction action, const char *icon, bool isPage) {
        const auto &does = isPage ? confirm : actions.session;
        // As a Mac tells that it asks first.
        const std::string title = std::string(sessionName(action)) + (isPage ? "…" : "");
        return MenuRow{.id = title, .title = title, .icon = icon, .action = [does, action] { does(action); }};
    };
    return {
        {.title = "",
         .rows =
             {{.id = "computer",
               .title = "About This Computer",
               .icon = "info.circle",
               .action = openComputer}}},
        {.title = "",
         .rows =
             {row(SessionAction::Sleep, "moon.fill", false),
              row(SessionAction::Restart, "arrow.clockwise", true),
              row(SessionAction::ShutDown, "power", true)}},
        {.title = "",
         .rows = {
             row(SessionAction::Lock, "lock.fill", false),
             row(SessionAction::LogOut, "rectangle.portrait.and.arrow.right", true)
         }}
    };
}

std::vector<MenuSection> computerPage(const Computer &computer, std::function<void()> back) {
    std::vector<MenuSection> sections{
        {.title = "",
         .rows = {{.kind = Kind::Back, .id = "back", .title = computer.name, .action = std::move(back)}}}
    };
    for (const auto &[title, detail] :
         {std::pair("Processor", computer.processor),
          std::pair("Memory", computer.memory),
          std::pair("System", computer.system),
          std::pair("Kernel", computer.kernel)}) {
        // Not every processor tells its name.
        if (!detail.empty()) {
            sections.back().rows.push_back({.id = title, .title = title, .detail = detail});
        }
    }
    return sections;
}

std::vector<MenuSection>
confirmationPage(SessionAction action, const StatusActions &actions, std::function<void()> back) {
    const std::string name = sessionName(action);
    return {
        {.title = "",
         .rows = {
             {.kind = Kind::Back,
              .id = "back",
              .title = name,
              .detail = "The applications will close, and what is not saved will be lost.",
              .action = std::move(back)},
             {.kind = Kind::Button,
              .id = "confirm",
              .title = name + " Now",
              .action = [ask = actions.session, action] { ask(action); }}
         }}
    };
}

std::vector<MenuSection> applicationMenu(const ApplicationState &state, const StatusActions &actions) {
    MenuRow quit = windowRow("Quit", "xmark", WindowAction::Quit, actions);
    quit.title += " " + shown(state.name);
    return {{.title = "", .rows = {std::move(quit)}}};
}

std::vector<MenuSection> windowMenu(const ApplicationState &state, const StatusActions &actions) {
    MenuRow zoom = windowRow("Zoom", "plus", WindowAction::Zoom, actions);
    zoom.mark = state.isZoomed ? Mark::Check : Mark::None;
    MenuRow full =
        windowRow("Full Screen", "arrow.up.left.and.arrow.down.right", WindowAction::FullScreen, actions);
    full.title = state.isFullScreen ? "Exit Full Screen" : "Enter Full Screen";
    std::vector<MenuRow> rows;
    if (state.canMinimize) {
        rows.push_back(windowRow("Minimize", "minus", WindowAction::Minimize, actions));
    }
    rows.push_back(std::move(zoom));
    rows.push_back(std::move(full));
    return {
        {.title = "", .rows = std::move(rows)},
        {.title = "", .rows = {windowRow("Close Window", "xmark", WindowAction::Close, actions)}}
    };
}

std::vector<MenuSection> clockMenu() {
    const auto calendar = std::make_shared<morphglass::CalendarView>();
    calendar->setLocale(regionalDates());
    calendar->setWantsDecorations(false);
    return {{.title = "", .rows = {{.kind = Kind::View, .id = "calendar", .view = calendar}}}};
}

std::vector<MenuSection> batteryMenu(const BatteryState &state, const StatusActions &actions) {
    MenuRow title{
        .kind = Kind::Title,
        .id = "title",
        .title = "Battery",
        .detail = state.isPluggedIn ? "Power Source: Power Adapter" : "Power Source: Battery",
        .value = std::to_string(std::lround(state.level * 100)) + "%"
    };
    if (state.isFull) {
        title.detail += "\nFully Charged";
    } else if (state.isCharging) {
        title.detail += "\n" + (state.minutesLeft ? timeText(state.minutesLeft) + " until full" : "Charging");
    } else if (state.isPluggedIn) {
        title.detail += "\nNot Charging";
    } else if (state.minutesLeft) {
        title.detail += "\n" + timeText(state.minutesLeft) + " remaining";
    }
    std::vector<MenuSection> sections{{.title = "", .rows = {std::move(title)}}};
    if (!state.modes.empty()) {
        sections.push_back({.title = "Energy Mode"});
    }
    for (const std::string &mode : state.modes) {
        sections.back().rows.push_back(
            {.id = "mode " + mode,
             .title = modeName(mode),
             .mark = mode == state.mode ? Mark::Check : Mark::None,
             .action = [set = actions.setPowerMode, mode] { set(mode); }}
        );
    }
    return sections;
}

std::vector<MenuSection> networkMenu(
    const NetworkState &state,
    const StatusActions &actions,
    const std::function<void(const std::string &network)> &open
) {
    std::vector<MenuSection> sections{
        {.title = "",
         .rows = {
             {.kind = Kind::Title,
              .id = "title",
              .title = "Wi-Fi",
              .isOn = state.isOn,
              .action = [set = actions.setWiFi, on = !state.isOn] { set(on); }}
         }}
    };
    if (!state.isOn) {
        return sections;
    }
    const auto add = [&](const WiFiNetwork &network) {
        sections.back().rows.push_back(
            {.id = "network " + network.name,
             .title = shown(network.name),
             .detail = stateOf(network),
             .strength = network.strength,
             .mark = network.isJoining   ? Mark::Progress
                     : network.isSecured ? Mark::Lock
                                         : Mark::None,
             .isPage = network.canJoin,
             .isOn = network.isJoined,
             .isEnabled = network.canJoin,
             .action = [open, name = network.name] { open(name); }}
        );
    };
    for (const bool known : {true, false}) {
        const auto isShown = [&](const WiFiNetwork &network) { return network.isKnown == known; };
        if (std::ranges::any_of(state.networks, isShown)) {
            sections.push_back({.title = known ? "Known Networks" : "Other Networks"});
            std::ranges::for_each(state.networks | std::views::filter(isShown), add);
        }
    }
    return sections;
}

std::vector<MenuSection>
networkPage(const WiFiNetwork &network, const StatusActions &actions, std::function<void()> back) {
    std::vector<MenuSection> sections{
        {.title = "",
         .rows = {
             {.kind = Kind::Back, .id = "back", .title = shown(network.name), .action = std::move(back)}
         }}
    };
    // What it says over them, if anything, is how it is.
    if (const std::string state = stateOf(network); !state.empty() && !network.isJoining) {
        sections.push_back({.title = state});
    }
    auto &rows = sections.back().rows;
    if (network.isJoining) {
        rows.push_back(
            {.kind = Kind::Button,
             .id = "join",
             .title = stateOf(network),
             .mark = Mark::Progress,
             .isEnabled = false}
        );
    } else if (network.isJoined) {
        rows.push_back({.kind = Kind::Button, .id = "leave", .title = "Disconnect", .action = actions.leave});
    } else if (network.isSecured && (!network.isKnown || network.hasFailed)) {
        const auto enter = [join = actions.join, name = network.name](const std::string &password) {
            join(name, password);
        };
        rows.push_back({.kind = Kind::Password, .id = "password", .title = "Password", .enter = enter});
        rows.push_back({.kind = Kind::Button, .id = "join", .title = "Connect", .enter = enter});
    } else {
        rows.push_back(
            {.kind = Kind::Button,
             .id = "join",
             .title = "Connect",
             .action = [join = actions.join, name = network.name] { join(name, ""); }}
        );
    }
    return sections;
}

std::vector<MenuSection> bluetoothMenu(const BluetoothState &state, const StatusActions &actions) {
    std::vector<MenuSection> sections{
        {.title = "",
         .rows = {
             {.kind = Kind::Title,
              .id = "title",
              .title = "Bluetooth",
              .isOn = state.isOn,
              .action = [set = actions.setBluetooth, on = !state.isOn] { set(on); }}
         }}
    };
    if (!state.isOn) {
        return sections;
    }
    sections.push_back({.title = state.devices.empty() ? "No Paired Devices" : "Devices"});
    for (const BluetoothDevice &device : state.devices) {
        sections.back().rows.push_back(
            {.id = "device " + device.path,
             .title = device.name,
             .detail = device.isConnecting  ? "Connecting…"
                       : device.battery     ? "Battery " + std::to_string(*device.battery) + "%"
                       : device.isConnected ? "Connected"
                                            : "",
             .symbol = deviceSymbol(device.iconName),
             .mark = device.isConnecting ? Mark::Progress : Mark::None,
             .isOn = device.isConnected,
             .action = [set = actions.setConnected, path = device.path, on = !device.isConnected] {
                 set(path, on);
             }}
        );
    }
    return sections;
}

} // namespace dewmorph
