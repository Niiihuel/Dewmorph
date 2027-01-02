//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/StatusMenus.h"
#include "Language/Language.h"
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
    return mode == "power-saver"   ? tr("Low Power")
           : mode == "balanced"    ? tr("Automatic")
           : mode == "performance" ? tr("High Power")
                                   : mode;
}

// Networks may have names that are not text.
std::string shown(const std::string &name) {
    g_autofree char *valid = g_utf8_make_valid(name.data(), static_cast<gssize>(name.size()));
    return valid;
}

std::string stateOf(const WiFiNetwork &network) {
    return network.isJoining   ? tr("Connecting…")
           : network.hasFailed ? tr("Could not connect")
           : network.isJoined  ? tr("Connected")
                               : "";
}

const char *sessionName(SessionAction action) {
    switch (action) {
        case SessionAction::Sleep:
            return tr("Sleep");
        case SessionAction::Restart:
            return tr("Restart");
        case SessionAction::ShutDown:
            return tr("Shut Down");
        case SessionAction::Lock:
            return tr("Lock Screen");
        case SessionAction::LogOut:
            return tr("Log Out");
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
    return device.isConnecting  ? tr("Connecting…")
           : device.hasFailed   ? tr("Could not connect")
           : device.isConnected ? tr("Connected")
                                : "";
}

// Of a panel: what looks for more, and the spinner while it does.
MenuRow searchRow(const char *title, bool isSearching, std::function<void()> search) {
    return {
        .id = "search",
        .title = isSearching ? tr("Searching…") : title,
        .isPlain = true,
        .mark = isSearching ? Mark::Progress : Mark::None,
        .isEnabled = !isSearching,
        .action = std::move(search)
    };
}

MenuRow deviceRow(const BluetoothDevice &device, std::function<void()> action) {
    return {
        .id = "device " + device.path,
        .title = device.name,
        .detail = device.battery ? tr("Battery ") + std::to_string(*device.battery) + "%" : stateOf(device),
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
        .message = tr("The applications will close, and what is not saved will be lost."),
        .title = action == SessionAction::LogOut     ? tr("Are you sure you want to log out?")
                 : action == SessionAction::ShutDown ? tr("Are you sure you want to shut down the computer?")
                                                     : tr("Are you sure you want to restart the computer?"),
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
               .title = tr("About This Computer"),
               .icon = "info.circle",
               .action = openComputer},
              {.id = "settings",
               .title = tr("System Settings"),
               .value = updates == 0   ? ""
                        : updates == 1 ? "1 update"
                                       : std::to_string(updates) + tr(" updates"),
               .icon = "gearshape.fill",
               .action = [open = actions.openSettings, part = updates > 0 ? "updates" : ""] { open(part); }},
              {.id = "activity", .title = tr("Activity"), .icon = "waveform", .action = actions.openActivity},
              {.id = "applications",
               .title = tr("Applications"),
               .icon = "square.grid.2x2.fill",
               .action = actions.showApplications},
              {.id = "wallpapers",
               .title = tr("Wallpapers"),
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
         {std::pair(tr("Processor"), computer.processor),
          std::pair(tr("Memory"), computer.memory),
          std::pair(tr("System"), computer.system),
          std::pair(tr("Kernel"), computer.kernel)}) {
        // Not every processor tells its name.
        addProperty(sections.back().rows, title, detail);
    }
    return sections;
}

std::vector<MenuSection> applicationMenu(const ApplicationState &state, const StatusActions &actions) {
    MenuRow quit = windowRow(tr("Quit"), "power", WindowAction::Quit, actions);
    quit.title += " " + shown(state.name);
    MenuRow zoom = windowRow(tr("Zoom"), "plus", WindowAction::Zoom, actions);
    zoom.mark = state.isZoomed ? Mark::Check : Mark::None;
    MenuRow full =
        windowRow(tr("Full Screen"), "arrow.up.left.and.arrow.down.right", WindowAction::FullScreen, actions);
    full.title = state.isFullScreen ? tr("Exit Full Screen") : tr("Enter Full Screen");
    std::vector<MenuRow> rows;
    if (state.canMinimize) {
        rows.push_back(windowRow(tr("Minimize"), "minus", WindowAction::Minimize, actions));
    }
    rows.push_back(std::move(zoom));
    rows.push_back(std::move(full));
    return {
        {.title = "", .rows = std::move(rows)},
        {.title = "",
         .rows = {windowRow(tr("Close Window"), "xmark", WindowAction::Close, actions), std::move(quit)}}
    };
}

std::vector<MenuSection> batteryMenu(
    const BatteryState &state, const StatusActions &actions, const std::function<void()> &openHealth
) {
    MenuRow title{
        .kind = Kind::Title,
        .id = "title",
        .title = tr("Battery"),
        .detail = state.isPluggedIn ? tr("Power Source: Power Adapter") : tr("Power Source: Battery"),
        .value = percent(state.level)
    };
    if (state.isFull) {
        title.detail += tr("\nFully Charged");
    } else if (state.isCharging) {
        // UPower counts until it is full, and it does not get there.
        const bool stops = state.isChargeLimited && state.level < state.chargeLimit;
        const int left =
            stops ? static_cast<int>(
                        std::lround(state.minutesLeft * (state.chargeLimit - state.level) / (1 - state.level))
                    )
                  : state.minutesLeft;
        title.detail += "\n" + (left ? stops ? tr("%1 until %2", {timeText(left), percent(state.chargeLimit)})
                                             : tr("%1 until full", {timeText(left)})
                                     : tr("Charging"));
    } else if (state.isPluggedIn) {
        title.detail += state.isChargeLimited ? tr("\nCharging on Hold") : tr("\nNot Charging");
    } else if (state.minutesLeft) {
        title.detail += "\n" + timeText(state.minutesLeft) + tr(" remaining");
    }
    std::vector<MenuSection> sections{{.title = "", .rows = {std::move(title)}}};
    if (!state.modes.empty()) {
        sections.push_back({.title = tr("Energy Mode")});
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
             .title = state.chargeLimit > 0 ? tr("Limit Charge to ") + percent(state.chargeLimit)
                                            : tr("Limit Charge"),
             .isOn = state.isChargeLimited,
             .action = [set = actions.setChargeLimited, on = !state.isChargeLimited] { set(on); }}
        );
    }
    if (state.health > 0) {
        care.push_back({.id = "health", .title = tr("Battery Health"), .isPage = true, .action = openHealth});
    }
    if (!care.empty()) {
        sections.push_back({.title = "", .rows = std::move(care)});
    }
    return sections;
}

