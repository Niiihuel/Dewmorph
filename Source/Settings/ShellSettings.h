//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "ControlCenter/ControlLayout.h"
#include "Morphglass/Views/Dock/Dock.h"
#include "Plugins/PluginTypes.h"
#include "Notifications/CenterWidgets.h"
#include "Screenshots/CaptureOptions.h"
#include "Services/Kept.h"
#include "Status/StatusMenus.h"
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace dewmorph {

// How the user has the Dock.
struct DockSettings {
    // Less than the 64 of a Mac, which has larger screens.
    static constexpr int usualSize = 48;
    static constexpr int leastSize = 16;
    static constexpr int mostSize = 128;

    bool isShown = true;
    // By the files of their entries. Nothing until the first time, when the shell chooses them.
    std::optional<std::vector<std::string>> applications{};
    // The side of an icon.
    int size = usualSize;
    // What one has under the pointer, which is used when it is magnified.
    int magnifiedSize = mostSize;
    bool isMagnified = false;
    // It goes away while it is not used, and the windows have its place.
    bool hides = false;
    morphglass::DockEdge edge = morphglass::DockEdge::Bottom;

    bool operator==(const DockSettings &) const = default;
};

// What the shell keeps and the settings change too, which are another program. The file that it is kept in is
// what both of them follow.
struct ShellSettings {
    static constexpr int usualIdleMinutes = 5;

    // None once its time has come.
    Quiet quiet{};
    // From the windows to the header and to the Dock, in points.
    static constexpr int mostWindowSpace = 32;
    int spaceUnderHeader = 6;
    int spaceBesideDock = 6;
    // From 0 for clear to 100.
    int glassTint = usualGlassTint;
    bool isNightShift = false;
    // How warm it is, from 1 to 100.
    int nightShiftStrength = 50;
    // On and off by itself at these minutes of the day, and not only when the user says so.
    bool isNightShiftScheduled = false;
    int nightShiftStart = 22 * 60;
    int nightShiftEnd = 7 * 60;
    // As the user left it, for the next time.
    bool isBluetoothOff = false;
    // The header goes away while it is not used, and the windows have its place.
    bool hidesHeader = false;
    // Behind the header, and behind the tiles of the Control Center. A Mac has neither until they are asked
    // for.
    bool hasHeaderBackground = false;
    bool hasControlsBackground = false;
    // The widgets, in place of the white or the black of those of a Mac.
    bool hasGlassWidgets = false;
    // All of the applications over the whole screen, as up to macOS 15, and not in the window of 27.
    bool usesLaunchpad = false;
    // In a list and not in a grid, in that window.
    bool listsApplications = false;
    // Dark at night and light by day.
    bool isAutomatic = false;
    // The windows have a little of the color of the wallpaper in the dark.
    bool tintsWindows = true;
    // The picture of the lock screen and of the login screen, or empty for that of the desktop, as in a Mac.
    std::string lockWallpaper{};
    // What the shell speaks, "es", or empty for that of the system.
    std::string language{};
    // The welcome was already gone through.
    bool isWelcomed = false;
    // What was chosen there to be installed, until the shell does it: the packages, with a colon between
    // them.
    std::string wantedPackages{};
    ControlLayout layout{};
    CenterLayout center{};
    CaptureOptions capture{};
    // Without the user, until the screen is locked and goes off.
    int idleMinutes = usualIdleMinutes;
    // The programs whose notifications are not seen as they come.
    std::set<std::string> silent{};
    // Whether it looks for updates by itself.
    bool checksUpdates = true;
    // How many the last look found. Who looks keeps it, and not this.
    size_t updates = 0;
    // Explicit user enable/disable overrides by plugin id.
    std::map<std::string, bool> plugins{};
    // What was chosen of each of them, by its id.
    std::map<std::string, PluginValues> pluginValues{};
    DockSettings dock{};

    bool operator==(const ShellSettings &) const = default;
};

bool isPluginEnabled(const PluginManifest &manifest, const ShellSettings &settings);

// What was chosen, or what it is until something is.
std::string
pluginValue(const PluginManifest &manifest, const PluginSetting &setting, const ShellSettings &settings);

ShellSettings keptShellSettings(const std::filesystem::path &folder = keptFolder());

// Only what is not as before: the other program may have changed the rest meanwhile.
void keep(
    const ShellSettings &now, const ShellSettings &before, const std::filesystem::path &folder = keptFolder()
);

} // namespace dewmorph
