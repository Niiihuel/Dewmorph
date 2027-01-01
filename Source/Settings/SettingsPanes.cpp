//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/SettingsPanes.h"
#include "Language/Language.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Updates/NotesView.h"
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
    return std::to_string(minutes) + (minutes == 1 ? tr(" Minute") : tr(" Minutes"));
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
        .title = tr("Turn Off the Screen After"),
        .detail = tr("It is not locked, nor does the computer sleep"),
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
        .title = tr("Clock"),
        .rows = {
            switchRow(tr("24-Hour Time"), now.uses24HourClock, setter(actions, &Appearance::uses24HourClock)),
            switchRow(tr("Show the Date"), now.showsDate, setter(actions, &Appearance::showsDate)),
            switchRow(tr("Show the Seconds"), now.showsSeconds, setter(actions, &Appearance::showsSeconds))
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
    MenuSection shown{.title = tr("Icons")};
    const auto header = wholeHeader(state.shell.layout.header);
    for (const Icon &icon : icons) {
        const auto place = std::ranges::find(header, icon.name, &HeaderPlace::name);
        MenuRow row = switchRow(
            tr(icon.title),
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
            tr("Show the Battery Percentage"),
            now.showsBatteryLevel,
            setter(actions, &Appearance::showsBatteryLevel)
        ));
        clock.title = tr("Clock and Battery");
    }
    MenuRow hides = switchRow(
        tr("Automatically Hide the Menu Bar"),
        state.shell.hidesHeader,
        [change = actions.changeShell](bool isOn) {
            change([isOn](ShellSettings &shell) { shell.hidesHeader = isOn; });
        }
    );
    hides.detail = tr("It comes when the pointer gets to the top of the screen");
    return {
        {.title = "", .rows = {std::move(hides)}},
        std::move(clock),
        std::move(shown),
        {.title = tr("Control Center"),
         .rows = {buttonRow(tr("Edit Controls"), [say = actions.say] { say("edit-controls"); })}}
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
        if (each.title != tr("Options")) {
            places.rows.push_back(popUpRow(each));
            continue;
        }
        for (const MenuRow &row : each.rows) {
            more.rows.push_back(switchRow(row.title, !row.hidesIcon, [act = row.action](bool) { act(); }));
        }
    }
    for (const MenuSection &each : captureMenu(videos, state.audio.inputs, choose, chooseFolder)) {
        if (each.title == tr("Microphone")) {
            places.rows.push_back(popUpRow(each));
            places.rows.back().detail = tr("For the videos of the screen");
        }
    }
    return {std::move(places), std::move(more)};
}

std::vector<MenuSection> notificationSections(const SettingsState &state, const SettingsActions &actions) {
    auto sections = focusMenu(state.shell.quiet, morphglass::currentCalendarDate(), actions.status);
    if (state.programs.empty()) {
        return sections;
    }
    sections.push_back({.title = tr("Show the Notifications of")});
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
        row.detail = row.isOn ? "" : tr("Only in the notification center");
        row.image = program.icon;
        sections.back().rows.push_back(std::move(row));
    }
    return sections;
}

std::vector<MenuSection> shortcutSections(const SettingsState &state, const SettingsActions &actions) {
    MenuSection keys{.title = tr("Press one to type other keys for it")};
    for (const auto &[word, title] :
         {std::pair("search", tr("Search")),
          std::pair("applications", tr("Applications")),
          std::pair("clipboard", tr("Clipboard")),
          std::pair("keys", tr("Keybinds")),
          std::pair("wallpapers", tr("Wallpapers")),
          std::pair("notifications", tr("Notification Center")),
          std::pair("controls", tr("Control Center")),
          std::pair("settings", tr("System Settings")),
          std::pair("activity", tr("Activity")),
          std::pair("menu", tr("Menus of the Header")),
          std::pair("timer", tr("Timer")),
          std::pair("shelf", tr("Shelf of the Island")),
          std::pair("screenshot-screen", tr("Screenshot of the Screen")),
          std::pair("screenshot-part", tr("Screenshot of a Part")),
          std::pair("screenshot", tr("Screenshot Options")),
          std::pair("lock", tr("Lock Screen"))}) {
        const auto found = state.shortcuts.find(word);
        const bool isTyped = state.typed == word;
        keys.rows.push_back(
            {.id = word,
             .title = title,
             .detail = isTyped ? tr("Escape leaves it as it was, and Backspace without any")
                       : state.refused.first == word ? state.refused.second
                                                     : "",
             .value = isTyped                          ? tr("Type the Keys…")
                      : found == state.shortcuts.end() ? tr("None")
                                                       : found->second,
             .action = [type = actions.typeShortcut, word] { type(word); }}
        );
    }
    return {std::move(keys)};
}

