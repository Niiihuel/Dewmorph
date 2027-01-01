//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Appearance/AppearanceService.h"
#include "Applications/ApplicationService.h"
#include "Applications/PackageService.h"
#include "Settings/Keyboard.h"
#include "Settings/ScreenSize.h"
#include "Settings/Programs.h"
#include "Settings/ShellSettings.h"
#include "Status/StatusMenus.h"
#include "Updates/ReleaseNotes.h"
#include "Updates/UpdateService.h"
#include <array>
#include <map>
#include <string>
#include <vector>

namespace dewmorph {

class NotesView;

// What the settings are divided in, in the order of their tiles.
enum class Pane : uint8_t {
    WiFi,
    Bluetooth,
    Network,
    Appearance,
    Sound,
    Display,
    Notifications,
    Wallpaper,
    Bar,
    LockScreen,
    Battery,
    Screenshots,
    Language,
    Keyboard,
    Shortcuts,
    Applications,
    DefaultPrograms,
    LoginItems,
    Updates,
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
    UpdatesState updates{};
    // Of the last update that the user wanted to know of.
    UpdateNotes notes{};
    // None where it cannot be changed from here.
    std::optional<Keyboard> keyboard{};
    std::vector<LayoutName> layoutNames{};
    std::string keyboardProblem{};
    // None where its size cannot be changed from here.
    std::optional<Screen> screen{};
    std::string screenProblem{};
    std::vector<DefaultProgram> defaultPrograms{};
    std::vector<LoginItem> loginItems{};
    // Those that may be one, once they are asked for.
    std::vector<Application> applications{};
    std::string tunnelProblem{};
    PackagesState packages{};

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
    std::function<void()> openWelcome{};
    std::function<void(std::function<void(const std::filesystem::path &folder)> chosen)> chooseFolder{};
    // The next keys are for this word, or for none.
    std::function<void(const std::string &word)> typeShortcut{};
    std::function<void(const std::string &network)> openNetwork{};
    std::function<void(const std::string &device)> openDevice{};
    std::function<void()> openHealth{};
    std::function<void()> checkUpdates{};
    std::function<void()> installUpdates{};
    // Those of the system.
    std::function<void()> openUpdates{};
    std::function<void(const std::string &name)> openUpdate{};
    std::function<void(const Update &update)> askNotes{};
    std::function<void(const std::function<void(Keyboard &)> &edit)> changeKeyboard{};
    std::function<void(const KeyboardLayout &layout)> openLayout{};
    // Of all that is on the screen.
    std::function<void(double scale)> setScale{};
    // Those that can be added, or the ones of a language.
    std::function<void(const std::string &language)> openLayouts{};
    std::function<void(const std::string &title, const std::string &id)> setDefaultProgram{};
    std::function<void(const std::string &id, bool isOn)> setLoginItem{};
    std::function<void(const std::string &application)> addLoginItem{};
    std::function<void()> findApplications{};
    std::function<void()> openApplications{};
    // Those that can be removed and installed, once they are asked for.
    std::function<void()> readPackages{};
    std::function<void(const std::string &text)> findPackages{};
    std::function<void(const Package &package)> askPackage{};
    std::function<void(const Package &package)> changePackage{};
    std::function<void(const std::string &application)> openApplication{};
    std::function<void(const Package &package)> openPackage{};
    std::function<void(const std::string &name, bool isOn)> setWired{};
    std::function<void(const std::string &path, bool isOn)> setTunnel{};
    std::function<void(const std::string &path, const std::string &user)> setTunnelUser{};
    std::function<void(const std::string &path, const std::string &password)> setTunnelPassword{};
    std::function<void(const std::string &path)> removeTunnel{};
    std::function<void()> addTunnel{};
    std::function<void(const std::string &path)> openTunnel{};
    // How the network with those settings gets its address.
    std::function<void(const std::string &settings)> openAddresses{};
};

// What a pane has besides its rows, while it is open.
struct PaneViews {
    std::shared_ptr<morphglass::View> preview{};
    std::shared_ptr<morphglass::View> slider{};
    std::shared_ptr<morphglass::View> choices{};
    std::shared_ptr<morphglass::View> accents{};
    std::shared_ptr<morphglass::View> sizes{};
    std::shared_ptr<morphglass::View> progress{};
    std::shared_ptr<morphglass::View> search{};
};

// Whether the computer has what it is about.
bool isThere(Pane pane, const SettingsState &state);

// What its tile says that it is at, or nothing.
std::string stateText(Pane pane, const SettingsState &state);

std::vector<MenuSection> paneSections(
    Pane pane, const SettingsState &state, const SettingsActions &actions, const PaneViews &views = {}
);

// Of one that the user has, while there are others.
std::vector<MenuSection> layoutPage(
    const SettingsState &state,
    const KeyboardLayout &layout,
    const SettingsActions &actions,
    std::function<void()> back
);

// Those of a language, or a page for each language that has several.
std::vector<MenuSection> layoutsPage(
    const SettingsState &state,
    const std::string &language,
    const SettingsActions &actions,
    std::function<void()> back
);

std::vector<MenuSection> applicationsPage(
    const std::vector<Application> &all, const SettingsActions &actions, std::function<void()> back
);

// Of an application, or none once it is not there.
std::vector<MenuSection> packagePage(
    const PackagesState &state,
    const std::string &name,
    const SettingsActions &actions,
    std::function<void()> back,
    std::function<void()> remove
);

std::vector<MenuSection> removingPage(
    const PackagesState &state,
    const std::string &name,
    const SettingsActions &actions,
    std::function<void()> back
);

std::vector<MenuSection> tunnelPage(
    const Tunnel &tunnel,
    const SettingsActions &actions,
    std::function<void()> back,
    std::function<void()> remove
);

std::vector<MenuSection>
removingPage(const Tunnel &tunnel, const SettingsActions &actions, std::function<void()> back);

// Of what neither is an application nor comes from Dewmorph.
std::vector<MenuSection>
updatesPage(const SettingsState &state, const SettingsActions &actions, std::function<void()> back);

// The one of this name, or Dewmorph as it is installed when there is none of it. None for any other.
std::optional<Update> updateOf(const SettingsState &state, const std::string &name);

// What an update is and what changes with it, which `notes` shows.
std::vector<MenuSection> updatePage(
    const SettingsState &state,
    const std::string &name,
    const SettingsActions &actions,
    const std::shared_ptr<NotesView> &notes,
    std::function<void()> back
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
