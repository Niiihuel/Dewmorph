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
        .detail = "It is not locked, nor does the computer sleep",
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
    MenuRow hides = switchRow(
        "Automatically Hide the Menu Bar",
        state.shell.hidesHeader,
        [change = actions.changeShell](bool isOn) {
            change([isOn](ShellSettings &shell) { shell.hidesHeader = isOn; });
        }
    );
    hides.detail = "It comes when the pointer gets to the top of the screen";
    return {
        {.title = "", .rows = {std::move(hides)}},
        std::move(clock),
        std::move(shown),
        {.title = "Control Center",
         .rows = {buttonRow("Edit Controls", [say = actions.say] { say("edit-controls"); })}}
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

MenuRow updateRow(const Update &update) {
    return {
        .kind = Kind::Property, .id = "update " + update.name, .title = update.name, .value = update.after
    };
}

std::string countText(size_t count) {
    return std::to_string(count) + (count == 1 ? " Update" : " Updates");
}

std::vector<MenuSection>
updateSections(const SettingsState &state, const SettingsActions &actions, const PaneViews &views) {
    const UpdatesState &updates = state.updates;
    const auto say = [&](const char *word) { return [say = actions.say, word] { say(word); }; };
    MenuSection now{.title = ""};
    const auto tell = [&](const char *id, std::string title, std::string detail) {
        now.rows.push_back(
            {.id = id, .title = std::move(title), .detail = std::move(detail), .isPlain = true}
        );
    };
    if (updates.isInstalling) {
        now.rows.push_back(sliderRow(updates.step, views.progress));
        now.rows.back().id = "progress";
        now.rows.back().detail = "This window can be closed";
    } else if (updates.needsRestart || updates.needsLogOut) {
        tell(
            "restart",
            "Almost Done",
            updates.needsRestart ? "The computer has to restart" : "Log out to use the new version"
        );
        now.rows.push_back(
            updates.needsRestart ? buttonRow("Restart", say("restart")) : buttonRow("Log Out", say("log-out"))
        );
    } else if (updates.isChecking) {
        tell("checking", "Looking for Updates…", "");
        now.rows.back().mark = MenuRow::Mark::Progress;
    }
    if (!updates.problem.empty()) {
        tell("problem", "It could not be done", updates.problem);
    }
    if (!updates.isInstalling && !updates.isChecking) {
        if (!updates.found.empty()) {
            // Without power in the middle, the computer may not start again.
            const bool hasPower =
                !state.battery.isPresent || state.battery.isPluggedIn || state.battery.level >= 0.3;
            tell(
                "found",
                countText(updates.found.size()) + " Available",
                !hasPower          ? "Plug in the computer to install them"
                : updates.size > 0 ? downloadText(updates.size)
                                   : ""
            );
            now.rows.push_back(buttonRow("Update Now", actions.installUpdates));
            now.rows.back().isEnabled = hasPower;
        } else if (updates.wasChecked) {
            tell("found", "The Computer Is Up to Date", state.computer.system);
        }
        now.rows.push_back(buttonRow("Check Now", actions.checkUpdates));
    }
    std::vector<MenuSection> sections{std::move(now)};
    if (!updates.found.empty() && !updates.isInstalling) {
        MenuSection found{.title = "Updates"};
        for (const Update &each : updates.found) {
            if (each.name.starts_with("dewmorph")) {
                found.rows.push_back(updateRow(each));
            }
        }
        found.rows.push_back(
            {.id = "all",
             .title = "Show All",
             .value = std::to_string(updates.found.size()),
             .isPlain = true,
             .isPage = true,
             .action = actions.openUpdates}
        );
        sections.push_back(std::move(found));
    }
    sections.push_back(
        {.title = "Automatic",
         .rows = {switchRow(
             "Check for Updates", state.shell.checksUpdates, [change = actions.changeShell](bool isOn) {
                 change([isOn](ShellSettings &shell) { shell.checksUpdates = isOn; });
             }
         )}}
    );
    sections.back().rows.back().detail = "Once a day. They are only installed when it is asked for";
    return sections;
}

// One of these with its own menu. What the user has may be none of them.
template <class Value>
MenuRow choiceRow(
    std::string title,
    const std::vector<std::pair<std::string, Value>> &choices,
    const std::string &shown,
    std::function<void(const Value &)> choose
) {
    MenuRow row{.kind = Kind::PopUp, .id = title, .title = std::move(title), .value = shown};
    std::vector<Value> values;
    for (const auto &[name, value] : choices) {
        row.options.push_back(name);
        values.push_back(value);
    }
    row.choose = [values = std::move(values), choose = std::move(choose)](size_t option) {
        choose(values.at(option));
    };
    return row;
}

template <class Value>
std::string
nameOf(const std::vector<std::pair<std::string, Value>> &choices, const Value &value, std::string other) {
    const auto found = std::ranges::find(choices, value, &std::pair<std::string, Value>::second);
    return found == choices.end() ? std::move(other) : found->first;
}

std::string layoutId(const KeyboardLayout &layout) {
    return "layout " + layout.name + " " + layout.variant;
}

MenuRow problemRow(const std::string &problem) {
    return {.id = "problem", .title = "It could not be done", .detail = problem, .isPlain = true};
}

const std::vector<std::string> changingKinds{"grp:"};
// Each of them says what the key does.
const std::vector<std::string> capsKinds{"caps:", "ctrl:nocaps"};

std::vector<MenuSection> keyboardSections(const SettingsState &state, const SettingsActions &actions) {
    if (!state.keyboard) {
        return {};
    }
    const Keyboard &keyboard = *state.keyboard;
    MenuSection layouts{.title = "Layouts"};
    const bool hasSeveral = keyboard.layouts.size() > 1;
    for (const KeyboardLayout &each : keyboard.layouts) {
        layouts.rows.push_back(
            {.id = layoutId(each),
             .title = layoutTitle(state.layoutNames, each),
             .value = hasSeveral && each == keyboard.layouts.front() ? "First" : "",
             .isPlain = true,
             .isPage = hasSeveral}
        );
        if (hasSeveral) {
            layouts.rows.back().action = [open = actions.openLayout, each] { open(each); };
        }
    }
    if (keyboard.layouts.size() < Keyboard::mostLayouts) {
        layouts.rows.push_back(buttonRow("Add a Layout", [open = actions.openLayouts] { open(""); }));
    }
    const auto optionRow = [&](const char *title,
                               const std::vector<std::string> &kinds,
                               const std::vector<std::pair<std::string, std::string>> &choices) {
        const std::string now = keyboard.option(kinds);
        return choiceRow<std::string>(
            title,
            choices,
            nameOf(choices, now, now),
            [change = actions.changeKeyboard, kinds](const auto &option) {
                change([&](Keyboard &edited) { edited.setOption(kinds, option); });
            }
        );
    };
    if (hasSeveral) {
        layouts.rows.push_back(optionRow(
            "Go to the Next One With",
            changingKinds,
            {{"Alt + Shift", "grp:alt_shift_toggle"},
             {"Ctrl + Shift", "grp:ctrl_shift_toggle"},
             {"Ctrl + Space", "grp:ctrl_space_toggle"},
             {"Caps Lock", "grp:caps_toggle"},
             {"None", ""}}
        ));
    }
    const auto numberRow = [&](const char *title,
                               int Keyboard::*field,
                               const std::vector<std::pair<std::string, int>> &choices,
                               const char *unit) {
        const int now = keyboard.*field;
        return choiceRow<int>(
            title,
            choices,
            nameOf(choices, now, std::to_string(now) + unit),
            [change = actions.changeKeyboard, field](int value) {
                change([&](Keyboard &edited) { edited.*field = value; });
            }
        );
    };
    MenuSection keys{
        .title = "Keys",
        .rows = {
            numberRow(
                "Key Repeat Rate",
                &Keyboard::rate,
                {{"Slow", 12}, {"Normal", 25}, {"Fast", 40}, {"Very Fast", 60}, {"Off", 0}},
                " a second"
            ),
            numberRow(
                "Delay Until Repeat",
                &Keyboard::delay,
                {{"Long", 900}, {"Normal", 600}, {"Short", 350}, {"Very Short", 200}},
                " ms"
            ),
            optionRow(
                "Caps Lock Key",
                capsKinds,
                {{"Caps Lock", ""},
                 {"Escape", "caps:escape"},
                 {"Control", "ctrl:nocaps"},
                 {"Super", "caps:super"},
                 {"No Action", "caps:none"}}
            )
        }
    };
    if (!state.keyboardProblem.empty()) {
        layouts.rows.push_back(problemRow(state.keyboardProblem));
    }
    return {std::move(layouts), std::move(keys)};
}

std::vector<MenuSection> defaultSections(const SettingsState &state, const SettingsActions &actions) {
    MenuSection all{.title = "Open With"};
    for (const DefaultProgram &each : state.defaultPrograms) {
        all.rows.push_back(
            {.kind = Kind::PopUp,
             .id = "default " + each.title,
             .title = each.title,
             .value = each.chosen.empty() ? "None" : each.chosen,
             .options = each.names,
             .choose = [set = actions.setDefaultProgram, title = each.title, ids = each.ids](size_t option) {
                 set(title, ids.at(option));
             }}
        );
        all.rows.back().image = each.icon;
    }
    return {std::move(all)};
}

std::vector<MenuSection> loginSections(const SettingsState &state, const SettingsActions &actions) {
    MenuSection all{.title = "Open When You Log In"};
    for (const LoginItem &each : state.loginItems) {
        all.rows.push_back(switchRow(
            each.name, each.isOn, [set = actions.setLoginItem, id = each.id](bool isOn) { set(id, isOn); }
        ));
        all.rows.back().id = "login " + each.id;
        all.rows.back().image = each.icon;
    }
    all.rows.push_back(buttonRow("Add an Application", actions.openApplications));
    return {std::move(all)};
}

std::string stateOf(const Tunnel &tunnel) {
    return tunnel.isChanging  ? tunnel.isOn ? "Disconnecting…" : "Connecting…"
           : tunnel.hasFailed ? "Could not connect"
                              : "";
}

std::vector<MenuSection> connectionSections(const SettingsState &state, const SettingsActions &actions) {
    std::vector<MenuSection> sections;
    for (const WiredLink &link : state.network.wired) {
        // One is enough to tell what it is.
        MenuSection wired{
            .title = state.network.wired.size() > 1 ? "Ethernet (" + link.name + ")" : "Ethernet"
        };
        MenuRow row = switchRow(
            "Connected",
            link.isConnected || link.isConnecting,
            [set = actions.setWired, name = link.name](bool isOn) { set(name, isOn); }
        );
        row.id = "wired " + link.name;
        row.detail = !link.isPlugged ? "There is no cable" : link.isConnecting ? "Connecting…" : "";
        row.isEnabled = link.isPlugged;
        wired.rows.push_back(std::move(row));
        for (const auto &[title, value] :
             {std::pair("IP Address", link.address),
              std::pair("Router", link.router),
              std::pair("Speed", link.speed)}) {
            if (!value.empty()) {
                wired.rows.push_back(
                    {.kind = Kind::Property, .id = link.name + " " + title, .title = title, .value = value}
                );
            }
        }
        sections.push_back(std::move(wired));
    }
    MenuSection tunnels{.title = "VPN"};
    for (const Tunnel &tunnel : state.network.tunnels) {
        const auto open = [open = actions.openTunnel, path = tunnel.path] { open(path); };
        MenuRow row = switchRow(
            valid(tunnel.name),
            tunnel.isOn != tunnel.isChanging,
            [set = actions.setTunnel, path = tunnel.path](bool isOn) { set(path, isOn); }
        );
        if (tunnel.needsUser || tunnel.needsPassword) {
            // It asks who the user is before.
            row = {.title = row.title, .isPlain = true, .isPage = true, .action = open};
        } else {
            row.details = open;
        }
        row.id = "tunnel " + tunnel.path;
        row.detail = stateOf(tunnel);
        tunnels.rows.push_back(std::move(row));
    }
    tunnels.rows.push_back(buttonRow("Add From a File", actions.addTunnel));
    if (!state.tunnelProblem.empty()) {
        tunnels.rows.push_back(problemRow(state.tunnelProblem));
    }
    sections.push_back(std::move(tunnels));
    return sections;
}

MenuSection backSection(std::string title, std::function<void()> back) {
    return {
        .title = "",
        .rows = {{.kind = Kind::Back, .id = "back", .title = std::move(title), .action = std::move(back)}}
    };
}

} // namespace