// As in the launcher.
constexpr const char *withoutIcon = "square.grid.2x2.fill";
constexpr const char *ownPackage = "dewmorph";
constexpr const char *ownRepository = "Niiihuel/Dewmorph";
constexpr const char *ownIcon = "drop.halffull";

// It comes in several packages, which are always of one version. The compositor that is packed with it is
// not.
bool isOwn(const Update &update) {
    return update.name.starts_with(ownPackage) &&
           (update.website.empty() || repositoryOf(update.website) == ownRepository);
}

// The application that an update is of, or null.
const Package *applicationOf(const SettingsState &state, const Update &update) {
    const auto &all = state.packages.installed;
    const auto found = std::ranges::find_if(all, [&](const Package &each) {
        return each.source == Package::Source::System && each.name == update.name;
    });
    return found == all.end() ? nullptr : &*found;
}

// One that is pressed to know what it brings.
MenuRow updateRow(const SettingsState &state, const Update &update, const SettingsActions &actions) {
    MenuRow row{
        .id = "update " + update.name,
        .title = update.name,
        .detail = update.summary,
        .isPlain = true,
        .isPage = true,
        .action = [open = actions.openUpdate, name = update.name] { open(name); }
    };
    if (isOwn(update)) {
        row.title = "Dewmorph";
        row.detail = tr("See what is new");
        row.value = update.after;
        row.icon = ownIcon;
    } else if (const Package *application = applicationOf(state, update)) {
        row.title = application->application.name;
        row.image = application->application.icon;
        row.icon = row.image ? "" : withoutIcon;
    }
    return row;
}

std::string countText(size_t count) {
    return std::to_string(count) + (count == 1 ? tr(" Update") : tr(" Updates"));
}