std::vector<MenuSection> batteryPanel(
    const BatteryState &state,
    const std::optional<std::vector<HungryApplication>> &hungry,
    const StatusActions &actions
) {
    auto sections = batteryMenu(state, actions, {});
    std::vector<MenuSection> panel{std::move(sections.front())};
    const auto modes = std::ranges::find(sections, tr("Energy Mode"), &MenuSection::title);
    if (modes != sections.end()) {
        for (MenuRow &row : modes->rows) {
            row.isOn = std::exchange(row.mark, Mark::None) == Mark::Check;
            row.symbol = row.id == "mode power-saver"   ? "header.power.low"
                         : row.id == "mode performance" ? "header.power.high"
                                                        : "header.power.automatic";
        }
        // That of a Mac is the first one.
        std::ranges::stable_partition(modes->rows, [](const MenuRow &row) {
            return row.id == "mode balanced";
        });
        panel.push_back(std::move(*modes));
    }
    if (!hungry || hungry->empty()) {
        panel.push_back(
            {.title = "",
             .rows = {
                 {.kind = Kind::Note,
                  .id = "hungry",
                  .title = hungry ? tr("No Apps Using Significant Energy")
                                  : tr("Collecting Power Usage Information…")}
             }}
        );
        return panel;
    }
    panel.push_back({.title = tr("Using Significant Energy")});
    for (const HungryApplication &each : *hungry) {
        panel.back().rows.push_back(
            {.id = "hungry " + each.application,
             .title = each.name,
             .image = each.icon,
             .action = actions.openActivity}
        );
    }
    return panel;
}