std::vector<MenuSection> layoutPage(
    const SettingsState &state,
    const KeyboardLayout &layout,
    const SettingsActions &actions,
    std::function<void()> back
) {
    if (!state.keyboard || state.keyboard->layouts.size() < 2 ||
        std::ranges::find(state.keyboard->layouts, layout) == state.keyboard->layouts.end()) {
        return {};
    }
    const auto change = [&](const auto &edit) {
        return [change = actions.changeKeyboard, edit, layout, back] {
            back();
            change([&](Keyboard &edited) {
                std::erase(edited.layouts, layout);
                edit(edited);
            });
        };
    };
    MenuSection what{.title = " "};
    if (layout != state.keyboard->layouts.front()) {
        what.rows.push_back(buttonRow("Use It First", change([layout](Keyboard &edited) {
                                          edited.layouts.insert(edited.layouts.begin(), layout);
                                      })));
    }
    what.rows.push_back(buttonRow("Remove", change([](Keyboard &) {})));
    return {backSection(layoutTitle(state.layoutNames, layout), back), std::move(what)};
}

std::vector<MenuSection> layoutsPage(
    const SettingsState &state,
    const std::string &language,
    const SettingsActions &actions,
    std::function<void()> back
) {
    if (!state.keyboard) {
        return {};
    }
    std::map<std::string, size_t> counts;
    for (const LayoutName &each : state.layoutNames) {
        ++counts[each.layout.name];
    }
    MenuSection all{.title = " "};
    for (const LayoutName &each : state.layoutNames) {
        const auto &[name, variant] = each.layout;
        if (language.empty() ? !variant.empty() : name != language) {
            continue;
        }
        const bool isPage = language.empty() && counts[name] > 1;
        const bool isThere =
            std::ranges::find(state.keyboard->layouts, each.layout) != state.keyboard->layouts.end();
        MenuRow row{.id = layoutId(each.layout), .title = each.title, .isPlain = true, .isPage = isPage};
        if (isPage) {
            row.action = [open = actions.openLayouts, name] { open(name); };
        } else {
            row.mark = isThere ? MenuRow::Mark::Check : MenuRow::Mark::None;
            row.isEnabled = !isThere;
            row.action = [change = actions.changeKeyboard, layout = each.layout, back] {
                back();
                change([&](Keyboard &edited) {
                    edited.layouts.push_back(layout);
                    // There has to be a way to it.
                    if (edited.option(changingKinds).empty()) {
                        edited.setOption(changingKinds, "grp:alt_shift_toggle");
                    }
                });
            };
        }
        all.rows.push_back(std::move(row));
    }
    return {
        backSection(language.empty() ? "Add a Layout" : layoutTitle(state.layoutNames, {language}), back),
        std::move(all)
    };
}