std::vector<MenuSection>
updateSections(const SettingsState &state, const SettingsActions &actions, const PaneViews &views) {
    const UpdatesState &updates = state.updates;
    const auto say = [&](const char *word) { return [say = actions.say, word] { say(word); }; };
    std::vector<MenuSection> sections;
    const auto add = [&](std::string title, std::vector<MenuRow> rows) {
        if (!rows.empty()) {
            sections.push_back({.title = std::move(title), .rows = std::move(rows)});
        }
    };
    const auto tell = [](const char *id, std::string title, std::string detail) {
        return MenuRow{.id = id, .title = std::move(title), .detail = std::move(detail), .isPlain = true};
    };
    if (!updates.isInstalling && (updates.needsRestart || updates.needsLogOut)) {
        // What is open is lost with either.
        const std::string warning = tr(" Save your work first: the programs will close.");
        add("",
            {tell(
                 "restart",
                 tr("Almost Done"),
                 (updates.needsRestart ? tr("The computer has to restart.")
                                       : tr("Log out to use the new version.")) +
                     warning
             ),
             updates.needsRestart ? buttonRow(tr("Restart"), say("restart"))
                                  : buttonRow(tr("Log Out"), say("log-out"))});
    }
    std::vector<MenuRow> now;
    if (updates.isInstalling) {
        now.push_back(sliderRow(updates.step, views.progress));
        now.back().id = "progress";
        now.back().detail = tr("This window can be closed");
    } else if (updates.isChecking) {
        now.push_back(tell("checking", tr("Looking for Updates…"), ""));
        now.back().mark = MenuRow::Mark::Progress;
    }
    if (!updates.problem.empty()) {
        now.push_back(tell("problem", tr("It could not be done"), updates.problem));
    }
    const bool isStill = !updates.isInstalling && !updates.isChecking;
    if (isStill && !updates.found.empty()) {
        // Without power in the middle, the computer may not start again.
        const bool hasPower =
            !state.battery.isPresent || state.battery.isPluggedIn || state.battery.level >= 0.3;
        now.push_back(tell(
            "found",
            countText(updates.found.size()) + tr(" Available"),
            !hasPower          ? tr("Plug in the computer to install them")
            : updates.size > 0 ? downloadText(updates.size)
                               : ""
        ));
        now.push_back(buttonRow(tr("Update Now"), actions.installUpdates));
        now.back().isEnabled = hasPower;
    } else if (isStill && updates.wasChecked) {
        now.push_back(tell("found", tr("The Computer Is Up to Date"), state.computer.system));
        now.back().icon = "checkmark";
    }
    add("", std::move(now));
    if (!updates.isInstalling) {
        std::vector<MenuRow> own;
        std::vector<MenuRow> applications;
        size_t others = 0;
        for (const Update &each : updates.found) {
            if (isOwn(each)) {
                if (own.empty()) {
                    own.push_back(updateRow(state, each, actions));
                }
            } else if (applicationOf(state, each)) {
                applications.push_back(updateRow(state, each, actions));
            } else {
                ++others;
            }
        }
        if (own.empty() && !updates.own.after.empty()) {
            own.push_back(updateRow(state, updates.own, actions));
        }
        add(tr("Desktop"), std::move(own));
        add(tr("Applications"), std::move(applications));
        if (others > 0) {
            add(tr("System"),
                {{.id = "all",
                  .title = tr("System Components"),
                  .detail = tr("What the computer and the applications need to work"),
                  .value = std::to_string(others),
                  .isPlain = true,
                  .isPage = true,
                  .action = actions.openUpdates}});
        }
    }
    MenuRow daily = switchRow(
        tr("Check for Updates"), state.shell.checksUpdates, [change = actions.changeShell](bool isOn) {
            change([isOn](ShellSettings &shell) { shell.checksUpdates = isOn; });
        }
    );
    daily.detail = tr("Once a day. They are only installed when it is asked for");
    add(tr("Automatic"), {std::move(daily)});
    if (isStill) {
        sections.back().rows.push_back(buttonRow(tr("Check Now"), actions.checkUpdates));
    }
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
    return {.id = "problem", .title = tr("It could not be done"), .detail = problem, .isPlain = true};
}

const std::vector<std::string> changingKinds{"grp:"};
// Each of them says what the key does.
const std::vector<std::string> capsKinds{"caps:", "ctrl:nocaps"};

std::vector<MenuSection> keyboardSections(const SettingsState &state, const SettingsActions &actions) {
    if (!state.keyboard) {
        return {};
    }
    const Keyboard &keyboard = *state.keyboard;
    MenuSection layouts{.title = tr("Layouts")};
    const bool hasSeveral = keyboard.layouts.size() > 1;
    for (const KeyboardLayout &each : keyboard.layouts) {
        layouts.rows.push_back(
            {.id = layoutId(each),
             .title = layoutTitle(state.layoutNames, each),
             .value = hasSeveral && each == keyboard.layouts.front() ? tr("First") : "",
             .isPlain = true,
             .isPage = hasSeveral}
        );
        if (hasSeveral) {
            layouts.rows.back().action = [open = actions.openLayout, each] { open(each); };
        }
    }
    if (keyboard.layouts.size() < Keyboard::mostLayouts) {
        layouts.rows.push_back(buttonRow(tr("Add a Layout"), [open = actions.openLayouts] { open(""); }));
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
            tr("Go to the Next One With"),
            changingKinds,
            {{tr("Alt + Shift"), "grp:alt_shift_toggle"},
             {tr("Ctrl + Shift"), "grp:ctrl_shift_toggle"},
             {tr("Ctrl + Space"), "grp:ctrl_space_toggle"},
             {tr("Caps Lock"), "grp:caps_toggle"},
             {tr("None"), ""}}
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
        .title = tr("Keys"),
        .rows = {
            numberRow(
                tr("Key Repeat Rate"),
                &Keyboard::rate,
                {{tr("Slow"), 12},
                 {tr("Normal"), 25},
                 {tr("Fast"), 40},
                 {tr("Very Fast"), 60},
                 {tr("Off"), 0}},
                tr(" a second")
            ),
            numberRow(
                tr("Delay Until Repeat"),
                &Keyboard::delay,
                {{tr("Long"), 900}, {tr("Normal"), 600}, {tr("Short"), 350}, {tr("Very Short"), 200}},
                " ms"
            ),
            optionRow(
                tr("Caps Lock Key"),
                capsKinds,
                {{tr("Caps Lock"), ""},
                 {"Escape", "caps:escape"},
                 {"Control", "ctrl:nocaps"},
                 {"Super", "caps:super"},
                 {tr("No Action"), "caps:none"}}
            )
        }
    };
    if (!state.keyboardProblem.empty()) {
        layouts.rows.push_back(problemRow(state.keyboardProblem));
    }
    return {std::move(layouts), std::move(keys)};
}