std::vector<MenuSection> batteryPage(const BatteryState &state, std::function<void()> back) {
    if (state.health <= 0) {
        return {};
    }
    std::vector<MenuRow> rows;
    addProperty(rows, tr("Maximum Capacity"), percent(state.health));
    addProperty(rows, tr("Full Charge"), measure(state.fullCharge, "Wh"));
    addProperty(rows, tr("When New"), measure(state.designCharge, "Wh"));
    addProperty(rows, tr("Cycle Count"), state.cycles ? std::to_string(state.cycles) : "");
    addProperty(
        rows, state.isPluggedIn ? tr("Charging With") : tr("Power in Use"), measure(state.power, "W")
    );
    return {
        {.title = "", .rows = {backRow(tr("Battery Health"), std::move(back))}},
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
              .title = tr("Wi-Fi"),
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
            sections.push_back({.title = known ? tr("Known Networks") : tr("Other Networks")});
            std::ranges::for_each(state.networks | std::views::filter(isShown), add);
        }
    }
    return sections;
}

std::vector<MenuSection> networkPanel(
    const NetworkState &state,
    const StatusActions &actions,
    bool showsOthers,
    std::function<void()> toggle,
    const std::function<void(const std::string &network)> &open
) {
    auto sections = networkMenu(state, actions, open);
    if (const auto wired = std::ranges::find(state.wired, true, &WiredLink::isConnected);
        wired != state.wired.end()) {
        MenuRow &title = sections.front().rows.front();
        title.detail = "Ethernet (" + wired->name + ")";
        title.detailName = "Ethernet:";
    }
    for (MenuSection &section : sections | std::views::drop(1)) {
        for (MenuRow &row : section.rows) {
            const auto network = std::ranges::find(state.networks, row.id.substr(8), &WiFiNetwork::name);
            row.isPage = false;
            if (row.isEnabled) {
                row.details = row.action;
            }
            // Its circle tells the rest.
            row.detail = network->hasFailed && !network->isJoining ? stateOf(*network) : "";
            if (network->isJoined) {
                row.action = actions.leave;
            } else if (!network->isSecured || (network->isKnown && !network->hasFailed)) {
                row.action = [join = actions.join, name = network->name] { join(name, ""); };
            }
        }
        if (section.title == tr("Other Networks")) {
            section.title = "";
            if (!showsOthers) {
                section.rows.clear();
            }
            section.rows.insert(
                section.rows.begin(),
                {.kind = Kind::Disclosure,
                 .id = "others",
                 .title = tr("Other Networks"),
                 .isOn = showsOthers,
                 .action = toggle}
            );
        }
    }
    if (state.isOn) {
        MenuRow row = searchRow(tr("Search for Networks"), state.isScanning, actions.scan);
        sections.push_back({.title = "", .rows = {std::move(row)}});
    }
    return sections;
}

std::vector<MenuSection> networkPage(
    const WiFiNetwork &network,
    const StatusActions &actions,
    std::function<void()> back,
    std::function<void()> forget,
    const std::function<void(const std::string &settings)> &openAddresses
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
        rows.push_back(
            {.kind = Kind::Button, .id = "leave", .title = tr("Disconnect"), .action = actions.leave}
        );
    } else if (network.isSecured && (!network.isKnown || network.hasFailed)) {
        const auto enter = [join = actions.join, name = network.name](const std::string &password) {
            join(name, password);
        };
        rows.push_back({.kind = Kind::Password, .id = "password", .title = tr("Password"), .enter = enter});
        rows.push_back({.kind = Kind::Button, .id = "join", .title = tr("Connect"), .enter = enter});
    } else {
        rows.push_back(
            {.kind = Kind::Button,
             .id = "join",
             .title = tr("Connect"),
             .action = [join = actions.join, name = network.name] { join(name, ""); }}
        );
    }
    // Nothing comes between somebody and the password.
    if (!rows.back().enter) {
        MenuSection properties{.title = ""};
        addProperty(properties.rows, tr("Security"), network.security);
        addProperty(
            properties.rows,
            tr("Signal"),
            network.strength == 3   ? tr("Strong")
            : network.strength == 2 ? tr("Fair")
                                    : tr("Weak")
        );
        addProperty(properties.rows, tr("Band"), network.band);
        addProperty(properties.rows, tr("IP Address"), network.address);
        addProperty(properties.rows, tr("Router"), network.router);
        if (!network.ip.path.empty() && !network.isJoining) {
            properties.rows.push_back(addressesRow(network.ip, openAddresses));
        }
        sections.push_back(std::move(properties));
    }
    if (network.isKnown && !network.isJoining) {
        sections.push_back(
            {.title = "",
             .rows = {
                 {.kind = Kind::Button,
                  .id = "forget",
                  .title = tr("Forget This Network"),
                  .action = std::move(forget)}
             }}
        );
    }
    return sections;
}

