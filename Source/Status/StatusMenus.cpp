//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/StatusMenus.h"
#include <algorithm>
#include <cmath>
#include <ranges>

namespace dewmorph {
namespace {

using Kind = MenuItem::Kind;
using Mark = MenuItem::Mark;

MenuItem line(const char *id) {
    return {.kind = Kind::Line, .id = id};
}

MenuItem header(const char *id, std::string title) {
    return {.kind = Kind::Header, .id = id, .title = std::move(title)};
}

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

} // namespace

std::vector<MenuItem> batteryMenu(const BatteryState &state, const StatusActions &actions) {
    std::vector<MenuItem> items{
        {.kind = Kind::Title,
         .id = "title",
         .title = "Battery",
         .detail = std::to_string(std::lround(state.level * 100)) + "%"},
        header("source", state.isPluggedIn ? "Power Source: Power Adapter" : "Power Source: Battery")
    };
    if (state.isFull) {
        items.push_back(header("state", "Fully Charged"));
    } else if (state.isCharging) {
        items.push_back(
            header("state", state.minutesLeft ? timeText(state.minutesLeft) + " until full" : "Charging")
        );
    } else if (state.isPluggedIn) {
        items.push_back(header("state", "Not Charging"));
    } else if (state.minutesLeft) {
        items.push_back(header("state", timeText(state.minutesLeft) + " remaining"));
    }
    if (!state.modes.empty()) {
        items.push_back(line("modes line"));
        items.push_back(header("modes", "Energy Mode"));
    }
    for (const std::string &mode : state.modes) {
        items.push_back(
            {.id = "mode " + mode,
             .title = modeName(mode),
             .mark = mode == state.mode ? Mark::Check : Mark::None,
             .action = [set = actions.setPowerMode, mode] { set(mode); }}
        );
    }
    return items;
}

std::vector<MenuItem> networkMenu(
    const NetworkState &state,
    const StatusActions &actions,
    const std::string &asking,
    const std::function<void(const std::string &network)> &ask
) {
    std::vector<MenuItem> items{
        {.kind = Kind::Title,
         .id = "title",
         .title = "Wi-Fi",
         .isOn = state.isOn,
         .action = [set = actions.setWiFi, on = !state.isOn] { set(on); }}
    };
    if (!state.isOn) {
        return items;
    }
    const auto add = [&](const WiFiNetwork &network) {
        const bool needsPassword = network.isSecured && (!network.isKnown || network.hasFailed);
        MenuItem item{
            .id = "network " + network.name,
            .title = shown(network.name),
            .detail = network.isJoining   ? "Connecting…"
                      : network.hasFailed ? "Could not connect"
                      : network.isJoined  ? "Connected"
                                          : "",
            .strength = network.strength,
            .mark = network.isJoining   ? Mark::Progress
                    : network.isSecured ? Mark::Lock
                                        : Mark::None,
            .isOn = network.isJoined,
            .isEnabled = network.canJoin
        };
        if (network.isJoined) {
            item.action = actions.leave;
        } else if (needsPassword) {
            item.action = [ask, name = network.name == asking ? "" : network.name] { ask(name); };
        } else if (!network.isJoining) {
            item.action = [join = actions.join, name = network.name] { join(name, ""); };
        }
        items.push_back(std::move(item));
        if (needsPassword && network.name == asking) {
            items.push_back(
                {.kind = Kind::Password,
                 .id = "password " + network.name,
                 .title = "Password",
                 .enter = [join = actions.join, ask, name = network.name](const std::string &password) {
                     ask("");
                     join(name, password);
                 }}
            );
        }
    };
    for (const bool known : {true, false}) {
        const auto isShown = [&](const WiFiNetwork &network) { return network.isKnown == known; };
        if (std::ranges::any_of(state.networks, isShown)) {
            items.push_back(line(known ? "known line" : "others line"));
            items.push_back(known ? header("known", "Known Networks") : header("others", "Other Networks"));
            std::ranges::for_each(state.networks | std::views::filter(isShown), add);
        }
    }
    return items;
}

std::vector<MenuItem> bluetoothMenu(const BluetoothState &state, const StatusActions &actions) {
    std::vector<MenuItem> items{
        {.kind = Kind::Title,
         .id = "title",
         .title = "Bluetooth",
         .isOn = state.isOn,
         .action = [set = actions.setBluetooth, on = !state.isOn] { set(on); }}
    };
    if (!state.isOn) {
        return items;
    }
    items.push_back(line("devices line"));
    items.push_back(header("devices", state.devices.empty() ? "No Paired Devices" : "Devices"));
    for (const BluetoothDevice &device : state.devices) {
        items.push_back(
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
    return items;
}

} // namespace dewmorph
