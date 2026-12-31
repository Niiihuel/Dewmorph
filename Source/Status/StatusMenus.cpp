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

const char *sessionSymbol(SessionAction action) {
    switch (action) {
        case SessionAction::Sleep:
            return "moon.fill";
        case SessionAction::Restart:
            return "arrow.clockwise";
        case SessionAction::ShutDown:
            return "power";
        case SessionAction::Lock:
            return "lock.fill";
        case SessionAction::LogOut:
            return "rectangle.portrait.and.arrow.right";
    }
    return "";
}

MenuRow backRow(std::string title, std::function<void()> back) {
    return {.kind = Kind::Back, .id = "back", .title = std::move(title), .action = std::move(back)};
}

void addProperty(std::vector<MenuRow> &rows, const char *name, std::string value) {
    if (!value.empty()) {
        rows.push_back({.kind = Kind::Property, .id = name, .title = name, .value = std::move(value)});
    }
}

} // namespace

std::vector<MenuSection> confirmationPage(
    std::string title,
    std::string warning,
    std::string button,
    std::function<void()> action,
    std::function<void()> back
) {
    return {
        {.title = "",
         .rows =
             {
                 backRow(std::move(title), std::move(back)),
                 {.id = "warning", .detail = std::move(warning)},
             }},
        {.title = "",
         .rows = {
             {.kind = Kind::Button, .id = "confirm", .title = std::move(button), .action = std::move(action)}
         }}
    };
}

namespace {

std::string stateOf(const BluetoothDevice &device) {
    return device.isConnecting  ? "Connecting…"
           : device.hasFailed   ? "Could not connect"
           : device.isConnected ? "Connected"
                                : "";
}

MenuRow deviceRow(const BluetoothDevice &device, std::function<void()> action) {
    return {
        .id = "device " + device.path,
        .title = device.name,
        .detail = device.battery ? "Battery " + std::to_string(*device.battery) + "%" : stateOf(device),
        .symbol = deviceSymbol(device.iconName),
        .mark = device.isConnecting ? Mark::Progress : Mark::None,
        .isOn = device.isConnected,
        .action = std::move(action)
    };
}

std::string percent(double part) {
    return std::to_string(std::lround(part * 100)) + "%";
}

std::string measure(double value, const char *unit) {
    g_autofree char *text = value > 0 ? g_strdup_printf("%.1f %s", value, unit) : nullptr;
    return text ? text : "";
}

MenuRow windowRow(const char *title, const char *icon, WindowAction action, const StatusActions &actions) {
    return {.id = title, .title = title, .icon = icon, .action = [ask = actions.window, action] {
                ask(action);
            }};
}

} // namespace

AuthorizationRequest leaveRequest(SessionAction action) {
    const std::string name = sessionName(action);
    return {
        .message = "The applications will close, and what is not saved will be lost.",
        .title = action == SessionAction::LogOut     ? "Are you sure you want to log out?"
                 : action == SessionAction::ShutDown ? "Are you sure you want to shut down the computer?"
                                                     : "Are you sure you want to restart the computer?",
        .prompt = "",
        .accept = name,
        .symbol = sessionSymbol(action)
    };
}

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