MenuRow addressesRow(
    const IPSettings &settings, const std::function<void(const std::string &settings)> &openAddresses
) {
    return {
        .id = "addresses " + settings.path,
        .title = tr("Configure IP"),
        .detail = settings.hasFailed ? tr("It could not be changed") : "",
        .value = settings.isManual ? tr("Manual") : tr("Automatic"),
        .isPlain = true,
        .isPage = true,
        .action = [openAddresses, path = settings.path] { openAddresses(path); }
    };
}

std::vector<MenuSection> addressesPage(
    const IPSettings &settings,
    const WantedAddresses &wanted,
    const StatusActions &actions,
    std::function<void()> refresh,
    std::function<void()> back
) {
    const IPSettings now = wanted->value_or(settings);
    const WrongAddresses wrong = wrongIn(now);
    const auto save = [wanted, set = actions.setAddresses, back] {
        if (*wanted && !wrongIn(**wanted).any()) {
            const IPSettings asked = **wanted;
            wanted->reset();
            back();
            set(asked);
        }
    };
    const auto edit = [wanted, settings, refresh](const auto &change) {
        IPSettings edited = wanted->value_or(settings);
        change(edited);
        *wanted = edited == settings ? std::nullopt : std::optional(edited);
        refresh();
    };
    const auto field = [&](const char *title, std::string IPSettings::*value, bool isWrong) {
        return MenuRow{
            .kind = Kind::Field,
            .id = title,
            .title = title,
            .value = now.*value,
            .enter = [save](const std::string &) { save(); },
            .change = [edit, value](
                          const std::string &text
                      ) { edit([&](IPSettings &edited) { edited.*value = text; }); },
            // An empty one is seen to be missing.
            .isWrong = isWrong && !(now.*value).empty()
        };
    };
    const std::vector<std::string> ways{tr("Automatic"), tr("Manual")};
    MenuSection addresses{
        .title = "",
        .rows = {
            {.kind = Kind::PopUp,
             .id = "way",
             .title = "IPv4",
             .value = ways[now.isManual ? 1 : 0],
             .options = ways,
             .choose = [edit, settings](size_t option) {
                 edit([&](IPSettings &edited) {
                     edited.isManual = option == 1;
                     // It starts from what it has. The network no longer gives its servers then, and
                     // no name would be found without them.
                     if (edited.isManual && edited.servers.empty()) {
                         edited.servers = edited.given;
                     } else if (!edited.isManual && edited.servers == edited.given) {
                         edited.servers = settings.isManual ? "" : settings.servers;
                     }
                 });
             }}
        }
    };
    if (now.isManual) {
        addresses.rows.push_back(field(tr("IP Address"), &IPSettings::address, wrong.address));
        addresses.rows.push_back(field(tr("Subnet Mask"), &IPSettings::mask, wrong.mask));
        addresses.rows.push_back(field(tr("Router"), &IPSettings::router, wrong.router));
        addresses.rows[2].placeholder = "255.255.255.0";
    } else if (!settings.isManual) {
        // Otherwise it is not known yet which ones it will be given.
        addProperty(addresses.rows, tr("IP Address"), settings.address);
        addProperty(addresses.rows, tr("Subnet Mask"), settings.mask);
        addProperty(addresses.rows, tr("Router"), settings.router);
    }
    MenuSection servers{.title = "", .rows = {field("DNS", &IPSettings::servers, wrong.servers)}};
    servers.rows[0].placeholder = now.isManual ? tr("None") : settings.isManual ? tr("Automatic") : now.given;
    return {
        {.title = "", .rows = {backRow(tr("Configure IP"), std::move(back))}},
        std::move(addresses),
        std::move(servers),
        {.title = "",
         .rows = {
             {.kind = Kind::Button,
              .id = "save",
              .title = tr("Save"),
              .isEnabled = *wanted && !wrong.any(),
              .action = save}
         }}
    };
}

