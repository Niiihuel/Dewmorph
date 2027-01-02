//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/ShellSettings.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Updates/UpdateService.h"
#include <algorithm>
#include <sstream>

namespace dewmorph {
namespace {

constexpr const char *quietName = "DoNotDisturbUntil";
constexpr const char *nightShiftName = "NightShift";
constexpr const char *nightStrengthName = "NightShiftStrength";
constexpr const char *nightScheduledName = "NightShiftScheduled";
constexpr const char *headerSpaceName = "HeaderSpace";
constexpr const char *dockSpaceName = "DockSpace";
// One more than the minute, for the first one of the day not to be as none. The same with the space.
constexpr const char *nightStartName = "NightShiftStart";
constexpr const char *nightEndName = "NightShiftEnd";
constexpr const char *bluetoothName = "BluetoothOff";
constexpr const char *headerName = "HidesHeader";
constexpr const char *headerBackgroundName = "HeaderBackground";
constexpr const char *controlsBackgroundName = "ControlCenterBackground";
constexpr const char *glassWidgetsName = "GlassWidgets";
constexpr const char *launchpadName = "Launchpad";
constexpr const char *lockWallpaperName = "LockWallpaper";
constexpr const char *applicationListName = "ApplicationList";
constexpr const char *noTintName = "NoWindowTint";
constexpr const char *automaticName = "AutomaticAppearance";
constexpr const char *languageName = "Language";
constexpr const char *welcomedName = "Welcomed";
constexpr const char *packagesName = "WantedPackages";
constexpr const char *idleName = "IdleMinutes";
constexpr const char *silentName = "SilentPrograms";
constexpr const char *noUpdatesName = "UpdatesByHand";
constexpr const char *noDockName = "NoDock";
constexpr const char *dockApplicationsName = "DockApplications";
constexpr const char *dockSizeName = "DockSize";
constexpr const char *dockMagnifiedSizeName = "DockMagnifiedSize";
constexpr const char *dockMagnifiesName = "DockMagnifies";
constexpr const char *dockHidesName = "DockHides";
constexpr const char *dockEdgeName = "DockEdge";
constexpr const char *pluginsName = "PluginStates";
constexpr const char *pluginValuesName = "PluginValues";

DockSettings keptDock(const std::filesystem::path &folder) {
    const auto side = [&](const char *name, int otherwise) {
        const int64_t size = kept(name, folder);
        return size ? static_cast<int>(
                          std::clamp<int64_t>(size, DockSettings::leastSize, DockSettings::mostSize)
                      )
                    : otherwise;
    };
    DockSettings dock{
        .isShown = kept(noDockName, folder) == 0,
        .size = side(dockSizeName, DockSettings::usualSize),
        .magnifiedSize = side(dockMagnifiedSizeName, DockSettings::mostSize),
        .isMagnified = kept(dockMagnifiesName, folder) != 0,
        .hides = kept(dockHidesName, folder) != 0,
        .edge = static_cast<morphglass::DockEdge>(std::clamp<int64_t>(kept(dockEdgeName, folder), 0, 2))
    };
    // There is always one of these after each, to tell a Dock without any from none yet.
    if (std::istringstream names(keptText(dockApplicationsName, folder)); names.peek() != EOF) {
        dock.applications.emplace();
        for (std::string name; std::getline(names, name, ';');) {
            if (!name.empty()) {
                dock.applications->push_back(name);
            }
        }
    }
    return dock;
}

void keepDock(const DockSettings &now, const DockSettings &before, const std::filesystem::path &folder) {
    if (now.isShown != before.isShown) {
        keep(noDockName, !now.isShown, folder);
    }
    if (now.applications != before.applications) {
        std::string names = ";";
        for (const std::string &name : now.applications.value_or(std::vector<std::string>())) {
            names += name + ";";
        }
        keep({}, folder, {{dockApplicationsName, names}});
    }
    if (now.size != before.size) {
        keep(dockSizeName, now.size, folder);
    }
    if (now.magnifiedSize != before.magnifiedSize) {
        keep(dockMagnifiedSizeName, now.magnifiedSize, folder);
    }
    if (now.isMagnified != before.isMagnified) {
        keep(dockMagnifiesName, now.isMagnified, folder);
    }
    if (now.hides != before.hides) {
        keep(dockHidesName, now.hides, folder);
    }
    if (now.edge != before.edge) {
        keep(dockEdgeName, static_cast<int64_t>(now.edge), folder);
    }
}

} // namespace

ShellSettings keptShellSettings(const std::filesystem::path &folder) {
    ShellSettings settings{
        .isNightShift = kept(nightShiftName, folder) != 0,
        .isBluetoothOff = kept(bluetoothName, folder) != 0,
        .hidesHeader = kept(headerName, folder) != 0,
        .hasHeaderBackground = kept(headerBackgroundName, folder) != 0,
        .hasControlsBackground = kept(controlsBackgroundName, folder) != 0,
        .hasGlassWidgets = kept(glassWidgetsName, folder) != 0,
        .usesLaunchpad = kept(launchpadName, folder) != 0,
        .listsApplications = kept(applicationListName, folder) != 0,
        .isAutomatic = kept(automaticName, folder) != 0,
        .tintsWindows = kept(noTintName, folder) == 0,
        .lockWallpaper = keptText(lockWallpaperName, folder),
        .language = keptText(languageName, folder),
        .isWelcomed = kept(welcomedName, folder) != 0,
        .wantedPackages = keptText(packagesName, folder),
        .layout = keptControlLayout(folder),
        .center = keptCenterLayout(folder),
        .capture = keptCaptureOptions(folder),
        .checksUpdates = kept(noUpdatesName, folder) == 0,
        .updates = static_cast<size_t>(std::max<int64_t>(kept(updatesFoundName, folder), 0)),
        .dock = keptDock(folder)
    };
    const std::chrono::local_seconds quiet{std::chrono::seconds(kept(quietName, folder))};
    if (quiet > morphglass::currentCalendarDate()) {
        settings.quiet = quiet;
    }
    // Never without an end: the picture of an idle screen stays in it.
    if (const int64_t minutes = kept(idleName, folder); minutes > 0) {
        settings.idleMinutes = static_cast<int>(std::min<int64_t>(minutes, 60));
    }
    settings.glassTint = keptGlassTint(folder);
    settings.isNightShiftScheduled = kept(nightScheduledName, folder) != 0;
    if (const int64_t strength = kept(nightStrengthName, folder); strength > 0) {
        settings.nightShiftStrength = static_cast<int>(std::min<int64_t>(strength, 100));
    }
    for (const auto &[name, space] :
         {std::pair(headerSpaceName, &settings.spaceUnderHeader), {dockSpaceName, &settings.spaceBesideDock}}) {
        if (const int64_t given = kept(name, folder); given > 0) {
            *space = static_cast<int>(std::min<int64_t>(given - 1, ShellSettings::mostWindowSpace));
        }
    }
    for (const auto &[name, minute] :
         {std::pair(nightStartName, &settings.nightShiftStart), {nightEndName, &settings.nightShiftEnd}}) {
        if (const int64_t given = kept(name, folder); given > 0 && given <= 24 * 60) {
            *minute = static_cast<int>(given - 1);
        }
    }
    std::istringstream silent(keptText(silentName, folder));
    for (std::string name; std::getline(silent, name);) {
        settings.silent.insert(name);
    }
    std::istringstream plugins(keptText(pluginsName, folder));
    for (std::string line; std::getline(plugins, line);) {
        if (line.size() > 1 && (line.front() == '+' || line.front() == '-')) {
            settings.plugins[line.substr(1)] = line.front() == '+';
        }
    }
    // The plugin and the setting have no spaces, and the value may.
    std::istringstream values(keptText(pluginValuesName, folder));
    for (std::string line; std::getline(values, line);) {
        std::istringstream words(line);
        std::string plugin;
        std::string setting;
        std::string value;
        if (words >> plugin >> setting && words.get() == ' ' && std::getline(words, value)) {
            settings.pluginValues[plugin][setting] = value;
        }
    }
    return settings;
}

bool isPluginEnabled(const PluginManifest &manifest, const ShellSettings &settings) {
    const auto found = settings.plugins.find(manifest.id);
    return found != settings.plugins.end() ? found->second : manifest.enabledByDefault;
}

std::string
pluginValue(const PluginManifest &manifest, const PluginSetting &setting, const ShellSettings &settings) {
    const auto plugin = settings.pluginValues.find(manifest.id);
    if (plugin != settings.pluginValues.end()) {
        const auto value = plugin->second.find(setting.id);
        if (value != plugin->second.end() && setting.takes(value->second)) {
            return value->second;
        }
    }
    return setting.value;
}

void keep(const ShellSettings &now, const ShellSettings &before, const std::filesystem::path &folder) {
    if (now.quiet != before.quiet) {
        keep(quietName, now.quiet ? now.quiet->time_since_epoch().count() : 0, folder);
    }
    if (now.isNightShift != before.isNightShift) {
        keep(nightShiftName, now.isNightShift, folder);
    }
    if (now.spaceUnderHeader != before.spaceUnderHeader) {
        keep(headerSpaceName, now.spaceUnderHeader + 1, folder);
    }
    if (now.spaceBesideDock != before.spaceBesideDock) {
        keep(dockSpaceName, now.spaceBesideDock + 1, folder);
    }
    if (now.glassTint != before.glassTint) {
        keepGlassTint(now.glassTint, folder);
    }
    if (now.nightShiftStrength != before.nightShiftStrength) {
        keep(nightStrengthName, now.nightShiftStrength, folder);
    }
    if (now.isNightShiftScheduled != before.isNightShiftScheduled) {
        keep(nightScheduledName, now.isNightShiftScheduled, folder);
    }
    if (now.nightShiftStart != before.nightShiftStart) {
        keep(nightStartName, now.nightShiftStart + 1, folder);
    }
    if (now.nightShiftEnd != before.nightShiftEnd) {
        keep(nightEndName, now.nightShiftEnd + 1, folder);
    }
    if (now.isBluetoothOff != before.isBluetoothOff) {
        keep(bluetoothName, now.isBluetoothOff, folder);
    }
    if (now.hidesHeader != before.hidesHeader) {
        keep(headerName, now.hidesHeader, folder);
    }
    if (now.hasHeaderBackground != before.hasHeaderBackground) {
        keep(headerBackgroundName, now.hasHeaderBackground, folder);
    }
    if (now.hasControlsBackground != before.hasControlsBackground) {
        keep(controlsBackgroundName, now.hasControlsBackground, folder);
    }
    if (now.hasGlassWidgets != before.hasGlassWidgets) {
        keep(glassWidgetsName, now.hasGlassWidgets, folder);
    }
    if (now.usesLaunchpad != before.usesLaunchpad) {
        keep(launchpadName, now.usesLaunchpad, folder);
    }
    if (now.listsApplications != before.listsApplications) {
        keep(applicationListName, now.listsApplications, folder);
    }
    if (now.tintsWindows != before.tintsWindows) {
        keep(noTintName, !now.tintsWindows, folder);
    }
    if (now.lockWallpaper != before.lockWallpaper) {
        keep({}, folder, {{lockWallpaperName, now.lockWallpaper}});
    }
    if (now.isAutomatic != before.isAutomatic) {
        keep(automaticName, now.isAutomatic, folder);
    }
    if (now.language != before.language) {
        keep({}, folder, {{languageName, now.language}});
    }
    if (now.isWelcomed != before.isWelcomed) {
        keep(welcomedName, now.isWelcomed, folder);
    }
    if (now.wantedPackages != before.wantedPackages) {
        keep({}, folder, {{packagesName, now.wantedPackages}});
    }
    if (now.center != before.center) {
        keep(now.center, folder);
    }
    if (now.layout != before.layout) {
        keep(now.layout, folder);
    }
    if (now.capture != before.capture) {
        keep(now.capture, folder);
    }
    if (now.idleMinutes != before.idleMinutes) {
        keep(idleName, now.idleMinutes, folder);
    }
    if (now.checksUpdates != before.checksUpdates) {
        keep(noUpdatesName, !now.checksUpdates, folder);
    }
    keepDock(now.dock, before.dock, folder);
    if (now.silent != before.silent) {
        std::string names;
        for (const std::string &name : now.silent) {
            names += name + "\n";
        }
        keep({}, folder, {{silentName, names}});
    }
    if (now.plugins != before.plugins) {
        std::string lines;
        for (const auto &[id, enabled] : now.plugins) {
            lines += (enabled ? "+" : "-") + id + "\n";
        }
        keep({}, folder, {{pluginsName, lines}});
    }
    if (now.pluginValues != before.pluginValues) {
        std::string lines;
        for (const auto &[plugin, values] : now.pluginValues) {
            for (const auto &[setting, value] : values) {
                lines += plugin + " " + setting + " " + value + "\n";
            }
        }
        keep({}, folder, {{pluginValuesName, lines}});
    }
}

} // namespace dewmorph