std::vector<MenuSection>
systemMenu(const StatusActions &actions, size_t updates, const std::function<void()> &openComputer) {
    const auto row = [&](SessionAction action, bool asks) {
        const auto &does = asks ? actions.askToLeave : actions.session;
        const char *title = sessionName(action);
        return MenuRow{.id = title, .title = title, .icon = sessionSymbol(action), .action = [does, action] {
                           does(action);
                       }};
    };
    return {
        {.title = "",
         .rows =
             {{.id = "computer",
               .title = "About This Computer",
               .icon = "info.circle",
               .action = openComputer},
              {.id = "settings",
               .title = "System Settings",
               .value = updates == 0   ? ""
                        : updates == 1 ? "1 update"
                                       : std::to_string(updates) + " updates",
               .icon = "gearshape.fill",
               .action = [open = actions.openSettings, part = updates > 0 ? "updates" : ""] { open(part); }},
              {.id = "activity", .title = "Activity", .icon = "waveform", .action = actions.openActivity},
              {.id = "applications",
               .title = "Applications",
               .icon = "square.grid.2x2.fill",
               .action = actions.showApplications},
              {.id = "wallpapers",
               .title = "Wallpapers",
               .icon = "photo.fill",
               .action = actions.showWallpapers}}},
        {.title = "",
         .rows =
             {row(SessionAction::Sleep, false),
              row(SessionAction::Restart, true),
              row(SessionAction::ShutDown, true)}},
        {.title = "", .rows = {row(SessionAction::Lock, false), row(SessionAction::LogOut, true)}}
    };
}

std::vector<MenuSection> computerPage(const Computer &computer, std::function<void()> back) {
    std::vector<MenuSection> sections{
        {.title = "", .rows = {backRow(computer.name, std::move(back))}}, {.title = ""}
    };
    for (const auto &[title, detail] :
         {std::pair("Processor", computer.processor),
          std::pair("Memory", computer.memory),
          std::pair("System", computer.system),
          std::pair("Kernel", computer.kernel)}) {
        // Not every processor tells its name.
        addProperty(sections.back().rows, title, detail);
    }
    return sections;
}

std::vector<MenuSection> applicationMenu(const ApplicationState &state, const StatusActions &actions) {
    MenuRow quit = windowRow("Quit", "power", WindowAction::Quit, actions);
    quit.title += " " + shown(state.name);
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
        {.title = "",
         .rows = {windowRow("Close Window", "xmark", WindowAction::Close, actions), std::move(quit)}}
    };
}

std::vector<MenuSection> clockMenu() {
    const auto calendar = std::make_shared<morphglass::CalendarView>();
    calendar->setLocale(regionalDates());
    calendar->setWantsDecorations(false);
    return {{.title = "", .rows = {{.kind = Kind::View, .id = "calendar", .view = calendar}}}};
}