std::vector<MenuSection>
forgettingPage(const WiFiNetwork &network, const StatusActions &actions, std::function<void()> back) {
    if (!network.isKnown) {
        return {};
    }
    return confirmationPage(
        tr("Forget “") + shown(network.name) + "”?",
        tr("This computer will no longer join it, and will ask for its password again."),
        tr("Forget"),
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
              .title = tr("Bluetooth"),
              .isOn = state.isOn,
              .action = [set = actions.setBluetooth, on = !state.isOn] { set(on); }}
         }}
    };
    if (!state.isOn) {
        return sections;
    }
    MenuSection paired{.title = tr("Devices")};
    MenuSection near{.title = tr("Nearby Devices")};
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
        paired.title = tr("No Paired Devices");
    }
    sections.push_back(std::move(paired));
    if (!near.rows.empty()) {
        sections.push_back(std::move(near));
    }
    return sections;
}

std::vector<MenuSection> bluetoothPanel(
    const BluetoothState &state,
    const StatusActions &actions,
    const std::function<void(const std::string &device)> &open
) {
    auto own = state;
    // Those that are near are for who looks for them.
    if (!state.isSearching) {
        std::erase_if(own.devices, [](const BluetoothDevice &device) { return !device.isPaired; });
    }
    auto sections = bluetoothMenu(own, actions, open);
    for (MenuSection &section : sections | std::views::drop(1)) {
        for (MenuRow &row : section.rows) {
            const auto device = std::ranges::find(own.devices, row.id.substr(7), &BluetoothDevice::path);
            if (device->battery) {
                row.value = std::to_string(*device->battery) + "%";
            }
            if (device->battery || device->isConnected) {
                row.detail.clear();
            }
        }
    }
    if (state.isOn) {
        MenuRow row = searchRow(tr("Search for Devices"), state.isSearching, [search = actions.search] {
            search(true);
        });
        sections.push_back({.title = "", .rows = {std::move(row)}});
    }
    return sections;
}

std::vector<MenuSection>
devicePage(
    const BluetoothDevice &device,
    const StatusActions &actions,
    std::function<void()> forget,
    std::function<void()> back
) {
    std::vector<MenuSection> sections{{.title = "", .rows = {backRow(device.name, std::move(back))}}};
    sections.push_back({.title = device.isConnecting ? "" : stateOf(device)});
    sections.back().rows.push_back(
        {.kind = Kind::Button,
         .id = "connect",
         .title = device.isConnecting  ? stateOf(device)
                  : device.isConnected ? tr("Disconnect")
                                       : tr("Connect"),
         .mark = device.isConnecting ? Mark::Progress : Mark::None,
         .isEnabled = !device.isConnecting,
         .action = [set = actions.setConnected, path = device.path, on = !device.isConnected] {
             set(path, on);
         }}
    );
    MenuSection properties{.title = ""};
    addProperty(properties.rows, tr("Battery"), device.battery ? std::to_string(*device.battery) + "%" : "");
    addProperty(properties.rows, tr("Address"), device.address);
    if (!properties.rows.empty()) {
        sections.push_back(std::move(properties));
    }
    if (!device.isConnecting) {
        sections.push_back(
            {.title = "",
             .rows = {
                 {.kind = Kind::Button,
                  .id = "forget",
                  .title = tr("Forget This Device"),
                  .action = std::move(forget)}
             }}
        );
    }
    return sections;
}

