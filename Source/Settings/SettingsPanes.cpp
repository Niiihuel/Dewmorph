//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/SettingsPanes.h"
#include "Applications/ApplicationIcon.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Plugins/PluginView.h"
#include "Updates/NotesView.h"
#include <algorithm>
#include <cmath>
#include <glib.h>
#include <ranges>
#include <utility>

namespace dewmorph {
namespace {
using morphglass::Color;
using Kind = MenuRow::Kind;

// Never without an end, which marks an OLED screen.
constexpr std::array idleChoices{1, 2, 5, 10};
// Before it on the slider, the Dock is not magnified.
constexpr double leastMagnified = 0.12;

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

MenuRow problemRow(const std::string &problem) {
    return {.id = "problem", .title = tr("It could not be done"), .detail = problem, .isPlain = true};
}

// Where one of the rows of a menu has a mark, a menu of its own at the end of a single one.
MenuRow popUpRow(const MenuSection &menu) {
    MenuRow row{.kind = Kind::PopUp, .id = menu.title, .title = menu.title};
    std::vector<std::function<void()>> actions;
    for (const MenuRow &each : menu.rows) {
        row.options.push_back(each.title);
        actions.push_back(each.action);
        if (each.mark == MenuRow::Mark::Check || (!each.icon.empty() && !each.hidesIcon)) {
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
        .title = tr("Turn display off when inactive"),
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

// The first row of a pane: its icon, its name and what it is for, with a switch if it can be off.
MenuRow introRow(Pane pane, const char *text) {
    const PaneLook &look = lookOf(pane);
    return {
        .id = "title",
        .title = look.title,
        .detail = text,
        .icon = look.symbol,
        .tile = look.color,
        .tileSide = 26
    };
}

MenuRow introRow(Pane pane, const char *text, const MenuRow &toggle) {
    MenuRow row = introRow(pane, text);
    row.kind = Kind::Switch;
    row.isOn = toggle.isOn;
    row.action = toggle.action;
    return row;
}

void tellState(MenuRow &row, bool isOn) {
    row.detail = isOn ? tr("Connected") : tr("Inactive");
    row.dot = isOn ? Color::systemGreen() : Color::systemGray();
}

template <class Value>
std::function<void(Value)> dockSetter(const SettingsActions &actions, Value DockSettings::*field) {
    return [change = actions.changeShell, field](Value value) {
        change([&](ShellSettings &shell) { shell.dock.*field = value; });
    };
}

// A Mac always has the one of the desktop there. Here it can keep the one that it has.
MenuRow lockWallpaperRow(const SettingsState &state, const SettingsActions &actions) {
    const std::filesystem::path own = state.shell.lockWallpaper;
    MenuRow row = switchRow(
        tr("Show on the lock screen"),
        own.empty(),
        [change = actions.changeShell, now = state.appearance.wallpaper.string()](bool isOn) {
            change([&](ShellSettings &shell) { shell.lockWallpaper = isOn ? "" : now; });
        }
    );
    if (!own.empty()) {
        const auto found = std::ranges::find(state.wallpapers, own, &Wallpaper::file);
        row.detail = tr("The lock screen keeps ") +
                     (found == state.wallpapers.end() ? own.stem().string() : found->name);
    }
    return row;
}

std::vector<MenuRow> clockRows(const SettingsState &state, const SettingsActions &actions) {
    const Appearance &now = state.appearance;
    return {
        switchRow(tr("24-hour time"), now.uses24HourClock, setter(actions, &Appearance::uses24HourClock)),
        switchRow(tr("Show the date"), now.showsDate, setter(actions, &Appearance::showsDate)),
        switchRow(tr("Show the seconds"), now.showsSeconds, setter(actions, &Appearance::showsSeconds))
    };
}

std::vector<MenuSection>
barSections(const SettingsState &state, const SettingsActions &actions, const PaneViews &views) {
    struct Icon {
        const char *name;
        const char *title;
        const char *symbol;
        Color color;
    };

    const Color blue = lookOf(Pane::WiFi).color;
    const Color gray = lookOf(Pane::General).color;
    // Those that the Control Center can take in and out of the header.
    const std::array icons{
        Icon{"wifi", "Wi-Fi", "wifi", blue},
        Icon{"bluetooth", "Bluetooth", "bluetooth", blue},
        Icon{"focus", "Focus", "moon.fill", Color::systemIndigo()},
        Icon{"display", "Display", "sun.max.fill", blue},
        Icon{"night-shift", "Night Shift", "sun.horizon.fill", Color::systemOrange()},
        Icon{"dark-mode", "Dark Mode", "own.appearance", lookOf(Pane::Appearance).color},
        Icon{"sound", "Sound", "speaker.wave.3.fill", Color::systemPink()},
        Icon{"media", "Now Playing", "music.note", Color::systemRed()},
        Icon{"screenshot", "Screenshot", "camera.fill", gray}
    };
    const auto make = [](std::string id, const char *title, const char *symbol, const Color &color) {
        return MenuRow{
            .kind = Kind::Check,
            .id = std::move(id),
            .title = title,
            .icon = symbol,
            .tile = color,
            .tileSide = 20
        };
    };
    MenuRow clock = make("clock", tr("Clock"), "clock.fill", gray);
    // It is always there, without a box.
    clock.kind = Kind::Choice;
    clock.hasBoxRoom = true;
    clock.button = tr("Clock Options…");
    clock.action = actions.openClock;
    MenuSection shown{.title = "", .rows = {std::move(clock)}};
    const auto header = wholeHeader(state.shell.layout.header);
    for (const Icon &icon : icons) {
        const auto place = std::ranges::find(header, icon.name, &HeaderPlace::name);
        MenuRow row = make(std::string("icon ") + icon.name, tr(icon.title), icon.symbol, icon.color);
        row.isOn = place != header.end() && place->isIn;
        row.action = [change = actions.changeShell, name = std::string(icon.name), isIn = !row.isOn] {
            change([&](ShellSettings &shell) {
                auto &places = shell.layout.header;
                places = wholeHeader(places);
                std::ranges::find(places, name, &HeaderPlace::name)->isIn = isIn;
            });
        };
        shown.rows.push_back(std::move(row));
    }
    if (state.battery.isPresent) {
        MenuRow battery = make("battery", tr("Battery"), "battery.100percent", Color::systemGreen());
        battery.kind = Kind::PopUp;
        battery.hasBoxRoom = true;
        battery.options = {tr("Icon Only"), tr("Show Percentage")};
        battery.value = battery.options[state.appearance.showsBatteryLevel ? 1 : 0];
        battery.choose = [set = setter(actions, &Appearance::showsBatteryLevel)](size_t option) {
            set(option == 1);
        };
        shown.rows.push_back(std::move(battery));
    }
    const auto option = [&](const char *title, bool ShellSettings::*value) {
        return switchRow(title, state.shell.*value, [change = actions.changeShell, value](bool isOn) {
            change([isOn, value](ShellSettings &shell) { shell.*value = isOn; });
        });
    };
    std::vector<MenuSection> sections{
        {.title = "",
         .rows =
             {option(tr("Automatically hide and show the menu bar"), &ShellSettings::hidesHeader),
              option(tr("Show menu bar background"), &ShellSettings::hasHeaderBackground),
              option(tr("Show Control Center background"), &ShellSettings::hasControlsBackground)}},
        {.title = tr("Menu Bar Controls"), .rows = {viewRow(tr("Edit Controls…"), views.controls)}},
        std::move(shown)
    };
    return sections;
}

std::shared_ptr<const morphglass::Image> pluginImage(const std::filesystem::path &file, bool isTinted) {
    // They are read again each time that something changes.
    static std::map<std::string, std::shared_ptr<const morphglass::Image>> known;
    const auto [found, isNew] = known.try_emplace(file.string());
    if (isNew && !file.empty()) {
        found->second = loadImage(file);
        if (found->second && isTinted) {
            found->second = tinted(found->second);
        }
    }
    return found->second;
}

std::vector<MenuSection> pluginSections(const SettingsState &state, const SettingsActions &actions) {
    MenuSection installed{.title = ""};
    for (const PluginManifest &manifest : state.plugins) {
        installed.rows.push_back(
            {.id = "plugin " + manifest.id,
             .title = tr(manifest.name),
             .detail = isPluginEnabled(manifest, state.shell) ? tr("On") : tr("Off"),
             // One that there is not would leave it empty.
             .icon = !manifest.icon.empty()                              ? ""
                     : morphglass::Image::systemNamed(manifest.symbol) ? manifest.symbol
                                                                         : "cube",
             .tile = manifest.icon.empty() ? std::optional(pluginToneColor(manifest.color)) : std::nullopt,
             .image = pluginImage(manifest.icon, false),
             .isPage = true,
             .action = [open = actions.openPlugin, id = manifest.id] { open(id); }}
        );
    }
    if (installed.rows.empty()) {
        installed.rows.push_back(
            {.id = "no plugins",
             .title = tr("No Plugins"),
             .detail = tr("Those that are installed are here, to turn them on and off."),
             .isPlain = true}
        );
    }
    MenuSection more{.title = "", .rows = {buttonRow(tr("Install Plugin…"), actions.addPlugin)}};
    if (!state.pluginOffer.problem.empty()) {
        more.rows.push_back(problemRow(state.pluginOffer.problem));
    }
    return {std::move(installed), std::move(more)};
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
    more.rows.push_back(
        switchRow(tr("Open Markup Over Other Windows"), !options.tilesEditor, [choose, options](bool isOn) {
            CaptureOptions chosen = options;
            chosen.tilesEditor = !isOn;
            choose(std::move(chosen));
        })
    );
    return {std::move(places), std::move(more)};
}

std::vector<MenuSection> notificationSections(const SettingsState &state, const SettingsActions &actions) {
    std::vector<MenuSection> sections{
        {.title = "",
         .rows = {introRow(
             Pane::Notifications,
             tr("Customize when and how notifications appear, and which apps can send them.")
         )}},
        {.title = tr("Application Notifications")}
    };
    if (state.programs.empty()) {
        sections.back().rows.push_back(
            {.id = "none",
             .title = tr("No Application Has Told Anything Yet"),
             .isPlain = true,
             .isEnabled = false}
        );
    }
    for (const NotifyingProgram &program : state.programs) {
        MenuRow row{
            .id = "program " + program.name,
            .title = program.name,
            .detail = state.shell.silent.contains(program.name) ? tr("Notification Center")
                                                                : tr("Desktop, Notification Center"),
            .isPage = true,
            .action = [open = actions.openProgram, name = program.name] { open(name); }
        };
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

const std::vector<std::string> changingKinds{"grp:"};
// Each of them says what the key does.
const std::vector<std::string> capsKinds{"caps:", "ctrl:nocaps"};

MenuRow optionRow(
    const SettingsState &state,
    const SettingsActions &actions,
    const char *title,
    const std::vector<std::string> &kinds,
    const std::vector<std::pair<std::string, std::string>> &choices
) {
    const std::string now = state.keyboard->option(kinds);
    return choiceRow<std::string>(
        title,
        choices,
        nameOf(choices, now, now),
        [change = actions.changeKeyboard, kinds](const auto &option) {
            change([&](Keyboard &edited) { edited.setOption(kinds, option); });
        }
    );
}

MenuSection layoutSection(const SettingsState &state, const SettingsActions &actions) {
    const Keyboard &keyboard = *state.keyboard;
    MenuSection layouts{.title = ""};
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
    if (hasSeveral) {
        layouts.rows.push_back(optionRow(
            state,
            actions,
            tr("Go to the Next One With"),
            changingKinds,
            {{tr("Alt + Shift"), "grp:alt_shift_toggle"},
             {tr("Ctrl + Shift"), "grp:ctrl_shift_toggle"},
             {tr("Ctrl + Space"), "grp:ctrl_space_toggle"},
             {tr("Caps Lock"), "grp:caps_toggle"},
             {tr("None"), ""}}
        ));
    }
    if (!state.keyboardProblem.empty()) {
        layouts.rows.push_back(problemRow(state.keyboardProblem));
    }
    return layouts;
}

std::vector<MenuSection>
keyboardSections(const SettingsState &state, const SettingsActions &actions, const PaneViews &views) {
    if (!state.keyboard) {
        return {};
    }
    const Keyboard &keyboard = *state.keyboard;
    MenuRow caps = optionRow(
        state,
        actions,
        tr("Caps Lock key"),
        capsKinds,
        {{tr("Caps Lock"), ""},
         {"Escape", "caps:escape"},
         {"Control", "ctrl:nocaps"},
         {"Super", "caps:super"},
         {tr("No Action"), "caps:none"}}
    );
    MenuRow inputs{
        .id = "inputs", .title = tr("Input Sources"), .button = tr("Edit…"), .action = actions.openInputs
    };
    if (!keyboard.layouts.empty()) {
        inputs.value = layoutTitle(state.layoutNames, keyboard.layouts.front());
        if (const size_t others = keyboard.layouts.size() - 1) {
            inputs.value = tr("%1 and %2 more", {inputs.value, std::to_string(others)});
        }
    }
    std::vector<MenuSection> sections{
        {.title = "", .rows = {viewRow(tr("Key Repeat Rate and Delay"), views.sliders)}},
        {.title = "",
         .rows =
             {std::move(caps),
              buttonRow(tr("Keyboard Shortcuts…"), [open = actions.openPane] { open(Pane::Shortcuts); })}},
        {.title = tr("Text Input"), .rows = {std::move(inputs)}}
    };
    if (!state.keyboardProblem.empty()) {
        sections.back().rows.push_back(problemRow(state.keyboardProblem));
    }
    return sections;
}

MenuRow defaultRow(const DefaultProgram &each, const SettingsActions &actions) {
    return {
        .kind = Kind::PopUp,
        .id = "default " + each.title,
        .title = each.title,
        .value = each.chosen.empty() ? tr("None") : each.chosen,
        .options = each.names,
        .choose = [set = actions.setDefaultProgram, title = each.title, ids = each.ids](size_t option) {
            set(title, ids.at(option));
        }
    };
}

std::vector<MenuSection> defaultSections(const SettingsState &state, const SettingsActions &actions) {
    MenuSection all{.title = tr("Open With")};
    for (const DefaultProgram &each : state.defaultPrograms) {
        all.rows.push_back(defaultRow(each, actions));
        all.rows.back().image = each.icon;
    }
    return {std::move(all)};
}

std::vector<MenuSection>
dockSections(const SettingsState &state, const SettingsActions &actions, const PaneViews &views) {
    const DockSettings &dock = state.shell.dock;
    using Edge = morphglass::DockEdge;
    const std::vector<std::pair<std::string, Edge>> edges{
        {tr("Left"), Edge::Left}, {tr("Bottom"), Edge::Bottom}, {tr("Right"), Edge::Right}
    };
    MenuRow edge{.kind = Kind::PopUp, .id = "edge", .title = tr("Dock position on screen")};
    for (const auto &[name, value] : edges) {
        edge.options.push_back(name);
        if (value == dock.edge) {
            edge.value = name;
        }
    }
    edge.choose = [set = dockSetter(actions, &DockSettings::edge), edges](size_t option) {
        set(edges.at(option).second);
    };
    const std::vector<std::string> ways{tr("Window"), tr("Full Screen (Legacy)")};
    MenuRow applications{
        .kind = Kind::PopUp,
        .id = "applications",
        .title = tr("Show applications in"),
        .value = ways[state.shell.usesLaunchpad],
        .options = ways,
        .choose = [change = actions.changeShell](size_t option) {
            change([option](ShellSettings &shell) { shell.usesLaunchpad = option == 1; });
        }
    };
    std::vector<MenuSection> sections{
        {.title = "Dock", .rows = {viewRow(tr("Size and Magnification"), views.sliders)}},
        {.title = "",
         .rows = {
             switchRow(tr("Show the Dock"), dock.isShown, dockSetter(actions, &DockSettings::isShown)),
             std::move(edge),
             switchRow(
                 tr("Automatically hide and show the Dock"),
                 dock.hides,
                 dockSetter(actions, &DockSettings::hides)
             )
         }},
        {.title = tr("Applications"), .rows = {std::move(applications)}},
        {.title = tr("Widgets"),
         .rows = {switchRow(
             tr("Glass widgets"), state.shell.hasGlassWidgets, [change = actions.changeShell](bool isOn) {
                 change([isOn](ShellSettings &shell) { shell.hasGlassWidgets = isOn; });
             }
         )}}
    };
    for (const DefaultProgram &each : state.defaultPrograms) {
        if (each.title == tr("Web Browser")) {
            MenuRow browser = defaultRow(each, actions);
            browser.title = tr("Default web browser");
            sections.push_back({.title = tr("Desktop"), .rows = {std::move(browser)}});
        }
    }
    return sections;
}

std::vector<MenuSection> loginSections(const SettingsState &state, const SettingsActions &actions) {
    MenuSection all{
        .title = tr("Open at Login"), .detail = tr("These items will open automatically when you log in.")
    };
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

// How loud is all that is heard, what is heard of the user, and each application.
std::vector<MenuSection>
mixerSections(const SettingsState &state, const SettingsActions &actions, const PaneViews &views) {
    const AudioState &audio = state.audio;
    const auto mute = [&](const char *title, const AudioStream &stream) {
        return switchRow(
            title, stream.muted, [set = actions.status.setMuted, nodes = stream.nodes](bool isMuted) {
                set(nodes, isMuted);
            }
        );
    };
    MenuSection output{.title = "", .rows = {sliderRow(tr("Output volume"), views.slider)}};
    if (audio.output) {
        output.rows.push_back(mute(tr("Mute"), *audio.output));
    }
    std::vector<MenuSection> sections{std::move(output)};
    if (audio.input) {
        MenuSection input{.title = tr("Input")};
        if (!audio.inputs.empty()) {
            MenuRow device{.kind = Kind::PopUp, .id = "input device", .title = tr("Input device")};
            for (const AudioInput &each : audio.inputs) {
                device.options.push_back(each.name);
                if (each.isDefault) {
                    device.value = each.name;
                }
            }
            device.choose = [set = actions.status.setInput, inputs = audio.inputs](size_t option) {
                set(inputs.at(option).node);
            };
            input.rows.push_back(std::move(device));
        }
        input.rows.push_back(sliderRow(tr("Input volume"), views.input));
        input.rows.push_back(mute(tr("Mute Microphone"), *audio.input));
        sections.push_back(std::move(input));
    }
    MenuSection mixer{
        .title = tr("Volume Mixer"),
        .detail = tr("Each application that plays sound is here, with a volume of its own.")
    };
    for (const AudioStream &each : audio.applications) {
        const auto slider = views.applications.find(each.name);
        if (slider == views.applications.end()) {
            continue;
        }
        MenuRow row = sliderRow(each.name, slider->second);
        row.id = "application " + each.name;
        row.image = applicationIcon(each.iconNames);
        row.button = each.muted ? tr("Unmute") : tr("Mute");
        row.action = [set = actions.status.setMuted, nodes = each.nodes, isMuted = each.muted] {
            set(nodes, !isMuted);
        };
        mixer.rows.push_back(std::move(row));
    }
    if (mixer.rows.empty()) {
        mixer.rows.push_back(
            {.id = "no applications",
             .title = tr("No application is playing sound"),
             .isPlain = true,
             .isEnabled = false}
        );
    }
    sections.push_back(std::move(mixer));
    return sections;
}

MenuSection
nightShiftSection(const SettingsState &state, const SettingsActions &actions, const PaneViews &views) {
    const ShellSettings &shell = state.shell;
    MenuSection section{
        .title = tr("Night Shift"),
        .rows = {switchRow(tr("Night Shift"), shell.isNightShift, actions.status.setNightShift)}
    };
    section.rows.back().detail = shell.isNightShiftScheduled
                                     ? tr("Warmer colors at the hours that you choose")
                                     : tr("Warmer colors until it is turned off");
    section.rows.push_back(sliderRow(tr("Intensity"), views.strength));
    section.rows.back().detail = std::to_string(shell.nightShiftStrength) + " %";
    MenuRow when{
        .kind = Kind::PopUp,
        .id = "night schedule",
        .title = tr("Schedule"),
        .value = shell.isNightShiftScheduled ? tr("Custom") : tr("Always"),
        .options = {tr("Always"), tr("Custom")},
        .choose = [change = actions.changeShell](size_t option) {
            change([option](ShellSettings &shell) { shell.isNightShiftScheduled = option == 1; });
        }
    };
    if (shell.isNightShiftScheduled) {
        constexpr int day = 24 * 60;
        const int length = (shell.nightShiftEnd - shell.nightShiftStart + day) % day;
        const int minutes = length ? length : day;
        when.detail = std::to_string(minutes / 60) + " h" +
                      (minutes % 60 ? " " + std::to_string(minutes % 60) + " min" : "") + tr(" each day");
    }
    section.rows.push_back(std::move(when));
    if (shell.isNightShiftScheduled) {
        section.rows.push_back(sliderRow(tr("Turns on at"), views.start));
        section.rows.push_back(sliderRow(tr("Turns off at"), views.end));
    }
    return section;
}

std::string stateOf(const Tunnel &tunnel) {
    return tunnel.isChanging  ? tunnel.isOn ? tr("Disconnecting…") : tr("Connecting…")
           : tunnel.hasFailed ? tr("Could not connect")
                              : "";
}

std::string wiredName(const WiredLink &link, size_t count) {
    // One is enough to tell what it is.
    return count > 1 ? tr("Ethernet (") + link.name + ")" : tr("Ethernet");
}

std::vector<MenuSection> connectionSections(const SettingsState &state, const SettingsActions &actions) {
    const NetworkState &network = state.network;
    std::vector<MenuSection> sections;
    if (network.isPresent) {
        const auto joined = std::ranges::find(network.networks, true, &WiFiNetwork::isJoined);
        MenuRow row = introRow(Pane::WiFi, "");
        row.id = "wifi";
        row.isPage = true;
        row.action = [open = actions.openPane] { open(Pane::WiFi); };
        tellState(row, network.isOn && joined != network.networks.end());
        sections.push_back({.title = "", .rows = {std::move(row)}});
    }
    for (const WiredLink &link : network.wired) {
        MenuRow row{
            .id = "wired " + link.name,
            .title = wiredName(link, network.wired.size()),
            .icon = "own.ethernet",
            .tile = lookOf(Pane::General).color,
            .tileSide = 26,
            .isPage = true,
            .action = [open = actions.openWired, name = link.name] { open(name); }
        };
        tellState(row, link.isConnected);
        if (link.isConnecting) {
            row.detail = tr("Connecting…");
        }
        sections.push_back({.title = "", .rows = {std::move(row)}});
    }
    return sections;
}

// Looks for more, with the spinner while it does.
MenuRow searchRow(const char *title, bool isSearching, std::function<void()> search) {
    return {
        .id = "search",
        .title = title,
        .detail = isSearching ? tr("Searching…") : "",
        .button = tr("Search"),
        .mark = isSearching ? MenuRow::Mark::Progress : MenuRow::Mark::None,
        .isEnabled = !isSearching,
        .action = std::move(search)
    };
}

std::vector<MenuSection> wifiSections(const SettingsState &state, const SettingsActions &actions) {
    auto sections = networkMenu(state.network, actions.status, actions.openNetwork);
    auto &first = sections.front().rows;
    first.front() = introRow(
        Pane::WiFi,
        tr("Set up Wi-Fi to wirelessly connect your computer to the internet. Turn on Wi-Fi, then choose a "
           "network to join."),
        first.front()
    );
    if (!state.network.isOn) {
        first.push_back(
            {.id = "off", .title = tr("Wi-Fi is off"), .dot = Color::systemRed(), .isEnabled = false}
        );
        return sections;
    }
    // The one that is in use is with the switch.
    for (MenuSection &section : sections | std::views::drop(1)) {
        const auto joined = std::ranges::find_if(section.rows, [](const MenuRow &row) { return row.isOn; });
        if (joined == section.rows.end()) {
            continue;
        }
        MenuRow row = std::move(*joined);
        section.rows.erase(joined);
        tellState(row, true);
        row.isPage = false;
        row.button = tr("Details…");
        first.push_back(std::move(row));
        break;
    }
    first.push_back(searchRow(tr("Search for Networks"), state.network.isScanning, actions.status.scan));
    std::erase_if(sections, [](const MenuSection &section) { return section.rows.empty(); });
    return sections;
}

std::vector<MenuSection> bluetoothSections(const SettingsState &state, const SettingsActions &actions) {
    auto sections = bluetoothMenu(state.bluetooth, actions.status, actions.openDevice);
    MenuRow &title = sections.front().rows.front();
    title = introRow(
        Pane::Bluetooth,
        tr("Connect to accessories you can use for activities such as streaming music, typing, and gaming."),
        title
    );
    if (state.bluetooth.isOn) {
        const bool isSearching = state.bluetooth.isSearching;
        MenuRow row = searchRow(
            tr("Search for Devices"), isSearching, [search = actions.status.search, isSearching] {
                search(!isSearching);
            }
        );
        // It goes on for as long as the pane is open.
        row.button = isSearching ? tr("Stop") : tr("Search");
        row.isEnabled = true;
        sections.front().rows.push_back(std::move(row));
    }
    return sections;
}

std::vector<MenuSection> batterySections(const SettingsState &state, const SettingsActions &actions) {
    auto menu = batteryMenu(state.battery, actions.status, actions.openHealth);
    std::vector<MenuSection> sections{std::move(menu.front()), {.title = ""}};
    auto &rows = sections.back().rows;
    for (MenuSection &each : menu | std::views::drop(1)) {
        if (each.title == tr("Energy Mode")) {
            rows.push_back(popUpRow(each));
        } else {
            std::ranges::move(each.rows, std::back_inserter(rows));
        }
    }
    if (rows.empty()) {
        sections.pop_back();
    }
    return sections;
}

std::vector<MenuSection> tunnelSections(const SettingsState &state, const SettingsActions &actions) {
    std::vector<MenuSection> sections;
    MenuSection tunnels{.title = state.network.tunnels.empty() ? "" : tr("Configurations")};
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
    if (!state.tunnelProblem.empty()) {
        tunnels.rows.push_back(problemRow(state.tunnelProblem));
    }
    if (!tunnels.rows.empty()) {
        sections.push_back(std::move(tunnels));
    }
    sections.push_back({.title = "", .rows = {buttonRow(tr("Add From a File…"), actions.addTunnel)}});
    return sections;
}

// The panes that are in this one, which open from it.
std::vector<MenuSection>
linkSections(Pane parent, const SettingsState &state, const SettingsActions &actions) {
    std::vector<MenuSection> sections;
    int group = -1;
    for (const PaneLook &look : allPanes()) {
        if (look.parent != parent || !isThere(look.pane, state)) {
            continue;
        }
        if (std::exchange(group, look.group) != look.group) {
            sections.push_back({.title = ""});
        }
        sections.back().rows.push_back(
            {.id = std::string("pane ") + look.symbol + look.title,
             .title = look.title,
             .icon = look.symbol,
             .tile = look.color,
             .isPage = true,
             .action = [open = actions.openPane, pane = look.pane] { open(pane); }}
        );
    }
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
    MenuSection all{.title = tr("Preferred Languages")};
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

std::vector<MenuSection>
wiredPage(const WiredLink &link, const SettingsActions &actions, std::function<void()> back) {
    MenuSection wired{.title = ""};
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
    return {backSection(tr("Ethernet"), std::move(back)), std::move(wired)};
}

std::vector<MenuSection>
clockPage(const SettingsState &state, const SettingsActions &actions, std::function<void()> back) {
    return {
        backSection(tr("Clock Options"), std::move(back)), {.title = "", .rows = clockRows(state, actions)}
    };
}

std::vector<MenuSection>
focusPage(const SettingsState &state, const SettingsActions &actions, std::function<void()> back) {
    auto page = focusMenu(state.shell.quiet, morphglass::currentCalendarDate(), actions.status);
    page.front().rows.front().kind = Kind::Switch;
    page.insert(page.begin(), backSection(tr("Do Not Disturb"), std::move(back)));
    return page;
}

std::vector<MenuSection>
inputsPage(const SettingsState &state, const SettingsActions &actions, std::function<void()> back) {
    if (!state.keyboard) {
        return {};
    }
    return {backSection(tr("Input Sources"), std::move(back)), layoutSection(state, actions)};
}

std::vector<MenuSection> programPage(
    const SettingsState &state,
    const std::string &name,
    const SettingsActions &actions,
    std::function<void()> back
) {
    const auto program = std::ranges::find(state.programs, name, &NotifyingProgram::name);
    if (program == state.programs.end()) {
        return {};
    }
    MenuRow shown = switchRow(
        tr("Show on the desktop"),
        !state.shell.silent.contains(name),
        [change = actions.changeShell, name](bool isShown) {
            change([&](ShellSettings &shell) {
                if (isShown) {
                    shell.silent.erase(name);
                } else {
                    shell.silent.insert(name);
                }
            });
        }
    );
    shown.detail = tr("When it is off, they only go to the notification center.");
    return {backSection(name, std::move(back)), {.title = "", .rows = {std::move(shown)}}};
}

double partOf(std::span<const int> values, int value) {
    const auto nearest =
        std::ranges::min_element(values, {}, [value](int each) { return std::abs(each - value); });
    return static_cast<double>(nearest - values.begin()) / static_cast<double>(values.size() - 1);
}

int valueAt(std::span<const int> values, double part) {
    const double last = static_cast<double>(values.size() - 1);
    return values[static_cast<size_t>(std::lround(std::clamp(part, 0.0, 1.0) * last))];
}

double magnifiedPart(const DockSettings &dock) {
    if (!dock.isMagnified) {
        return 0;
    }
    const double size = dock.magnifiedSize - DockSettings::leastSize;
    return std::lerp(leastMagnified, 1.0, size / (DockSettings::mostSize - DockSettings::leastSize));
}

void magnify(DockSettings &dock, double part) {
    dock.isMagnified = part >= leastMagnified / 2;
    if (dock.isMagnified) {
        const double size = std::clamp((part - leastMagnified) / (1 - leastMagnified), 0.0, 1.0);
        dock.magnifiedSize =
            static_cast<int>(std::lround(std::lerp(DockSettings::leastSize, DockSettings::mostSize, size)));
    }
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
    if (package->isInstalled) {
        MenuRow open = buttonRow(tr("Open"), [open = actions.openApplication, id = package->application.id] {
            open(id);
        });
        // On one line, as the buttons of a Mac.
        if (!can.rows.empty() && can.rows.back().kind == Kind::Button) {
            can.rows.back().beside.push_back(std::move(open));
        } else {
            can.rows.push_back(std::move(open));
        }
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

namespace {

// Of a page of a plugin, where its first switch says whether what it is about is on.
const PluginSetting *pageSwitch(const PluginManifest &plugin, const PluginSetting &page) {
    const auto found = std::ranges::find_if(plugin.settings, [&](const PluginSetting &each) {
        return each.page == page.id && each.kind == PluginSetting::Kind::Switch;
    });
    return found == plugin.settings.end() ? nullptr : &*found;
}

MenuRow pluginPageRow(
    const PluginManifest &plugin, const PluginSetting &page, const SettingsState &state, const SettingsActions &actions
) {
    MenuRow row{
        .id = "setting " + page.id,
        .title = tr(page.title),
        .detail = tr(page.detail),
        .image = pluginImage(page.image, true),
        .isPlain = page.image.empty(),
        .isPage = true,
        .action = [open = actions.openPluginPage, id = plugin.id, name = page.id] { open(id, name); }
    };
    if (const PluginSetting *first = pageSwitch(plugin, page)) {
        const bool isOn = pluginValue(plugin, *first, state.shell) == "on";
        row.detail = isOn ? tr("On") : tr("Off");
        row.dot = isOn ? Color::systemGreen() : Color::tertiaryLabel();
    }
    return row;
}

// Those of a secret are two, to write it and to enter it.
std::vector<MenuRow> pluginAskRows(
    const PluginManifest &plugin, const PluginSetting &setting, const SettingsState &state, const SettingsActions &actions
) {
    const std::string id = "setting " + setting.id;
    const auto tell = [tell = actions.tellPlugin, plugin, name = setting.id](const std::string &text) {
        tell(plugin, name, text);
    };
    std::vector<MenuRow> rows;
    if (setting.kind == PluginSetting::Kind::Secret) {
        rows.push_back({.kind = Kind::Password, .id = id, .title = tr(setting.title), .enter = tell});
        rows.push_back({.kind = Kind::Button, .id = id + " save", .title = tr("Save"), .enter = tell});
    } else {
        rows.push_back(buttonRow(tr(setting.title), [tell] { tell({}); }));
        rows.back().id = id;
    }
    const auto answer = state.pluginAnswers.find(plugin.id + " " + setting.id);
    if (answer != state.pluginAnswers.end() && !answer->second) {
        rows.back().mark = MenuRow::Mark::Progress;
        rows.back().isEnabled = false;
    }
    std::string said = tr(setting.detail);
    const bool isAnswered = answer != state.pluginAnswers.end() && answer->second;
    if (isAnswered) {
        said = !answer->second->text.empty() ? tr(answer->second->text)
               : answer->second->isDone      ? tr("Done")
                                             : tr("It Could Not Be Done");
    }
    if (!said.empty()) {
        MenuRow note{.kind = Kind::Note, .id = id + " note", .title = said};
        if (isAnswered && !answer->second->isDone) {
            note.tint = Color::systemRed();
        }
        rows.push_back(std::move(note));
    }
    return rows;
}

} // namespace

std::vector<MenuSection> pluginPage(
    const SettingsState &state,
    const std::string &id,
    const std::string &page,
    const SettingsActions &actions,
    std::function<void()> back,
    std::function<void()> remove
) {
    using SettingKind = PluginSetting::Kind;
    const auto plugin = std::ranges::find(state.plugins, id, &PluginManifest::id);
    if (plugin == state.plugins.end()) {
        return {};
    }
    std::vector<MenuSection> sections;
    if (page.empty()) {
        MenuRow enabled = switchRow(
            tr("Enabled"),
            isPluginEnabled(*plugin, state.shell),
            [change = actions.changeShell, id](bool isOn) {
                change([&](ShellSettings &shell) { shell.plugins[id] = isOn; });
            }
        );
        enabled.detail = tr(plugin->description);
        sections = {backSection(tr(plugin->name), std::move(back)), {.title = "", .rows = {std::move(enabled)}}};
    } else {
        const auto of = std::ranges::find(plugin->settings, page, &PluginSetting::id);
        if (of == plugin->settings.end()) {
            return {};
        }
        sections = {backSection(tr(of->title), std::move(back))};
    }
    MenuSection own{.title = ""};
    // The pages of what is on are before the others.
    size_t lastOn = 0;
    const auto endSection = [&] {
        if (!own.rows.empty()) {
            sections.push_back(std::exchange(own, {.title = ""}));
        }
        lastOn = 0;
    };
    for (const PluginSetting &each : plugin->settings) {
        if (each.page != page) {
            continue;
        }
        if (each.kind == SettingKind::Title) {
            endSection();
            own.title = tr(each.title);
            own.detail = tr(each.detail);
            continue;
        }
        if (each.kind == SettingKind::Page) {
            MenuRow row = pluginPageRow(*plugin, each, state, actions);
            const PluginSetting *first = pageSwitch(*plugin, each);
            const bool isOn = first && pluginValue(*plugin, *first, state.shell) == "on";
            own.rows.insert(
                isOn ? own.rows.begin() + static_cast<std::ptrdiff_t>(lastOn) : own.rows.end(), std::move(row)
            );
            lastOn = isOn ? lastOn + 1 : first ? lastOn : own.rows.size();
            continue;
        }
        if (each.kind == SettingKind::Secret || each.kind == SettingKind::Button) {
            std::ranges::move(pluginAskRows(*plugin, each, state, actions), std::back_inserter(own.rows));
            continue;
        }
        const auto choose = [change = actions.changeShell, id, name = each.id](const std::string &value) {
            change([&](ShellSettings &shell) { shell.pluginValues[id][name] = value; });
        };
        const std::string value = pluginValue(*plugin, each, state.shell);
        MenuRow row;
        if (each.kind == SettingKind::Switch) {
            row = switchRow(tr(each.title), value == "on", [choose](bool isOn) {
                choose(isOn ? "on" : "off");
            });
        } else {
            std::vector<std::pair<std::string, std::string>> choices;
            for (const auto &option : each.options) {
                choices.emplace_back(tr(option.title), option.value);
            }
            row = choiceRow<std::string>(tr(each.title), choices, nameOf(choices, value, value), choose);
        }
        row.id = "setting " + each.id;
        row.detail = tr(each.detail);
        own.rows.push_back(std::move(row));
    }
    endSection();
    if (!page.empty()) {
        return sections;
    }
    MenuSection about{.title = ""};
    for (const auto &[title, value] :
         {std::pair(tr("Version"), plugin->version), std::pair(tr("Author"), plugin->author)}) {
        if (!value.empty()) {
            about.rows.push_back({.kind = Kind::Property, .id = title, .title = title, .value = value});
        }
    }
    if (isOfUser(*plugin)) {
        about.rows.push_back(buttonRow(tr("Remove Plugin…"), std::move(remove)));
    }
    if (!about.rows.empty()) {
        sections.push_back(std::move(about));
    }
    return sections;
}

std::vector<MenuSection>
removingPage(const PluginManifest &plugin, const SettingsActions &actions, std::function<void()> back) {
    return confirmationPage(
        tr("Remove “") + valid(tr(plugin.name)) + "”?",
        tr("It goes to the trash, and what was chosen of it is forgotten."),
        tr("Remove"),
        [remove = actions.removePlugin, plugin] { remove(plugin); },
        std::move(back)
    );
}

std::vector<MenuSection>
pluginOfferPage(const SettingsState &state, const SettingsActions &actions, std::function<void()> back) {
    const auto &offered = state.pluginOffer.manifest;
    if (!offered) {
        return {};
    }
    std::string warning =
        tr("A plugin is a program: it can read and change all that you can. Install only those of someone "
           "that you trust.");
    const auto before = std::ranges::find(state.plugins, offered->id, &PluginManifest::id);
    if (before != state.plugins.end()) {
        warning += tr(" It takes the place of the one that there is, version ") + before->version + ".";
    }
    auto sections = confirmationPage(
        tr("Install “") + valid(offered->name) + "”?",
        std::move(warning),
        tr("Install"),
        [install = actions.installPlugin, one = *offered] { install(one); },
        std::move(back)
    );
    MenuSection about{.title = ""};
    for (const auto &[title, value] :
         {std::pair(tr("Description"), offered->description),
          std::pair(tr("Version"), offered->version),
          std::pair(tr("Author"), offered->author)}) {
        if (!value.empty()) {
            about.rows.push_back({.kind = Kind::Property, .id = title, .title = title, .value = valid(value)});
        }
    }
    if (!about.rows.empty()) {
        sections.insert(sections.end() - 1, std::move(about));
    }
    return sections;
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
    const Color blue(0, 0.533F, 1);
    const Color gray(0.557F, 0.557F, 0.576F);
    const Color black(0.07F, 0.07F, 0.08F);
    static const std::vector<PaneLook> all{
        {Pane::WiFi, tr("Wi-Fi"), "wifi", blue, 0},
        {Pane::Bluetooth, tr("Bluetooth"), "bluetooth", blue, 0},
        {Pane::Network, tr("Network"), "own.globe", blue, 0},
        {Pane::VPN, "VPN", "own.globe.stand", blue, 0},
        {Pane::Battery, tr("Battery"), "battery.100percent", Color::systemGreen(), 0},
        {Pane::General, tr("General"), "own.gear", gray, 1},
        {Pane::Appearance, tr("Appearance"), "own.appearance", black, 1},
        {Pane::Dock, tr("Desktop & Dock"), "dock.rectangle", black, 1},
        {Pane::Display, tr("Displays"), "sun.max.fill", blue, 1},
        {Pane::Bar, tr("Menu Bar"), "switch.2", gray, 1},
        {Pane::Plugins, tr("Plugins"), "cube", Color::systemIndigo(), 1},
        {Pane::Wallpaper, tr("Wallpaper"), "own.flower", Color::systemCyan(), 1},
        {Pane::Notifications, tr("Notifications"), "own.bell.badge", Color::systemRed(), 2},
        {Pane::Sound, tr("Sound"), "speaker.wave.3.fill", Color::systemPink(), 2},
        {Pane::Focus, tr("Focus"), "moon.fill", Color::systemIndigo(), 2},
        {Pane::LockScreen, tr("Lock Screen"), "own.lock.dots", black, 3},
        {Pane::Keyboard, tr("Keyboard"), "keyboard.fill", gray, 4},
        {Pane::About, tr("About"), "own.display", gray, 0, Pane::General},
        {Pane::Updates, tr("Software Update"), "own.gear.badge", gray, 0, Pane::General},
        {Pane::Storage, tr("Storage"), "internaldrive", gray, 0, Pane::General},
        {Pane::Applications, tr("Applications"), "archivebox.fill", blue, 1, Pane::General},
        {Pane::DefaultPrograms, tr("Default Apps"), "square.grid.2x2.fill", blue, 1, Pane::General},
        {Pane::Screenshots, tr("Screenshots"), "camera.fill", gray, 1, Pane::General},
        {Pane::Language, tr("Language & Region"), "globe", blue, 2, Pane::General},
        {Pane::LoginItems, tr("Login Items"), "list.bullet", gray, 2, Pane::General},
        {Pane::Shortcuts, tr("Keyboard Shortcuts"), "button.horizontal", gray, 0, Pane::Keyboard}
    };
    return all;
}

const PaneLook &lookOf(Pane pane) {
    return *std::ranges::find(allPanes(), pane, &PaneLook::pane);
}

const char *paneText(Pane pane) {
    return pane == Pane::General
               ? tr("Manage the overall setup of this computer, such as its updates, its applications, its "
                    "language, and more.")
               : nullptr;
}

const Wallpaper *SettingsState::wallpaper() const {
    const auto found = std::ranges::find(wallpapers, appearance.wallpaper, &Wallpaper::file);
    return found == wallpapers.end() ? nullptr : &*found;
}

bool isThere(Pane pane, const SettingsState &state) {
    return pane == Pane::WiFi        ? state.network.isPresent
           : pane == Pane::Bluetooth ? state.bluetooth.isPresent
           : pane == Pane::Network
               ? state.network.isManaged && (state.network.isPresent || !state.network.wired.empty())
           : pane == Pane::VPN      ? state.network.isManaged
           : pane == Pane::Keyboard ? state.keyboard.has_value()
           : pane == Pane::Battery  ? state.battery.isPresent
           : pane == Pane::Storage  ? state.hasStorage
           : pane == Pane::Updates  ? state.updates.isPresent
                                    : true;
}

std::vector<MenuSection>
paneSections(Pane pane, const SettingsState &state, const SettingsActions &actions, const PaneViews &views) {
    std::vector<MenuSection> sections;
    if (views.header) {
        sections.push_back({.title = "", .rows = {viewRow(lookOf(pane).title, views.header)}});
    }
    const auto add = [&](std::vector<MenuSection> more) {
        std::ranges::move(more, std::back_inserter(sections));
    };
    switch (pane) {
        case Pane::WiFi:
            add(wifiSections(state, actions));
            break;
        case Pane::Bluetooth:
            add(bluetoothSections(state, actions));
            break;
        case Pane::Appearance:
            add({{.title = "", .rows = {viewRow("Liquid Glass", views.glass)}}});
            if (state.appearance.isDark) {
                auto &rows = sections.back().rows;
                rows.insert(rows.begin(), viewRow(tr("Appearance"), views.choices));
            }
            if (!state.appearance.accent.empty()) {
                add({{.title = tr("Theme"), .rows = {viewRow(tr("Accent Color"), views.accents)}}});
            }
            add(
                {{.title = tr("Windows"),
                  .rows = {switchRow(
                      tr("Tint window background with wallpaper color"),
                      state.shell.tintsWindows,
                      [change = actions.changeShell](bool isOn) {
                          change([isOn](ShellSettings &shell) { shell.tintsWindows = isOn; });
                      }
                  )}}}
            );
            sections.back().rows.front().detail = tr("In the dark, for the windows that open from then on.");
            if (state.windowSpace) {
                const auto whole = [](double points) { return static_cast<int>(std::lround(points)); };
                for (const auto &[title, view, points] :
                     {std::tuple(tr("Space between windows"), views.gaps, whole(state.windowSpace->gaps)),
                      {tr("Corner radius"), views.corners, whole(state.windowSpace->cornerRadius)},
                      {tr("Space under the menu bar"), views.underHeader, state.shell.spaceUnderHeader},
                      {tr("Space beside the Dock"), views.besideDock, state.shell.spaceBesideDock}}) {
                    sections.back().rows.push_back(sliderRow(title, view));
                    sections.back().rows.back().detail = std::to_string(points) + " pt";
                }
                if (!state.windowProblem.empty()) {
                    sections.back().rows.push_back(problemRow(state.windowProblem));
                }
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
            // The pane has its name already, and the list is a table.
            sound.front().rows.clear();
            if (views.list) {
                sound.at(1).rows = {viewRow(tr("Output"), views.list)};
            }
            std::erase_if(sound, [](const MenuSection &each) { return each.rows.empty(); });
            add(std::move(sound));
            add(mixerSections(state, actions, views));
            break;
        }
        case Pane::Display: {
            MenuSection looks{.title = ""};
            if (state.screen) {
                looks.rows.push_back(viewRow(tr("Resolution"), views.list));
            }
            if (!state.screenProblem.empty()) {
                looks.rows.push_back(problemRow(state.screenProblem));
            }
            MenuSection light{.title = ""};
            if (state.brightness) {
                light.rows.push_back(sliderRow(tr("Brightness"), views.slider));
            }
            add({std::move(looks), std::move(light), nightShiftSection(state, actions, views)});
            std::erase_if(sections, [](const MenuSection &each) { return each.rows.empty(); });
            break;
        }
        case Pane::Notifications:
            add(notificationSections(state, actions));
            break;
        case Pane::Wallpaper:
            if (!state.appearance.wallpaper.empty()) {
                add({{.title = "", .rows = {lockWallpaperRow(state, actions)}}});
            }
            if (views.moving) {
                add(
                    {{.title = tr("Dynamic Wallpapers"),
                      .rows = {viewRow(tr("Dynamic Wallpapers"), views.moving)}}}
                );
                sections.back().rows.front().isBare = true;
            }
            add({{.title = tr("Pictures"), .rows = {viewRow(tr("Pictures"), views.choices)}}});
            sections.back().rows.front().isBare = true;
            break;
        case Pane::Bar:
            add(barSections(state, actions, views));
            break;
        case Pane::Plugins:
            add(pluginSections(state, actions));
            break;
        case Pane::Dock:
            add(dockSections(state, actions, views));
            break;
        case Pane::LockScreen:
            add(
                {{.title = "", .rows = {idleRow(state, actions)}},
                 {.title = "", .rows = {buttonRow(tr("Lock Now"), [say = actions.say] { say("lock"); })}}}
            );
            break;
        case Pane::Battery:
            add(batterySections(state, actions));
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
        case Pane::VPN:
            add(tunnelSections(state, actions));
            break;
        case Pane::Focus:
            add(
                {{.title = "",
                  .rows = {
                      {.id = "quiet",
                       .title = tr("Do Not Disturb"),
                       .value = state.shell.quiet
                                    ? quietText(*state.shell.quiet, morphglass::currentCalendarDate())
                                    : "",
                       .icon = "moon.fill",
                       .tile = lookOf(pane).color,
                       .tileSide = 26,
                       .isPage = true,
                       .action = actions.openFocus}
                  }}}
            );
            break;
        case Pane::General:
            add(linkSections(pane, state, actions));
            break;
        case Pane::Storage:
            // It is a window of its own.
            break;
        case Pane::Language:
            add({languageSection(actions)});
            break;
        case Pane::Keyboard:
            add(keyboardSections(state, actions, views));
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
            MenuSection parts{.title = ""};
            MenuSection system{.title = tr("System")};
            const auto tell = [](MenuSection &to, const char *title, const std::string &value) {
                // Not every processor tells its name.
                if (!value.empty()) {
                    to.rows.push_back({.kind = Kind::Property, .id = title, .title = title, .value = value});
                }
            };
            tell(parts, tr("Name"), state.computer.name);
            tell(parts, tr("Processor"), state.computer.processor);
            tell(parts, tr("Memory"), state.computer.memory);
            tell(system, tr("System"), state.computer.system);
            tell(system, tr("Kernel"), state.computer.kernel);
            for (MenuSection *each : {&parts, &system}) {
                if (!each->rows.empty()) {
                    add({std::move(*each)});
                }
            }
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
        auto sections = paneSections(look.pane, state, actions);
        // What is in the pages that open from it is found at the row that opens them.
        if (look.pane == Pane::Bar) {
            for (const MenuRow &row : clockRows(state, actions)) {
                if (has(row.title)) {
                    hits.push_back({.pane = look.pane, .row = "clock", .title = row.title});
                }
            }
        }
        for (const MenuSection &section : sections) {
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
