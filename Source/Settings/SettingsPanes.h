//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Appearance/AppearanceService.h"
#include "Settings/ShellSettings.h"
#include "Status/StatusMenus.h"
#include <array>
#include <map>
#include <string>
#include <vector>

namespace dewmorph {

// What the settings are divided in, in the order of their tiles.
enum class Pane : uint8_t {
    WiFi,
    Bluetooth,
    Appearance,
    Sound,
    Display,
    Notifications,
    Wallpaper,
    Bar,
    LockScreen,
    Battery,
    Screenshots,
    Shortcuts,
    About
};

struct PaneLook {
    Pane pane;
    const char *title;
    const char *symbol;
    morphglass::Color color;
    // As two tiles.
    bool isWide = false;
};

const std::vector<PaneLook> &allPanes();

// A program that has told something.
struct NotifyingProgram {
    std::string name;
    std::shared_ptr<const morphglass::Image> icon{};
};

struct SettingsState {
    NetworkState network{};
    BluetoothState bluetooth{};
    AudioState audio{};
    std::optional<double> brightness{};
    BatteryState battery{};
    Appearance appearance{};
    ShellSettings shell{};
    std::vector<Wallpaper> wallpapers{};
    std::vector<NotifyingProgram> programs{};
    // The keys of each word of the shell.
    std::map<std::string, std::string> shortcuts{};
    // The word whose keys are being typed, or none, and what was wrong with the last ones of a word.
    std::string typed{};
    std::pair<std::string, std::string> refused{};
    Computer computer{};

    // The one on the desktop, or null.
    const Wallpaper *wallpaper() const;
};

struct SettingsActions {
    // Of the menus of the header that are here too.
    StatusActions status{};
    std::function<void(const std::function<void(Appearance &)> &edit)> changeAppearance{};
    std::function<void(const std::function<void(ShellSettings &)> &edit)> changeShell{};
    // A word for the shell, as those of the keys.
    std::function<void(const std::string &word)> say{};
    std::function<void(std::function<void(const std::filesystem::path &folder)> chosen)> chooseFolder{};
    // The next keys are for this word, or for none.
    std::function<void(const std::string &word)> typeShortcut{};
    std::function<void(const std::string &network)> openNetwork{};
    std::function<void(const std::string &device)> openDevice{};
    std::function<void()> openHealth{};
};

// What a pane has besides its rows, while it is open.
struct PaneViews {
    std::shared_ptr<morphglass::View> preview{};
    std::shared_ptr<morphglass::View> slider{};
    std::shared_ptr<morphglass::View> choices{};
    std::shared_ptr<morphglass::View> accents{};
};

// Whether the computer has what it is about.
bool isThere(Pane pane, const SettingsState &state);

// What its tile says that it is at, or nothing.
std::string stateText(Pane pane, const SettingsState &state);

std::vector<MenuSection> paneSections(
    Pane pane, const SettingsState &state, const SettingsActions &actions, const PaneViews &views = {}
);

// A row that has what is looked for.
struct SettingsHit {
    Pane pane;
    // None for the pane itself.
    std::string row{};
    std::string title{};
};

std::vector<SettingsHit>
findSettings(const std::string &text, const SettingsState &state, const SettingsActions &actions);

} // namespace dewmorph