std::vector<MenuSection>
forgettingPage(const BluetoothDevice &device, const StatusActions &actions, std::function<void()> back) {
    return confirmationPage(
        tr("Forget “") + device.name + "”?",
        tr("It will no longer connect to this computer until it is paired again."),
        tr("Forget"),
        [forget = actions.forgetDevice, path = device.path] { forget(path); },
        std::move(back)
    );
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
             {{.kind = Kind::Title, .id = "title", .title = tr("Sound")},
              {.kind = Kind::View, .id = "volume", .view = std::move(volume)}}},
        {.title = tr("Output")}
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
    sections.push_back({.title = tr("On This Network")});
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
    return capture.program + tr(" is using ") +
           (!capture.hasCamera       ? tr("the microphone")
            : !capture.hasMicrophone ? tr("the camera")
                                     : tr("the camera and the microphone"));
}

std::string quietText(std::chrono::local_seconds until, std::chrono::local_seconds now) {
    if (until == untilTurnedOff) {
        return tr("On");
    }
    const auto dates = regionalDates();
    const auto day = [](std::chrono::local_seconds time) {
        return std::chrono::floor<std::chrono::days>(time);
    };
    return (day(until) == day(now) ? tr("Until ") : tr("Until tomorrow, ")) + momentText(until, until, dates);
}

std::vector<MenuSection>
focusMenu(const Quiet &quiet, std::chrono::local_seconds now, const StatusActions &actions) {
    using namespace std::chrono_literals;
    constexpr auto morning = 7h;
    constexpr auto evening = 19h;
    const auto today = std::chrono::floor<std::chrono::days>(now);
    const auto set = actions.setDoNotDisturb;
    MenuSection times{.title = tr("Turn On")};
    const auto add = [&](const char *title, std::chrono::local_seconds until) {
        times.rows.push_back(
            {.id = title,
             .title = title,
             .mark = quiet == until ? Mark::Check : Mark::None,
             .action = [set, until] { set(until); }}
        );
    };
    // The header looks at it when a minute begins.
    add(tr("For 1 Hour"), std::chrono::floor<std::chrono::minutes>(now) + 1h);
    if (now < today + morning) {
        add(tr("Until This Morning"), today + morning);
    }
    if (now < today + evening) {
        add(tr("Until This Evening"), today + evening);
    }
    add(tr("Until Tomorrow"), today + std::chrono::days(1) + morning);
    return {
        {.title = "",
         .rows =
             {{.kind = Kind::Title,
               .id = "title",
               .title = tr("Do Not Disturb"),
               .detail = quiet && *quiet != untilTurnedOff ? quietText(*quiet, now) : "",
               .isOn = quiet.has_value(),
               .action = [set, isOn = quiet.has_value()] { set(isOn ? Quiet() : untilTurnedOff); }}}},
        std::move(times)
    };
}

std::vector<MenuSection> focusPanel(
    const Quiet &quiet,
    std::chrono::local_seconds now,
    const StatusActions &actions,
    bool showsTimes,
    std::function<void()> toggle
) {
    auto sections = focusMenu(quiet, now, actions);
    MenuRow mode = std::move(sections.front().rows.front());
    mode.kind = Kind::Choice;
    mode.id = "mode";
    mode.symbol = "moon.fill";
    mode.color = morphglass::Color::systemIndigo();
    mode.details = std::move(toggle);
    sections.front().rows = {{.kind = Kind::Title, .id = "title", .title = tr("Focus")}};
    auto times = std::move(sections.back().rows);
    sections.back() = {.title = "", .rows = {std::move(mode)}};
    if (showsTimes || quiet) {
        for (MenuRow &row : times) {
            row.isPlain = true;
            sections.back().rows.push_back(std::move(row));
        }
    }
    return sections;
}

std::vector<MenuSection>
trayMenu(const TrayItem &item, const TrayActions &actions, const std::function<void(int row)> &open) {
    auto sections = groupsOf(item.rows, item.number, actions, open);
    // A press on the icon is for its menu here, so what it does elsewhere is the first of its rows.
    if (item.canOpen && !sections.empty()) {
        MenuRow row = trayRow("open", tr("Open ") + item.name, item.rows, false);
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
