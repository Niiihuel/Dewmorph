//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Appearance/AppearanceService.h"
#include "Applications/ApplicationService.h"
#include "Applications/PackageService.h"
#include "Plugins/PluginInstaller.h"
#include "Settings/Keyboard.h"
#include "Settings/ScreenSize.h"
#include "Settings/Programs.h"
#include "Settings/ShellSettings.h"
#include "Status/StatusMenus.h"
#include "Updates/ReleaseNotes.h"
#include "Updates/UpdateService.h"
#include "Windows/WindowSpace.h"
#include <array>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace dewmorph {

class NotesView;

// What the settings are divided in, as those of a Mac.
enum class Pane : uint8_t {
    WiFi,
    Bluetooth,
    Network,
    VPN,
    Battery,
    General,
    Appearance,
    Dock,
    Display,
    Bar,
    Plugins,
    Wallpaper,
    Notifications,
    Sound,
    Focus,
    LockScreen,
    Keyboard,
    // In General.
    About,
    Updates,
    Storage,
    Applications,
    DefaultPrograms,
    Screenshots,
    Language,
    LoginItems,
    // In the keyboard.
    Shortcuts
};

struct PaneLook {
    Pane pane;
    const char *title;
    const char *symbol;
    morphglass::Color color;
    // Those of a group are together, in the list or in the pane that they are in.
    int group = 0;
    // The one that it opens from, if it is not in the list.
    std::optional<Pane> parent{};
};

// In the order of the list.
const std::vector<PaneLook> &allPanes();

const PaneLook &lookOf(Pane pane);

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
    // None where the shell does not know that of the compositor, nor can change it.
    std::optional<WindowSpace> windowSpace{};
    std::string windowProblem{};
    std::vector<Wallpaper> wallpapers{};
    std::vector<NotifyingProgram> programs{};
    // The keys of each word of the shell.
    std::map<std::string, std::string> shortcuts{};
    // The word whose keys are being typed, or none, and what was wrong with the last ones of a word.
    std::string typed{};
    std::pair<std::string, std::string> refused{};
    Computer computer{};
    // Whether the program that tells what takes room in the disk is installed.
    bool hasStorage = false;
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
    std::vector<PluginManifest> plugins{};
    // The last one that was brought, until it is installed.
    PluginOffer pluginOffer{};
    // What a plugin answered to a button or a secret of its settings, by "PLUGIN SETTING". None while it works.
    std::map<std::string, std::optional<PluginAnswer>> pluginAnswers{};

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
    // One of those that are in another.
    std::function<void(Pane pane)> openPane{};
    std::function<void()> openStorage{};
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
    std::function<void(const WindowShape &change)> changeWindows{};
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
    std::function<void(const std::string &name)> openWired{};
    std::function<void()> openClock{};
    std::function<void()> openFocus{};
    std::function<void()> openInputs{};
    std::function<void(const std::string &name)> openProgram{};
    std::function<void(const std::string &id)> openPlugin{};
    // A page of its settings.
    std::function<void(const std::string &id, const std::string &page)> openPluginPage{};
    std::function<void(const PluginManifest &plugin, const std::string &setting, const std::string &text)>
        tellPlugin{};
    // Asks for its file.
    std::function<void()> addPlugin{};
    std::function<void(const PluginManifest &offered)> installPlugin{};
    std::function<void(const PluginManifest &plugin)> removePlugin{};
};

// What a pane has besides its rows, while it is open.
struct PaneViews {
    // Its icon, its name and what it is for.
    std::shared_ptr<morphglass::View> header{};
    std::shared_ptr<morphglass::View> slider{};
    // Two of them in a row.
    std::shared_ptr<morphglass::View> sliders{};
    std::shared_ptr<morphglass::View> choices{};
    // The wallpapers that move.
    std::shared_ptr<morphglass::View> moving{};
    std::shared_ptr<morphglass::View> accents{};
    // The sizes of the screen, or where the sound can go.
    std::shared_ptr<morphglass::View> list{};
    std::shared_ptr<morphglass::View> controls{};
    std::shared_ptr<morphglass::View> progress{};
    std::shared_ptr<morphglass::View> search{};
    std::shared_ptr<morphglass::View> glass{};
    // Of the windows: the space around them, and their corners.
    std::shared_ptr<morphglass::View> gaps{};
    std::shared_ptr<morphglass::View> corners{};
    std::shared_ptr<morphglass::View> underHeader{};
    std::shared_ptr<morphglass::View> besideDock{};
    // Of the warm colors of the screen: how warm, and when they begin and end.
    std::shared_ptr<morphglass::View> strength{};
    std::shared_ptr<morphglass::View> start{};
    std::shared_ptr<morphglass::View> end{};
    // Of the sound: the volume of the microphone, and those of the applications by their names.
    std::shared_ptr<morphglass::View> input{};
    std::map<std::string, std::shared_ptr<morphglass::View>> applications{};
};

// Whether the computer has what it is about.
bool isThere(Pane pane, const SettingsState &state);

// What it is for, of those that tell it over their rows, or nothing.
const char *paneText(Pane pane);

// How often a key repeats and how long until it does, of those that the settings have: the slowest first, and
// the first rate is none.
inline constexpr std::array keyRates{0, 12, 18, 25, 33, 40, 50, 60};
inline constexpr std::array keyDelays{900, 750, 600, 450, 350, 200};

// From 0 to 1, where the nearest one is among them.
double partOf(std::span<const int> values, int value);

int valueAt(std::span<const int> values, double part);

// Of the slider of the Dock: nothing when it is not magnified.
double magnifiedPart(const DockSettings &dock);

void magnify(DockSettings &dock, double part);

std::vector<MenuSection> paneSections(
    Pane pane, const SettingsState &state, const SettingsActions &actions, const PaneViews &views = {}
);

std::vector<MenuSection>
wiredPage(const WiredLink &link, const SettingsActions &actions, std::function<void()> back);

std::vector<MenuSection>
clockPage(const SettingsState &state, const SettingsActions &actions, std::function<void()> back);

std::vector<MenuSection>
focusPage(const SettingsState &state, const SettingsActions &actions, std::function<void()> back);

std::vector<MenuSection>
inputsPage(const SettingsState &state, const SettingsActions &actions, std::function<void()> back);

// How the notifications of a program are seen.
std::vector<MenuSection> programPage(
    const SettingsState &state,
    const std::string &name,
    const SettingsActions &actions,
    std::function<void()> back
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

// Of a plugin: whether it is on, what its author lets the user choose and where it comes from. Of one of its
// pages, only what is in that.
std::vector<MenuSection> pluginPage(
    const SettingsState &state,
    const std::string &id,
    const std::string &page,
    const SettingsActions &actions,
    std::function<void()> back,
    std::function<void()> remove
);

std::vector<MenuSection> removingPage(
    const PluginManifest &plugin, const SettingsActions &actions, std::function<void()> back
);

// Before the one that was brought is installed.
std::vector<MenuSection>
pluginOfferPage(const SettingsState &state, const SettingsActions &actions, std::function<void()> back);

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