std::vector<MenuSection> applicationsPage(
    const std::vector<Application> &all, const SettingsActions &actions, std::function<void()> back
) {
    MenuSection list{.title = " "};
    for (const Application &each : all) {
        list.rows.push_back(
            {.id = "application " + each.id,
             .title = each.name,
             .isPlain = true,
             .action = [add = actions.addLoginItem, id = each.id, back] {
                 back();
                 add(id);
             }}
        );
        list.rows.back().image = each.icon;
    }
    if (all.empty()) {
        list.rows.push_back(
            {.id = "none", .title = "Looking for Them…", .isPlain = true, .mark = MenuRow::Mark::Progress}
        );
    }
    return {backSection("Add an Application", back), std::move(list)};
}

namespace {

std::string sizeText(uint64_t bytes) {
    g_autofree char *text = g_format_size(bytes);
    return text;
}

// As in the launcher.
constexpr const char *withoutIcon = "square.grid.2x2.fill";

const Package *packageOf(const PackagesState &state, const std::string &name) {
    for (const auto *all : {&state.installed, &state.found}) {
        if (const auto found = std::ranges::find(*all, name, &Package::name); found != all->end()) {
            return &*found;
        }
    }
    return nullptr;
}

// As "a, b and 3 more".
std::string someOf(const std::vector<std::string> &names) {
    constexpr size_t most = 4;
    std::string text;
    for (size_t index = 0; index < std::min(names.size(), most); ++index) {
        text += (index ? ", " : "") + names[index];
    }
    return names.size() > most ? text + " and " + std::to_string(names.size() - most) + " more" : text;
}

MenuRow packageRow(const PackagesState &state, const Package &package, const SettingsActions &actions) {
    const bool isChanging = state.changing == package.name;
    return {
        .id = "package " + package.name,
        .title = package.application.name,
        .detail = package.isInstalled ? "" : package.summary,
        .value = isChanging         ? package.isInstalled ? "Uninstalling…" : "Installing…"
                 : package.size > 0 ? sizeText(package.size)
                                    : "",
        .icon = package.application.icon ? "" : withoutIcon,
        .image = package.application.icon,
        .isPlain = true,
        .isPage = true,
        .action = [open = actions.openPackage, package] { open(package); }
    };
}

std::vector<MenuSection>
packageSections(const PackagesState &state, const SettingsActions &actions, const PaneViews &views) {
    std::vector<MenuSection> sections;
    if (views.search) {
        sections.push_back({.title = "", .rows = {viewRow("Search", views.search)}});
    }
    if (!state.isRead) {
        sections.push_back(
            {.title = " ",
             .rows = {
                 {.id = "none",
                  .title = "Looking for Them…",
                  .isPlain = true,
                  .mark = MenuRow::Mark::Progress}
             }}
        );
        return sections;
    }
    std::vector<Application> names;
    std::ranges::transform(state.installed, std::back_inserter(names), &Package::application);
    MenuSection installed{.title = "Installed"};
    for (const size_t index : findApplications(names, state.wanted, std::nullopt)) {
        installed.rows.push_back(packageRow(state, state.installed[index], actions));
    }
    MenuSection found{.title = "Can Be Installed"};
    for (const Package &each : state.found) {
        found.rows.push_back(packageRow(state, each, actions));
    }
    if (!state.wanted.empty() && !state.hasCatalog) {
        found.rows.push_back(
            {.id = "catalog",
             .title = "There Is No List of Them",
             .detail = "It comes with the package archlinux-appstream-data",
             .isPlain = true}
        );
    } else if (installed.rows.empty() && found.rows.empty()) {
        installed = {
            .title = " ",
            .rows = {{.id = "nothing", .title = "No Results", .isPlain = true, .isEnabled = false}}
        };
    }
    for (MenuSection *each : {&installed, &found}) {
        if (!each->rows.empty()) {
            sections.push_back(std::move(*each));
        }
    }
    return sections;
}

} // namespace

