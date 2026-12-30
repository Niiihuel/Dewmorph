//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/SettingsPanes.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include <algorithm>
#include <cmath>
#include <glib.h>

namespace dewmorph {
namespace {
using morphglass::Color;
using Kind = MenuRow::Kind;

// Never without an end, which marks an OLED screen.
constexpr std::array idleChoices{1, 2, 5, 10};

std::string percent(double part) {
    return std::to_string(std::lround(part * 100)) + "%";
}

// Networks may have names that are not text.
std::string valid(const std::string &name) {
    g_autofree char *text = g_utf8_make_valid(name.data(), static_cast<gssize>(name.size()));
    return text;
}

std::string minutesText(int minutes) {
    return std::to_string(minutes) + (minutes == 1 ? " Minute" : " Minutes");
}

MenuRow switchRow(std::string title, bool isOn, std::function<void(bool isOn)> set) {
    std::string id = title;
    return {
        .kind = Kind::Switch,
        .id = std::move(id),
        .title = std::move(title),
        .isOn = isOn,
        .action = [set = std::move(set), isOn] { set(!isOn); }
    };
}

MenuRow viewRow(std::string title, std::shared_ptr<morphglass::View> view) {
    std::string id = title;
    return {.kind = Kind::View, .id = std::move(id), .title = std::move(title), .view = std::move(view)};
}

MenuRow sliderRow(std::string title, std::shared_ptr<morphglass::View> slider) {
    MenuRow row = viewRow(std::move(title), std::move(slider));
    row.kind = Kind::Slider;
    return row;
}

MenuRow buttonRow(std::string title, std::function<void()> action) {
    std::string id = title;
    return {
        .kind = Kind::Button, .id = std::move(id), .title = std::move(title), .action = std::move(action)
    };
}

// Where one of the rows of a menu has a mark, a menu of its own at the end of a single one.
MenuRow popUpRow(const MenuSection &menu) {
    MenuRow row{.kind = Kind::PopUp, .id = menu.title, .title = menu.title};
    std::vector<std::function<void()>> actions;
    for (const MenuRow &each : menu.rows) {
        row.options.push_back(each.title);
        actions.push_back(each.action);
        if (!each.hidesIcon) {
            row.value = each.title;
        }
    }
    row.choose = [actions = std::move(actions)](size_t option) { actions.at(option)(); };
    return row;
}

MenuRow idleRow(const SettingsState &state, const SettingsActions &actions) {
    MenuRow row{
        .kind = Kind::PopUp,
        .id = "idle",
        .title = "Turn Off the Screen After",
        .detail = "It is locked then too",
        .value = minutesText(state.shell.idleMinutes),
        .choose = [change = actions.changeShell](size_t option) {
            change([option](ShellSettings &shell) { shell.idleMinutes = idleChoices.at(option); });
        }
    };
    std::ranges::transform(idleChoices, std::back_inserter(row.options), minutesText);
    return row;
}

template <class Field>
std::function<void(bool)> setter(const SettingsActions &actions, Field Appearance::*field) {
    return [change = actions.changeAppearance, field](bool isOn) {
        change([&](Appearance &appearance) { appearance.*field = isOn; });
    };
}

std::vector<MenuSection> barSections(const SettingsState &state, const SettingsActions &actions) {
    const Appearance &now = state.appearance;
    MenuSection clock{
        .title = "Clock",
        .rows = {
            switchRow("24-Hour Time", now.uses24HourClock, setter(actions, &Appearance::uses24HourClock)),
            switchRow("Show the Date", now.showsDate, setter(actions, &Appearance::showsDate)),
            switchRow("Show the Seconds", now.showsSeconds, setter(actions, &Appearance::showsSeconds))
        }
    };

    struct Icon {
        const char *name;
        const char *title;
        const char *symbol;
    };

    // Those that the Control Center can take in and out of the header.
    static constexpr std::array icons{
        Icon{"wifi", "Wi-Fi", "wifi"},
        Icon{"bluetooth", "Bluetooth", "bluetooth"},
        Icon{"sound", "Sound", "speaker.wave.3.fill"},
        Icon{"display", "Display", "sun.max.fill"},
        Icon{"night-shift", "Night Shift", "sun.horizon.fill"},
        Icon{"dark-mode", "Dark Mode", "circle.righthalf.filled"},
        Icon{"focus", "Focus", "moon.fill"},
        Icon{"media", "Now Playing", "music.note"},
        Icon{"screenshot", "Screenshot", "camera.fill"}
    };
    MenuSection shown{.title = "Icons"};
    const auto header = wholeHeader(state.shell.layout.header);
    for (const Icon &icon : icons) {
        const auto place = std::ranges::find(header, icon.name, &HeaderPlace::name);
        MenuRow row = switchRow(
            icon.title,
            place != header.end() && place->isIn,
            [change = actions.changeShell, name = std::string(icon.name)](bool isIn) {
                change([&](ShellSettings &shell) {
                    auto &places = shell.layout.header;
                    places = wholeHeader(places);
                    std::ranges::find(places, name, &HeaderPlace::name)->isIn = isIn;
                });
            }
        );
        row.id = std::string("icon ") + icon.name;
        row.icon = icon.symbol;
        shown.rows.push_back(std::move(row));
    }
    if (state.battery.isPresent) {
        clock.rows.push_back(switchRow(
            "Show the Battery Percentage",
            now.showsBatteryLevel,
            setter(actions, &Appearance::showsBatteryLevel)
        ));
        clock.title = "Clock and Battery";
    }
    return {
        std::move(clock),
        std::move(shown),
        {.title = "Control Center",
         .rows = {buttonRow("Edit Controls…", [say = actions.say] { say("edit-controls"); })}}
    };
}

std::vector<MenuSection> captureSections(const SettingsState &state, const SettingsActions &actions) {
    const CaptureOptions &options = state.shell.capture;
    const auto choose = [change = actions.changeShell, records = options.records](CaptureOptions chosen) {
        // What the bar of the screenshots takes is chosen there.
        chosen.records = records;
        change([&](ShellSettings &shell) { shell.capture = chosen; });
    };
    const auto chooseFolder = [change = actions.changeShell, ask = actions.chooseFolder] {
        ask([change](const std::filesystem::path &folder) {
            change([&](ShellSettings &shell) {
                shell.capture.folder = folder;
                shell.capture.goesToClipboard = false;
            });
        });
    };
    CaptureOptions pictures = options;
    pictures.records = false;
    CaptureOptions videos = options;
    videos.records = true;
    MenuSection places;
    MenuSection more;
    for (const MenuSection &each : captureMenu(pictures, {}, choose, chooseFolder)) {
        if (each.title != "Options") {
            places.rows.push_back(popUpRow(each));
            continue;
        }
        for (const MenuRow &row : each.rows) {
            more.rows.push_back(switchRow(row.title, !row.hidesIcon, [act = row.action](bool) { act(); }));
        }
    }
    for (const MenuSection &each : captureMenu(videos, state.audio.inputs, choose, chooseFolder)) {
        if (each.title == "Microphone") {
            places.rows.push_back(popUpRow(each));
            places.rows.back().detail = "For the videos of the screen";
        }
    }
    return {std::move(places), std::move(more)};
}

std::vector<MenuSection> notificationSections(const SettingsState &state, const SettingsActions &actions) {
    auto sections = focusMenu(state.shell.quiet, morphglass::currentCalendarDate(), actions.status);
    if (state.programs.empty()) {
        return sections;
    }
    sections.push_back({.title = "Show the Notifications of"});
    for (const NotifyingProgram &program : state.programs) {
        MenuRow row = switchRow(
            program.name,
            !state.shell.silent.contains(program.name),
            [change = actions.changeShell, name = program.name](bool isShown) {
                change([&](ShellSettings &shell) {
                    if (isShown) {
                        shell.silent.erase(name);
                    } else {
                        shell.silent.insert(name);
                    }
                });
            }
        );
        row.id = "program " + program.name;
        row.detail = row.isOn ? "" : "Only in the notification center";
        row.image = program.icon;
        sections.back().rows.push_back(std::move(row));
    }
    return sections;
}

std::vector<MenuSection> shortcutSections(const SettingsState &state, const SettingsActions &actions) {
    MenuSection keys{.title = "Press one to type other keys for it"};
    for (const auto &[word, title] :
         {std::pair("search", "Search"),
          std::pair("applications", "Applications"),
          std::pair("clipboard", "Clipboard"),
          std::pair("keys", "Keybinds"),
          std::pair("wallpapers", "Wallpapers"),
          std::pair("notifications", "Notification Center"),
          std::pair("controls", "Control Center"),
          std::pair("settings", "System Settings"),
          std::pair("activity", "Activity"),
          std::pair("menu", "Menus of the Header"),
          std::pair("timer", "Timer"),
          std::pair("screenshot-screen", "Screenshot of the Screen"),
          std::pair("screenshot-part", "Screenshot of a Part"),
          std::pair("screenshot", "Screenshot Options"),
          std::pair("lock", "Lock Screen")}) {
        const auto found = state.shortcuts.find(word);
        const bool isTyped = state.typed == word;
        keys.rows.push_back(
            {.id = word,
             .title = title,
             .detail = isTyped                       ? "Escape leaves it as it was, and Backspace without any"
                       : state.refused.first == word ? state.refused.second
                                                     : "",
             .value = isTyped                          ? "Type the Keys…"
                      : found == state.shortcuts.end() ? "None"
                                                       : found->second,
             .action = [type = actions.typeShortcut, word] { type(word); }}
        );
    }
    return {std::move(keys)};
}

} // namespace

const std::vector<PaneLook> &allPanes() {
    static const std::vector<PaneLook> all{
        {Pane::WiFi, "Wi-Fi", "wifi", Color::systemBlue(), true},
        {Pane::Bluetooth, "Bluetooth", "bluetooth", Color::systemBlue()},
        {Pane::Appearance, "Appearance", "circle.righthalf.filled", Color::systemIndigo()},
        {Pane::Sound, "Sound", "speaker.wave.3.fill", Color::systemPink(), true},
        {Pane::Display, "Display", "sun.max.fill", Color::systemOrange()},
        {Pane::Notifications, "Notifications", "bell.fill", Color::systemRed()},
        {Pane::Wallpaper, "Wallpaper", "photo.fill", Color::systemCyan(), true},
        {Pane::Bar, "Bar & Controls", "switch.2", Color::systemGray()},
        {Pane::LockScreen, "Lock Screen", "lock.fill", Color::systemPurple()},
        {Pane::Battery, "Battery", "bolt.fill", Color::systemGreen()},
        {Pane::Screenshots, "Screenshots", "camera.fill", Color::systemTeal()},
        {Pane::Shortcuts, "Keyboard Shortcuts", "keyboard.fill", Color::systemGray()},
        {Pane::About, "About", "laptopcomputer", Color::systemGray()}
    };
    return all;
}

const Wallpaper *SettingsState::wallpaper() const {
    const auto found = std::ranges::find(wallpapers, appearance.wallpaper, &Wallpaper::file);
    return found == wallpapers.end() ? nullptr : &*found;
}

bool isThere(Pane pane, const SettingsState &state) {
    return pane == Pane::WiFi        ? state.network.isPresent
           : pane == Pane::Bluetooth ? state.bluetooth.isPresent
           : pane == Pane::Battery   ? state.battery.isPresent
                                     : true;
}

std::string stateText(Pane pane, const SettingsState &state) {
    switch (pane) {
        case Pane::WiFi: {
            const auto joined = std::ranges::find(state.network.networks, true, &WiFiNetwork::isJoined);
            return !state.network.isOn                      ? "Off"
                   : joined != state.network.networks.end() ? valid(joined->name)
                                                            : "Not Connected";
        }
        case Pane::Bluetooth: {
            const auto &devices = state.bluetooth.devices;
            const auto device = std::ranges::find(devices, true, &BluetoothDevice::isConnected);
            return !state.bluetooth.isOn ? "Off" : device != devices.end() ? device->name : "On";
        }
        case Pane::Appearance:
            return !state.appearance.isDark ? "" : *state.appearance.isDark ? "Dark" : "Light";
        case Pane::Sound: {
            if (!state.audio.output) {
                return "";
            }
            const auto &output = *state.audio.output;
            return output.name + ", " + (output.muted ? "Muted" : percent(heardVolume(output)));
        }
        case Pane::Display:
            return state.brightness ? percent(*state.brightness) : "";
        case Pane::Notifications:
            return state.shell.quiet ? "Do Not Disturb" : "On";
        case Pane::Wallpaper:
            return state.wallpaper() ? state.wallpaper()->name : "";
        case Pane::LockScreen:
            return "After " + minutesText(state.shell.idleMinutes);
        case Pane::Battery:
            return percent(state.battery.level);
        case Pane::About:
            return state.computer.name;
        case Pane::Bar:
        case Pane::Screenshots:
        case Pane::Shortcuts:
            break;
    }
    return "";
}

std::vector<MenuSection>
paneSections(Pane pane, const SettingsState &state, const SettingsActions &actions, const PaneViews &views) {
    std::vector<MenuSection> sections;
    if (views.preview) {
        sections.push_back({.title = "", .rows = {viewRow("Preview", views.preview)}});
    }
    const auto add = [&](std::vector<MenuSection> more) {
        std::ranges::move(more, std::back_inserter(sections));
    };
    switch (pane) {
        case Pane::WiFi:
            add(networkMenu(state.network, actions.status, actions.openNetwork));
            break;
        case Pane::Bluetooth:
            add(bluetoothMenu(state.bluetooth, actions.status, actions.openDevice));
            break;
        case Pane::Appearance:
            if (state.appearance.isDark) {
                add({{.title = "", .rows = {viewRow("Light or Dark", views.choices)}}});
            }
            if (!state.appearance.accent.empty()) {
                add({{.title = "Accent Color", .rows = {viewRow("Accent Color", views.accents)}}});
            }
            break;
        case Pane::Sound: {
            auto sound = soundMenu(
                state.audio.outputs,
                state.bluetooth,
                {},
                actions.status.setOutput,
                [connect = actions.status.setConnected](const BluetoothDevice &device) {
                    connect(device.path, true);
                },
                views.slider
            );
            // The pane has its name already.
            sound.front().rows = {sliderRow("Output Volume", views.slider)};
            std::erase_if(sound, [](const MenuSection &each) { return each.rows.empty(); });
            add(std::move(sound));
            break;
        }
        case Pane::Display:
            add(
                {{.title = "",
                  .rows = {
                      switchRow("Night Shift", state.shell.isNightShift, actions.status.setNightShift),
                      idleRow(state, actions)
                  }}}
            );
            sections.back().rows.front().detail = "Warmer colors until it is turned off";
            if (state.brightness) {
                auto &rows = sections.back().rows;
                rows.insert(rows.begin(), sliderRow("Brightness", views.slider));
            }
            break;
        case Pane::Notifications:
            add(notificationSections(state, actions));
            break;
        case Pane::Wallpaper:
            add(
                {{.title = "Wallpapers", .rows = {viewRow("Wallpapers", views.choices)}},
                 {.title = "",
                  .rows = {
                      {.kind = Kind::Property,
                       .id = "folder",
                       .title = "Folder",
                       .value = wallpaperFolder().string()}
                  }}}
            );
            break;
        case Pane::Bar:
            add(barSections(state, actions));
            break;
        case Pane::LockScreen:
            add(
                {{.title = "", .rows = {idleRow(state, actions)}},
                 {.title = "", .rows = {buttonRow("Lock Now", [say = actions.say] { say("lock"); })}}}
            );
            break;
        case Pane::Battery:
            add(batteryMenu(state.battery, actions.status, actions.openHealth));
            add(
                {{.title = "",
                  .rows = {switchRow(
                      "Show the Percentage in the Bar",
                      state.appearance.showsBatteryLevel,
                      setter(actions, &Appearance::showsBatteryLevel)
                  )}}}
            );
            break;
        case Pane::Screenshots:
            add(captureSections(state, actions));
            break;
        case Pane::Shortcuts:
            add(shortcutSections(state, actions));
            break;
        case Pane::About: {
            auto page = computerPage(state.computer, {});
            page.front().rows = {
                {.kind = Kind::Property, .id = "name", .title = "Name", .value = state.computer.name}
            };
            add(std::move(page));
            break;
        }
    }
    return sections;
}

std::vector<SettingsHit>
findSettings(const std::string &text, const SettingsState &state, const SettingsActions &actions) {
    const auto folded = [](const std::string &words) {
        g_autofree char *plain = g_utf8_casefold(words.c_str(), -1);
        return std::string(plain);
    };
    const std::string wanted = folded(text);
    const auto has = [&](const std::string &words) {
        return folded(words).find(wanted) != std::string::npos;
    };
    std::vector<SettingsHit> hits;
    for (const PaneLook &look : allPanes()) {
        if (!isThere(look.pane, state)) {
            continue;
        }
        if (has(look.title)) {
            hits.push_back({.pane = look.pane, .title = look.title});
        }
        for (const MenuSection &section : paneSections(look.pane, state, actions)) {
            for (const MenuRow &row : section.rows) {
                if (row.title != look.title && !row.title.empty() && (has(row.title) || has(section.title))) {
                    hits.push_back({.pane = look.pane, .row = row.id, .title = row.title});
                }
            }
        }
    }
    return hits;
}

} // namespace dewmorph