std::vector<MenuSection> batteryMenu(
    const BatteryState &state, const StatusActions &actions, const std::function<void()> &openHealth
) {
    MenuRow title{
        .kind = Kind::Title,
        .id = "title",
        .title = "Battery",
        .detail = state.isPluggedIn ? "Power Source: Power Adapter" : "Power Source: Battery",
        .value = percent(state.level)
    };
    if (state.isFull) {
        title.detail += "\nFully Charged";
    } else if (state.isCharging) {
        // UPower counts until it is full, and it does not get there.
        const bool stops = state.isChargeLimited && state.level < state.chargeLimit;
        const int left =
            stops ? static_cast<int>(
                        std::lround(state.minutesLeft * (state.chargeLimit - state.level) / (1 - state.level))
                    )
                  : state.minutesLeft;
        title.detail +=
            "\n" +
            (left ? timeText(left) + " until " + (stops ? percent(state.chargeLimit) : "full") : "Charging");
    } else if (state.isPluggedIn) {
        title.detail += state.isChargeLimited ? "\nCharging on Hold" : "\nNot Charging";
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
    std::vector<MenuRow> care;
    if (state.canLimitCharge) {
        care.push_back(
            {.kind = Kind::Switch,
             .id = "limit",
             .title =
                 state.chargeLimit > 0 ? "Limit Charge to " + percent(state.chargeLimit) : "Limit Charge",
             .isOn = state.isChargeLimited,
             .action = [set = actions.setChargeLimited, on = !state.isChargeLimited] { set(on); }}
        );
    }
    if (state.health > 0) {
        care.push_back({.id = "health", .title = "Battery Health", .isPage = true, .action = openHealth});
    }
    if (!care.empty()) {
        sections.push_back({.title = "", .rows = std::move(care)});
    }
    return sections;
}

std::vector<MenuSection> batteryPage(const BatteryState &state, std::function<void()> back) {
    if (state.health <= 0) {
        return {};
    }
    std::vector<MenuRow> rows;
    addProperty(rows, "Maximum Capacity", percent(state.health));
    addProperty(rows, "Full Charge", measure(state.fullCharge, "Wh"));
    addProperty(rows, "When New", measure(state.designCharge, "Wh"));
    addProperty(rows, "Cycle Count", state.cycles ? std::to_string(state.cycles) : "");
    addProperty(rows, state.isPluggedIn ? "Charging With" : "Power in Use", measure(state.power, "W"));
    return {
        {.title = "", .rows = {backRow("Battery Health", std::move(back))}},
        {.title = "", .rows = std::move(rows)}
    };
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

std::vector<MenuSection> networkPage(
    const WiFiNetwork &network,
    const StatusActions &actions,
    std::function<void()> back,
    std::function<void()> forget
) {
    std::vector<MenuSection> sections{{.title = "", .rows = {backRow(shown(network.name), std::move(back))}}};
    // What it says over them, if anything, is how it is.
    sections.push_back({.title = network.isJoining ? "" : stateOf(network)});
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
    // Nothing comes between somebody and the password.
    if (!rows.back().enter) {
        MenuSection properties{.title = ""};
        addProperty(properties.rows, "Security", network.security);
        addProperty(
            properties.rows,
            "Signal",
            network.strength == 3   ? "Strong"
            : network.strength == 2 ? "Fair"
                                    : "Weak"
        );
        addProperty(properties.rows, "Band", network.band);
        addProperty(properties.rows, "IP Address", network.address);
        addProperty(properties.rows, "Router", network.router);
        sections.push_back(std::move(properties));
    }
    if (network.isKnown && !network.isJoining) {
        sections.push_back(
            {.title = "",
             .rows = {
                 {.kind = Kind::Button,
                  .id = "forget",
                  .title = "Forget This Network",
                  .action = std::move(forget)}
             }}
        );
    }
    return sections;
}

std::vector<MenuSection>
forgettingPage(const WiFiNetwork &network, const StatusActions &actions, std::function<void()> back) {
    if (!network.isKnown) {
        return {};
    }
    return confirmationPage(
        "Forget “" + shown(network.name) + "”?",
        "This computer will no longer join it, and will ask for its password again.",
        "Forget",
        [forget = actions.forget, name = network.name] { forget(name); },
        std::move(back)
    );
}

std::vector<MenuSection> bluetoothMenu(
    const BluetoothState &state,
    const StatusActions &actions,
    const std::function<void(const std::string &device)> &open
) {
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
    MenuSection paired{.title = "Devices"};
    MenuSection near{.title = "Nearby Devices"};
    for (const BluetoothDevice &device : state.devices) {
        auto row =
            deviceRow(device, [set = actions.setConnected, path = device.path, on = !device.isConnected] {
                set(path, on);
            });
        if (device.isPaired) {
            row.details = [open, path = device.path] { open(path); };
        }
        (device.isPaired ? paired : near).rows.push_back(std::move(row));
    }
    if (paired.rows.empty()) {
        paired.title = "No Paired Devices";
    }
    if (near.rows.empty() && state.isSearching) {
        near.rows.push_back(
            {.id = "searching", .title = "Searching…", .mark = Mark::Progress, .isEnabled = false}
        );
    }
    sections.push_back(std::move(paired));
    if (!near.rows.empty()) {
        sections.push_back(std::move(near));
    }
    return sections;
}

std::vector<MenuSection>
devicePage(const BluetoothDevice &device, const StatusActions &actions, std::function<void()> back) {
    std::vector<MenuSection> sections{{.title = "", .rows = {backRow(device.name, std::move(back))}}};
    sections.push_back({.title = device.isConnecting ? "" : stateOf(device)});
    sections.back().rows.push_back(
        {.kind = Kind::Button,
         .id = "connect",
         .title = device.isConnecting  ? stateOf(device)
                  : device.isConnected ? "Disconnect"
                                       : "Connect",
         .mark = device.isConnecting ? Mark::Progress : Mark::None,
         .isEnabled = !device.isConnecting,
         .action = [set = actions.setConnected, path = device.path, on = !device.isConnected] {
             set(path, on);
         }}
    );
    MenuSection properties{.title = ""};
    addProperty(properties.rows, "Battery", device.battery ? std::to_string(*device.battery) + "%" : "");
    addProperty(properties.rows, "Address", device.address);
    if (!properties.rows.empty()) {
        sections.push_back(std::move(properties));
    }
    return sections;
}

bool isHeard(const BluetoothDevice &device) {
    return device.iconName.starts_with("audio") && !device.iconName.starts_with("audio-input");
}

std::vector<MenuSection> soundMenu(
    const std::vector<AudioOutput> &outputs,
    const BluetoothState &bluetooth,
    const std::vector<Receiver> &receivers,
    const std::function<void(uint32_t node)> &choose,
    const std::function<void(const BluetoothDevice &device)> &connect,
    std::shared_ptr<morphglass::View> volume
) {
    std::vector<MenuSection> sections{
        {.title = "",
         .rows =
             {{.kind = Kind::Title, .id = "title", .title = "Sound"},
              {.kind = Kind::View, .id = "volume", .view = std::move(volume)}}},
        {.title = "Output"}
    };
    for (const AudioOutput &output : outputs) {
        sections.back().rows.push_back(
            {.id = "output " + std::to_string(output.node),
             .title = output.name,
             .symbol = deviceSymbol(output.iconName.empty() ? "audio" : output.iconName),
             .isOn = output.isDefault,
             .action = [choose, node = output.node] { choose(node); }}
        );
    }
    for (const BluetoothDevice &device : bluetooth.devices) {
        // One that is connected is an output.
        if (bluetooth.isOn && isHeard(device) && !device.isConnected) {
            sections.back().rows.push_back(deviceRow(device, [connect, device] { connect(device); }));
        }
    }
    if (receivers.empty()) {
        return sections;
    }
    sections.push_back({.title = "On This Network"});
    for (const Receiver &receiver : receivers) {
        const char *protocol = receiver.protocol == Receiver::Protocol::Cast ? "Google Cast" : "AirPlay";
        // shortcut: they are found, but nothing sends them the sound yet; enable them when something does.
        sections.back().rows.push_back(
            {.id = std::string(protocol) + " " + receiver.name,
             .title = receiver.name,
             .detail = protocol,
             .symbol = receiver.hasScreen ? "airplay.video" : "airplay.audio",
             .isEnabled = false}
        );
    }
    return sections;
}

namespace {

// Where any of them can have a mark, the text of all lines up after it.
MenuRow trayRow(std::string id, std::string title, const std::vector<TrayRow> &rows, bool isMarked) {
    MenuRow row{.id = std::move(id), .title = std::move(title), .isPlain = true};
    if (std::ranges::any_of(rows, &TrayRow::isMarkable)) {
        row.icon = "checkmark";
        row.hidesIcon = !isMarked;
    }
    return row;
}

std::vector<MenuSection> groupsOf(
    const std::vector<TrayRow> &rows,
    uint32_t item,
    const TrayActions &actions,
    const std::function<void(int row)> &open
) {
    std::vector<MenuSection> groups(1);
    for (const TrayRow &each : rows) {
        if (each.isLine) {
            if (!groups.back().rows.empty()) {
                groups.emplace_back();
            }
            continue;
        }
        MenuRow row = trayRow("row " + std::to_string(each.id), each.title, rows, each.isMarked);
        row.isPage = each.isMenu;
        row.isEnabled = each.isEnabled;
        if (each.isMenu) {
            row.action = [open, id = each.id] { open(id); };
        } else {
            row.action = [choose = actions.choose, item, id = each.id] { choose(item, id); };
        }
        groups.back().rows.push_back(std::move(row));
    }
    if (groups.back().rows.empty()) {
        groups.pop_back();
    }
    return groups;
}

const TrayRow *findRow(const std::vector<TrayRow> &rows, int id) {
    for (const TrayRow &row : rows) {
        if (const TrayRow *found = row.id == id ? &row : findRow(row.rows, id)) {
            return found;
        }
    }
    return nullptr;
}

} // namespace

std::string captureText(const Capture &capture) {
    return capture.program + " is using " +
           (!capture.hasCamera       ? "the microphone"
            : !capture.hasMicrophone ? "the camera"
                                     : "the camera and the microphone");
}

std::string quietText(std::chrono::local_seconds until, std::chrono::local_seconds now) {
    if (until == untilTurnedOff) {
        return "On";
    }
    const auto dates = regionalDates();
    const auto day = [](std::chrono::local_seconds time) {
        return std::chrono::floor<std::chrono::days>(time);
    };
    return (day(until) == day(now) ? "Until " : "Until tomorrow, ") + momentText(until, until, dates);
}

std::vector<MenuSection>
focusMenu(const Quiet &quiet, std::chrono::local_seconds now, const StatusActions &actions) {
    using namespace std::chrono_literals;
    constexpr auto morning = 7h;
    constexpr auto evening = 19h;
    const auto today = std::chrono::floor<std::chrono::days>(now);
    const auto set = actions.setDoNotDisturb;
    MenuSection times{.title = "Turn On"};
    const auto add = [&](const char *title, std::chrono::local_seconds until) {
        times.rows.push_back(
            {.id = title,
             .title = title,
             .mark = quiet == until ? Mark::Check : Mark::None,
             .action = [set, until] { set(until); }}
        );
    };
    // The header looks at it when a minute begins.
    add("For 1 Hour", std::chrono::floor<std::chrono::minutes>(now) + 1h);
    if (now < today + morning) {
        add("Until This Morning", today + morning);
    }
    if (now < today + evening) {
        add("Until This Evening", today + evening);
    }
    add("Until Tomorrow", today + std::chrono::days(1) + morning);
    return {
        {.title = "",
         .rows =
             {{.kind = Kind::Title,
               .id = "title",
               .title = "Do Not Disturb",
               .detail = quiet && *quiet != untilTurnedOff ? quietText(*quiet, now) : "",
               .isOn = quiet.has_value(),
               .action = [set, isOn = quiet.has_value()] { set(isOn ? Quiet() : untilTurnedOff); }}}},
        std::move(times)
    };
}

std::vector<MenuSection>
trayMenu(const TrayItem &item, const TrayActions &actions, const std::function<void(int row)> &open) {
    auto sections = groupsOf(item.rows, item.number, actions, open);
    // A press on the icon is for its menu here, so what it does elsewhere is the first of its rows.
    if (item.canOpen && !sections.empty()) {
        MenuRow row = trayRow("open", "Open " + item.name, item.rows, false);
        row.action = [ask = actions.open, number = item.number] { ask(number); };
        sections.insert(sections.begin(), MenuSection{.title = "", .rows = {std::move(row)}});
    }
    return sections;
}

std::vector<MenuSection> trayPage(
    const TrayItem &item,
    int row,
    const TrayActions &actions,
    std::function<void()> back,
    const std::function<void(int row)> &open
) {
    const TrayRow *known = findRow(item.rows, row);
    if (!known) {
        return {};
    }
    auto sections = groupsOf(known->rows, item.number, actions, open);
    sections.insert(
        sections.begin(), MenuSection{.title = "", .rows = {backRow(known->title, std::move(back))}}
    );
    return sections;
}

} // namespace dewmorph