std::vector<MenuSection> packagePage(
    const PackagesState &state,
    const std::string &name,
    const SettingsActions &actions,
    std::function<void()> back,
    std::function<void()> remove
) {
    const Package *package = packageOf(state, name);
    if (!package) {
        return {};
    }
    MenuSection what{.title = ""};
    const auto tell = [&](const char *title, const std::string &value) {
        if (!value.empty()) {
            what.rows.push_back({.kind = Kind::Property, .id = title, .title = title, .value = value});
        }
    };
    what.rows.push_back(
        {.id = "summary",
         .title = package->application.name,
         .detail = package->summary,
         .icon = package->application.icon ? "" : withoutIcon,
         .image = package->application.icon,
         .isPlain = true}
    );
    const PackageChange *change = state.asked == name && state.change ? &*state.change : nullptr;
    tell("Version", package->version);
    if (package->isInstalled) {
        tell("Size", package->size > 0 ? sizeText(package->size) : "");
    } else if (change && change->problem.empty()) {
        tell("Download", change->size > 0 ? sizeText(change->size) : "None");
        tell("With It", someOf(change->others));
    }
    tell("From", package->source == Package::Source::System ? "Packages of the System" : "Flatpak");
    MenuSection can{.title = " "};
    if (state.changing == name) {
        can.rows.push_back(
            {.id = "changing",
             .title = package->isInstalled ? "Uninstalling…" : "Installing…",
             .detail = state.step.empty() ? "This window can be closed" : state.step,
             .isPlain = true,
             .mark = MenuRow::Mark::Progress}
        );
        return {backSection(package->application.name, std::move(back)), std::move(what), std::move(can)};
    }
    if (state.refused == name) {
        can.rows.push_back(problemRow(state.problem));
    }
    if (package->isInstalled) {
        can.rows.push_back(buttonRow("Open", [open = actions.openApplication, id = package->application.id] {
            open(id);
        }));
    }
    if (change && !change->neededBy.empty()) {
        can.rows.push_back(
            {.id = "needed",
             .title = "It Cannot Be Uninstalled",
             .detail = "Needed by " + someOf(change->neededBy),
             .isPlain = true}
        );
    } else if (change && !change->problem.empty()) {
        can.rows.push_back(problemRow(change->problem));
    } else {
        can.rows.push_back(
            package->isInstalled
                ? buttonRow("Uninstall", std::move(remove))
                : buttonRow("Install", [install = actions.changePackage, one = *package] { install(one); })
        );
        // Not before what it does is known, and one at a time.
        can.rows.back().isEnabled = change && state.changing.empty();
    }
    return {backSection(package->application.name, std::move(back)), std::move(what), std::move(can)};
}