std::vector<MenuSection> defaultSections(const SettingsState &state, const SettingsActions &actions) {
    MenuSection all{.title = tr("Open With")};
    for (const DefaultProgram &each : state.defaultPrograms) {
        all.rows.push_back(
            {.kind = Kind::PopUp,
             .id = "default " + each.title,
             .title = each.title,
             .value = each.chosen.empty() ? tr("None") : each.chosen,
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
    MenuSection all{.title = tr("Open When You Log In")};
    for (const LoginItem &each : state.loginItems) {
        all.rows.push_back(switchRow(
            each.name, each.isOn, [set = actions.setLoginItem, id = each.id](bool isOn) { set(id, isOn); }
        ));
        all.rows.back().id = "login " + each.id;
        all.rows.back().image = each.icon;
    }
    all.rows.push_back(buttonRow(tr("Add an Application"), actions.openApplications));
    return {std::move(all)};
}

std::string stateOf(const Tunnel &tunnel) {
    return tunnel.isChanging  ? tunnel.isOn ? tr("Disconnecting…") : tr("Connecting…")
           : tunnel.hasFailed ? tr("Could not connect")
                              : "";
}

std::vector<MenuSection> connectionSections(const SettingsState &state, const SettingsActions &actions) {
    std::vector<MenuSection> sections;
    for (const WiredLink &link : state.network.wired) {
        // One is enough to tell what it is.
        MenuSection wired{
            .title = state.network.wired.size() > 1 ? tr("Ethernet (") + link.name + ")" : tr("Ethernet")
        };
        MenuRow row = switchRow(
            tr("Connected"),
            link.isConnected || link.isConnecting,
            [set = actions.setWired, name = link.name](bool isOn) { set(name, isOn); }
        );
        row.id = "wired " + link.name;
        row.detail = !link.isPlugged ? tr("There is no cable") : link.isConnecting ? tr("Connecting…") : "";
        row.isEnabled = link.isPlugged;
        wired.rows.push_back(std::move(row));
        for (const auto &[title, value] :
             {std::pair(tr("IP Address"), link.address),
              std::pair(tr("Router"), link.router),
              std::pair(tr("Speed"), link.speed)}) {
            if (!value.empty()) {
                wired.rows.push_back(
                    {.kind = Kind::Property, .id = link.name + " " + title, .title = title, .value = value}
                );
            }
        }
        if (!link.ip.path.empty()) {
            wired.rows.push_back(addressesRow(link.ip, actions.openAddresses));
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
    tunnels.rows.push_back(buttonRow(tr("Add From a File"), actions.addTunnel));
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

MenuSection languageSection(const SettingsActions &actions) {
    MenuSection all{.title = " "};
    for (const Language &each : languages()) {
        const std::string name = tr(each.english);
        all.rows.push_back(
            {.id = each.code,
             .title = each.name,
             .detail = name == each.name ? "" : name,
             .isPlain = true,
             .mark = each.code == userLanguage() ? MenuRow::Mark::Check : MenuRow::Mark::None,
             .action = [change = actions.changeShell, code = each.code] {
                 change([&](ShellSettings &shell) { shell.language = code; });
             }}
        );
    }
    return all;
}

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
        what.rows.push_back(buttonRow(tr("Use It First"), change([layout](Keyboard &edited) {
                                          edited.layouts.insert(edited.layouts.begin(), layout);
                                      })));
    }
    what.rows.push_back(buttonRow(tr("Remove"), change([](Keyboard &) {})));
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
        backSection(language.empty() ? tr("Add a Layout") : layoutTitle(state.layoutNames, {language}), back),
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
            {.id = "none", .title = tr("Looking for Them…"), .isPlain = true, .mark = MenuRow::Mark::Progress}
        );
    }
    return {backSection(tr("Add an Application"), back), std::move(list)};
}

namespace {

std::string sizeText(uint64_t bytes) {
    g_autofree char *text = g_format_size(bytes);
    return text;
}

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
    return names.size() > most ? text + tr(" and ") + std::to_string(names.size() - most) + tr(" more")
                               : text;
}

MenuRow packageRow(const PackagesState &state, const Package &package, const SettingsActions &actions) {
    const bool isChanging = state.changing == package.name;
    return {
        .id = "package " + package.name,
        .title = package.application.name,
        .detail = package.isInstalled ? "" : package.summary,
        .value = isChanging         ? package.isInstalled ? tr("Uninstalling…") : tr("Installing…")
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
        sections.push_back({.title = "", .rows = {viewRow(tr("Search"), views.search)}});
    }
    if (!state.isRead) {
        sections.push_back(
            {.title = " ",
             .rows = {
                 {.id = "none",
                  .title = tr("Looking for Them…"),
                  .isPlain = true,
                  .mark = MenuRow::Mark::Progress}
             }}
        );
        return sections;
    }
    std::vector<Application> names;
    std::ranges::transform(state.installed, std::back_inserter(names), &Package::application);
    MenuSection installed{.title = tr("Installed")};
    for (const size_t index : findApplications(names, state.wanted, std::nullopt)) {
        installed.rows.push_back(packageRow(state, state.installed[index], actions));
    }
    MenuSection found{.title = tr("Can Be Installed")};
    for (const Package &each : state.found) {
        found.rows.push_back(packageRow(state, each, actions));
    }
    if (!state.wanted.empty() && !state.hasCatalog) {
        found.rows.push_back(
            {.id = "catalog",
             .title = tr("There Is No List of Them"),
             .detail = tr("It comes with the package archlinux-appstream-data"),
             .isPlain = true}
        );
    } else if (installed.rows.empty() && found.rows.empty()) {
        installed = {
            .title = " ",
            .rows = {{.id = "nothing", .title = tr("No Results"), .isPlain = true, .isEnabled = false}}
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
    tell(tr("Version"), package->version);
    if (package->isInstalled) {
        tell(tr("Size"), package->size > 0 ? sizeText(package->size) : "");
    } else if (change && change->problem.empty()) {
        tell(tr("Download"), change->size > 0 ? sizeText(change->size) : tr("None"));
        tell(tr("With It"), someOf(change->others));
    }
    tell(tr("From"), package->source == Package::Source::System ? tr("Packages of the System") : "Flatpak");
    MenuSection can{.title = " "};
    if (state.changing == name) {
        can.rows.push_back(
            {.id = "changing",
             .title = package->isInstalled ? tr("Uninstalling…") : tr("Installing…"),
             .detail = state.step.empty() ? tr("This window can be closed") : state.step,
             .isPlain = true,
             .mark = MenuRow::Mark::Progress}
        );
        return {backSection(package->application.name, std::move(back)), std::move(what), std::move(can)};
    }
    if (state.refused == name) {
        can.rows.push_back(problemRow(state.problem));
    }
    if (package->isInstalled) {
        can.rows.push_back(buttonRow(
            tr("Open"), [open = actions.openApplication, id = package->application.id] { open(id); }
        ));
    }
    if (change && !change->neededBy.empty()) {
        can.rows.push_back(
            {.id = "needed",
             .title = tr("It Cannot Be Uninstalled"),
             .detail = tr("Needed by ") + someOf(change->neededBy),
             .isPlain = true}
        );
    } else if (change && !change->problem.empty()) {
        can.rows.push_back(problemRow(change->problem));
    } else {
        can.rows.push_back(
            package->isInstalled
                ? buttonRow(tr("Uninstall"), std::move(remove))
                : buttonRow(tr("Install"), [install = actions.changePackage, one = *package] {
                      install(one);
                  })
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
    std::string warning = sizeText(state.change->size) + tr(" will be free, and your files stay.");
    if (!package->others.empty()) {
        warning += tr(" These applications go with it: ") + someOf(package->others) + ".";
    }
    if (!state.change->others.empty()) {
        warning += tr(" So does what nothing else uses: ") + someOf(state.change->others) + ".";
    }
    return confirmationPage(
        tr("Uninstall “") + package->application.name + "”?",
        std::move(warning),
        tr("Uninstall"),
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
        ask(tr("User Name"), tr("Continue"), true, actions.setTunnelUser);
    } else if (isAsked && (tunnel.needsPassword || (tunnel.hasPassword && tunnel.hasFailed))) {
        ask(tr("Password"), tr("Connect"), false, actions.setTunnelPassword);
    } else {
        const bool isOn = tunnel.isOn || tunnel.isChanging;
        what.rows.push_back(buttonRow(
            isOn ? tr("Disconnect") : tr("Connect"),
            [set = actions.setTunnel, path = tunnel.path, isOn] { set(path, !isOn); }
        ));
    }
    return {
        backSection(valid(tunnel.name), std::move(back)),
        std::move(what),
        {.title = "",
         .rows = {
             {.kind = Kind::Property, .id = "kind", .title = tr("Type"), .value = tunnel.kind},
             buttonRow(tr("Remove This VPN"), std::move(remove))
         }}
    };
}

std::vector<MenuSection>
removingPage(const Tunnel &tunnel, const SettingsActions &actions, std::function<void()> back) {
    return confirmationPage(
        tr("Remove “") + valid(tunnel.name) + "”?",
        tr("Its settings and its password will be lost, and the file that it came from stays."),
        tr("Remove"),
        [remove = actions.removeTunnel, path = tunnel.path] { remove(path); },
        std::move(back)
    );
}

std::vector<MenuSection>
updatesPage(const SettingsState &state, const SettingsActions &actions, std::function<void()> back) {
    MenuSection all{.title = " "};
    for (const Update &each : state.updates.found) {
        if (!isOwn(each) && !applicationOf(state, each)) {
            all.rows.push_back(updateRow(state, each, actions));
        }
    }
    if (all.rows.empty()) {
        return {};
    }
    return {backSection(tr("System Components"), std::move(back)), std::move(all)};
}

std::optional<Update> updateOf(const SettingsState &state, const std::string &name) {
    const auto &[found, own] = std::tie(state.updates.found, state.updates.own);
    const auto update = std::ranges::find(found, name, &Update::name);
    if (update == found.end()) {
        return own.name == name && !own.after.empty() ? std::optional(own) : std::nullopt;
    }
    Update whole = *update;
    if (isOwn(whole)) {
        // All of its packages.
        whole.size = 0;
        for (const Update &each : found) {
            whole.size += isOwn(each) ? each.size : 0;
        }
    }
    return whole;
}

std::vector<MenuSection> updatePage(
    const SettingsState &state,
    const std::string &name,
    const SettingsActions &actions,
    const std::shared_ptr<NotesView> &notes,
    std::function<void()> back
) {
    const auto update = updateOf(state, name);
    if (!update) {
        return {};
    }
    MenuRow about = updateRow(state, *update, actions);
    about.detail = update->summary;
    about.value.clear();
    about.isPage = false;
    about.action = nullptr;
    MenuSection what{.title = "", .rows = {about}};
    const auto tell = [&](const char *title, std::string value) {
        what.rows.push_back({.kind = Kind::Property, .id = title, .title = title, .value = std::move(value)});
    };
    tell(tr("Version"), (update->before.empty() ? "" : update->before + " → ") + update->after);
    if (update->size > 0) {
        tell(tr("Download"), sizeText(update->size));
    }
    const auto say = [](std::string title, std::string detail) {
        return MenuRow{
            .id = "notes", .title = std::move(title), .detail = std::move(detail), .isPlain = true
        };
    };
    const UpdateNotes &read = state.notes;
    MenuRow told = say(tr("Looking for What Changes…"), "");
    if (read.update.name != name || read.isLoading) {
        told.mark = MenuRow::Mark::Progress;
    } else if (!read.releases.empty()) {
        told = viewRow(tr("What Is New"), notes);
        // It is measured again when this changes.
        told.value = std::to_string(notes->revision());
    } else if (read.hasFailed) {
        told = say(tr("It Cannot Be Known Now"), tr("Look at the connection and come back."));
    } else if (!isOwn(*update) && !update->before.empty() && isBuiltAgain(*update)) {
        told =
            say(tr("The Same Version, Prepared Again"), tr("It works better with the rest of the system."));
    } else {
        told = say(tr("Its Project Does Not Tell It Here"), tr("Its page may have more."));
    }
    std::vector<MenuSection> page{
        backSection(about.title, std::move(back)),
        std::move(what),
        {.title = tr("What Is New"), .rows = {std::move(told)}}
    };
    const std::string &website = update->website;
    if (website.starts_with("https://") || website.starts_with("http://")) {
        page.push_back(
            {.title = " ",
             .rows = {buttonRow(
                 repositoryOf(website).empty() ? tr("Open Its Website") : tr("Open on GitHub"),
                 [open = actions.status.openUri, website] { open(website); }
             )}}
        );
    }
    return page;
}

const std::vector<PaneLook> &allPanes() {
    static const std::vector<PaneLook> all{
        {Pane::WiFi, tr("Wi-Fi"), "wifi", Color::systemBlue(), true},
        {Pane::Bluetooth, tr("Bluetooth"), "bluetooth", Color::systemBlue()},
        {Pane::Network, tr("Network"), "globe", Color::systemBlue()},
        {Pane::Appearance, tr("Appearance"), "circle.righthalf.filled", Color::systemIndigo()},
        {Pane::Sound, tr("Sound"), "speaker.wave.3.fill", Color::systemPink(), true},
        {Pane::Display, tr("Display"), "sun.max.fill", Color::systemOrange()},
        {Pane::Notifications, tr("Notifications"), "bell.fill", Color::systemRed()},
        {Pane::Wallpaper, tr("Wallpaper"), "photo.fill", Color::systemCyan(), true},
        {Pane::Bar, tr("Bar & Controls"), "switch.2", Color::systemGray()},
        {Pane::LockScreen, tr("Lock Screen"), "lock.fill", Color::systemPurple()},
        {Pane::Battery, tr("Battery"), "battery.100percent", Color::systemGreen()},
        {Pane::Screenshots, tr("Screenshots"), "camera.fill", Color::systemTeal()},
        {Pane::Language, tr("Language"), "flag.fill", Color::systemBlue()},
        {Pane::Keyboard, tr("Keyboard"), "keyboard.fill", Color::systemGray()},
        {Pane::Shortcuts, tr("Keyboard Shortcuts"), "button.horizontal", Color::systemGray()},
        {Pane::Applications, tr("Applications"), "archivebox.fill", Color::systemBlue()},
        {Pane::DefaultPrograms, tr("Default Apps"), "square.grid.2x2.fill", Color::systemBlue()},
        {Pane::LoginItems, tr("Login Items"), "list.bullet", Color::systemGray()},
        {Pane::Updates, tr("Software Update"), "gear", Color::systemGray()},
        {Pane::About, tr("About"), "laptopcomputer", Color::systemGray()}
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
            return !state.network.isOn                      ? tr("Off")
                   : joined != state.network.networks.end() ? valid(joined->name)
                                                            : tr("Not Connected");
        }
        case Pane::Bluetooth: {
            const auto &devices = state.bluetooth.devices;
            const auto device = std::ranges::find(devices, true, &BluetoothDevice::isConnected);
            return !state.bluetooth.isOn ? tr("Off") : device != devices.end() ? device->name : tr("On");
        }
        case Pane::Network: {
            const auto &[isManaged, wired, tunnels, isPresent, isOn, networks] = state.network;
            const auto tunnel = std::ranges::find(tunnels, true, &Tunnel::isOn);
            return tunnel != tunnels.end() ? valid(tunnel->name)
                   : std::ranges::find(wired, true, &WiredLink::isConnected) != wired.end() ? tr("Ethernet")
                                                                                            : "";
        }
        case Pane::Appearance:
            return !state.appearance.isDark   ? ""
                   : state.shell.isAutomatic  ? tr("Auto")
                   : *state.appearance.isDark ? tr("Dark")
                                              : tr("Light");
        case Pane::Sound: {
            if (!state.audio.output) {
                return "";
            }
            const auto &output = *state.audio.output;
            return output.name + ", " + (output.muted ? tr("Muted") : percent(heardVolume(output)));
        }
        case Pane::Display:
            return state.brightness ? percent(*state.brightness) : "";
        case Pane::Notifications:
            return state.shell.quiet ? tr("Do Not Disturb") : tr("On");
        case Pane::Wallpaper:
            return state.wallpaper() ? state.wallpaper()->name : "";
        case Pane::Battery:
            return percent(state.battery.level);
        case Pane::Updates:
            return state.updates.isInstalling   ? tr("Installing…")
                   : state.updates.needsRestart ? tr("Restart to Finish")
                   : !state.updates.found.empty()
                       ? std::to_string(state.updates.found.size()) + tr(" Available")
                   : state.updates.wasChecked ? tr("Up to Date")
                                              : "";
        case Pane::Language:
            return std::ranges::find(languages(), userLanguage(), &Language::code)->name;
        case Pane::Keyboard:
            return state.keyboard && !state.keyboard->layouts.empty()
                       ? layoutTitle(state.layoutNames, state.keyboard->layouts.front())
                       : "";
        case Pane::About:
            return state.computer.name;
        case Pane::Applications:
            return !state.packages.changing.empty() ? tr("Working…")
                   : state.packages.isRead
                       ? std::to_string(state.packages.installed.size()) + tr(" Installed")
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
        sections.push_back({.title = "", .rows = {viewRow(tr("Preview"), views.preview)}});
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
                add({{.title = "", .rows = {viewRow(tr("Light or Dark"), views.choices)}}});
            }
            if (!state.appearance.accent.empty()) {
                add({{.title = tr("Accent Color"), .rows = {viewRow(tr("Accent Color"), views.accents)}}});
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
            sound.front().rows = {sliderRow(tr("Output Volume"), views.slider)};
            std::erase_if(sound, [](const MenuSection &each) { return each.rows.empty(); });
            add(std::move(sound));
            break;
        }
        case Pane::Display:
            add(
                {{.title = "",
                  .rows = {
                      switchRow(tr("Night Shift"), state.shell.isNightShift, actions.status.setNightShift),
                      idleRow(state, actions)
                  }}}
            );
            sections.back().rows.front().detail = tr("Warmer colors until it is turned off");
            if (state.brightness) {
                auto &rows = sections.back().rows;
                rows.insert(rows.begin(), sliderRow(tr("Brightness"), views.slider));
            }
            if (state.screen) {
                const char *title = tr("Larger Text or More Space");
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
                {{.title = tr("Wallpapers"), .rows = {viewRow(tr("Wallpapers"), views.choices)}},
                 {.title = "",
                  .rows = {
                      {.kind = Kind::Property,
                       .id = "folder",
                       .title = tr("Folder"),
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
                 {.title = "", .rows = {buttonRow(tr("Lock Now"), [say = actions.say] { say("lock"); })}}}
            );
            break;
        case Pane::Battery:
            add(batteryMenu(state.battery, actions.status, actions.openHealth));
            add(
                {{.title = "",
                  .rows = {switchRow(
                      tr("Show the Percentage in the Bar"),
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
        case Pane::Language:
            add({languageSection(actions)});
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
                {.kind = Kind::Property, .id = "name", .title = tr("Name"), .value = state.computer.name}
            };
            add(std::move(page));
            add({{.title = " ", .rows = {buttonRow(tr("Show the Welcome"), actions.openWelcome)}}});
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