std::vector<MenuSection> removingPage(
    const PackagesState &state,
    const std::string &name,
    const SettingsActions &actions,
    std::function<void()> back
) {
    const Package *package = packageOf(state, name);
    if (!package || !package->isInstalled || !state.change || state.asked != name) {
        return {};
    }
    std::string warning = sizeText(state.change->size) + " will be free, and your files stay.";
    if (!package->others.empty()) {
        warning += " These applications go with it: " + someOf(package->others) + ".";
    }
    if (!state.change->others.empty()) {
        warning += " So does what nothing else uses: " + someOf(state.change->others) + ".";
    }
    return confirmationPage(
        "Uninstall “" + package->application.name + "”?",
        std::move(warning),
        "Uninstall",
        [remove = actions.changePackage, one = *package, back] {
            back();
            remove(one);
        },
        back
    );
}

std::vector<MenuSection> tunnelPage(
    const Tunnel &tunnel,
    const SettingsActions &actions,
    std::function<void()> back,
    std::function<void()> remove
) {
    MenuSection what{.title = stateOf(tunnel).empty() ? " " : stateOf(tunnel)};
    const auto ask = [&](const char *title, const char *button, bool isReadable, const auto &set) {
        const auto enter = [set, path = tunnel.path](const std::string &text) { set(path, text); };
        what.rows.push_back(
            {.kind = Kind::Password, .id = title, .title = title, .isReadable = isReadable, .enter = enter}
        );
        what.rows.push_back({.kind = Kind::Button, .id = button, .title = button, .enter = enter});
    };
    const bool isAsked = !tunnel.isOn && !tunnel.isChanging;
    if (isAsked && tunnel.needsUser) {
        ask("User Name", "Continue", true, actions.setTunnelUser);
    } else if (isAsked && (tunnel.needsPassword || (tunnel.hasPassword && tunnel.hasFailed))) {
        ask("Password", "Connect", false, actions.setTunnelPassword);
    } else {
        const bool isOn = tunnel.isOn || tunnel.isChanging;
        what.rows.push_back(
            buttonRow(isOn ? "Disconnect" : "Connect", [set = actions.setTunnel, path = tunnel.path, isOn] {
                set(path, !isOn);
            })
        );
    }
    return {
        backSection(valid(tunnel.name), std::move(back)),
        std::move(what),
        {.title = "",
         .rows = {
             {.kind = Kind::Property, .id = "kind", .title = "Type", .value = tunnel.kind},
             buttonRow("Remove This VPN", std::move(remove))
         }}
    };
}

std::vector<MenuSection>
removingPage(const Tunnel &tunnel, const SettingsActions &actions, std::function<void()> back) {
    return confirmationPage(
        "Remove “" + valid(tunnel.name) + "”?",
        "Its settings and its password will be lost, and the file that it came from stays.",
        "Remove",
        [remove = actions.removeTunnel, path = tunnel.path] { remove(path); },
        std::move(back)
    );
}

std::vector<MenuSection> updatesPage(const std::vector<Update> &updates, std::function<void()> back) {
    if (updates.empty()) {
        return {};
    }
    MenuSection all{.title = " "};
    std::ranges::transform(updates, std::back_inserter(all.rows), updateRow);
    return {
        {.title = "",
         .rows =
             {{.kind = Kind::Back,
               .id = "back",
               .title = countText(updates.size()),
               .action = std::move(back)}}},
        std::move(all)
    };
}

const std::vector<PaneLook> &allPanes() {
    static const std::vector<PaneLook> all{
        {Pane::WiFi, "Wi-Fi", "wifi", Color::systemBlue(), true},
        {Pane::Bluetooth, "Bluetooth", "bluetooth", Color::systemBlue()},
        {Pane::Network, "Network", "globe", Color::systemBlue()},
        {Pane::Appearance, "Appearance", "circle.righthalf.filled", Color::systemIndigo()},
        {Pane::Sound, "Sound", "speaker.wave.3.fill", Color::systemPink(), true},
        {Pane::Display, "Display", "sun.max.fill", Color::systemOrange()},
        {Pane::Notifications, "Notifications", "bell.fill", Color::systemRed()},
        {Pane::Wallpaper, "Wallpaper", "photo.fill", Color::systemCyan(), true},
        {Pane::Bar, "Bar & Controls", "switch.2", Color::systemGray()},
        {Pane::LockScreen, "Lock Screen", "lock.fill", Color::systemPurple()},
        {Pane::Battery, "Battery", "bolt.fill", Color::systemGreen()},
        {Pane::Screenshots, "Screenshots", "camera.fill", Color::systemTeal()},
        {Pane::Keyboard, "Keyboard", "keyboard.fill", Color::systemGray()},
        {Pane::Shortcuts, "Keyboard Shortcuts", "button.horizontal", Color::systemGray()},
        {Pane::Applications, "Applications", "archivebox.fill", Color::systemBlue()},
        {Pane::DefaultPrograms, "Default Apps", "square.grid.2x2.fill", Color::systemBlue()},
        {Pane::LoginItems, "Login Items", "list.bullet", Color::systemGray()},
        {Pane::Updates, "Software Update", "gear", Color::systemGray()},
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
           : pane == Pane::Network   ? state.network.isManaged
           : pane == Pane::Keyboard  ? state.keyboard.has_value()
           : pane == Pane::Battery   ? state.battery.isPresent
           : pane == Pane::Updates   ? state.updates.isPresent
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
        case Pane::Network: {
            const auto &[isManaged, wired, tunnels, isPresent, isOn, networks] = state.network;
            const auto tunnel = std::ranges::find(tunnels, true, &Tunnel::isOn);
            return tunnel != tunnels.end() ? valid(tunnel->name)
                   : std::ranges::find(wired, true, &WiredLink::isConnected) != wired.end() ? "Ethernet"
                                                                                            : "";
        }
        case Pane::Appearance:
            return !state.appearance.isDark   ? ""
                   : state.shell.isAutomatic  ? "Auto"
                   : *state.appearance.isDark ? "Dark"
                                              : "Light";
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
        case Pane::Battery:
            return percent(state.battery.level);
        case Pane::Updates:
            return state.updates.isInstalling     ? "Installing…"
                   : state.updates.needsRestart   ? "Restart to Finish"
                   : !state.updates.found.empty() ? std::to_string(state.updates.found.size()) + " Available"
                   : state.updates.wasChecked     ? "Up to Date"
                                                  : "";
        case Pane::Keyboard:
            return state.keyboard && !state.keyboard->layouts.empty()
                       ? layoutTitle(state.layoutNames, state.keyboard->layouts.front())
                       : "";
        case Pane::About:
            return state.computer.name;
        case Pane::Applications:
            return !state.packages.changing.empty() ? "Working…"
                   : state.packages.isRead ? std::to_string(state.packages.installed.size()) + " Installed"
                                           : "";
        case Pane::Bar:
        case Pane::LockScreen:
        case Pane::Screenshots:
        case Pane::Shortcuts:
        case Pane::DefaultPrograms:
        case Pane::LoginItems:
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
            if (state.screen) {
                constexpr const char *title = "Larger Text or More Space";
                MenuSection sizes{.title = title, .rows = {viewRow(title, views.sizes)}};
                if (!state.screenProblem.empty()) {
                    sizes.rows.push_back(problemRow(state.screenProblem));
                }
                add({std::move(sizes)});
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
        case Pane::Network:
            add(connectionSections(state, actions));
            break;
        case Pane::Keyboard:
            add(keyboardSections(state, actions));
            break;
        case Pane::Applications:
            add(packageSections(state.packages, actions, views));
            break;
        case Pane::DefaultPrograms:
            add(defaultSections(state, actions));
            break;
        case Pane::LoginItems:
            add(loginSections(state, actions));
            break;
        case Pane::Updates:
            add(updateSections(state, actions, views));
            break;
        case Pane::About: {
            auto page = computerPage(state.computer, {});
            page.front().rows = {
                {.kind = Kind::Property, .id = "name", .title = "Name", .value = state.computer.name}
            };
            add(std::move(page));
            add({{.title = " ", .rows = {buttonRow("Show the Welcome", actions.openWelcome)}}});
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
