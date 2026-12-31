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
constexpr const char *bluetoothName = "BluetoothOff";
constexpr const char *headerName = "HidesHeader";
constexpr const char *automaticName = "AutomaticAppearance";
constexpr const char *languageName = "Language";
constexpr const char *welcomedName = "Welcomed";
constexpr const char *packagesName = "WantedPackages";
constexpr const char *idleName = "IdleMinutes";
constexpr const char *silentName = "SilentPrograms";
constexpr const char *noUpdatesName = "UpdatesByHand";

} // namespace

ShellSettings keptShellSettings(const std::filesystem::path &folder) {
    ShellSettings settings{
        .isNightShift = kept(nightShiftName, folder) != 0,
        .isBluetoothOff = kept(bluetoothName, folder) != 0,
        .hidesHeader = kept(headerName, folder) != 0,
        .isAutomatic = kept(automaticName, folder) != 0,
        .language = keptText(languageName, folder),
        .isWelcomed = kept(welcomedName, folder) != 0,
        .wantedPackages = keptText(packagesName, folder),
        .layout = keptControlLayout(folder),
        .capture = keptCaptureOptions(folder),
        .checksUpdates = kept(noUpdatesName, folder) == 0,
        .updates = static_cast<size_t>(std::max<int64_t>(kept(updatesFoundName, folder), 0))
    };
    const std::chrono::local_seconds quiet{std::chrono::seconds(kept(quietName, folder))};
    if (quiet > morphglass::currentCalendarDate()) {
        settings.quiet = quiet;
    }
    // Never without an end: the picture of an idle screen stays in it.
    if (const int64_t minutes = kept(idleName, folder); minutes > 0) {
        settings.idleMinutes = static_cast<int>(std::min<int64_t>(minutes, 60));
    }
    std::istringstream silent(keptText(silentName, folder));
    for (std::string name; std::getline(silent, name);) {
        settings.silent.insert(name);
    }
    return settings;
}

void keep(const ShellSettings &now, const ShellSettings &before, const std::filesystem::path &folder) {
    if (now.quiet != before.quiet) {
        keep(quietName, now.quiet ? now.quiet->time_since_epoch().count() : 0, folder);
    }
    if (now.isNightShift != before.isNightShift) {
        keep(nightShiftName, now.isNightShift, folder);
    }
    if (now.isBluetoothOff != before.isBluetoothOff) {
        keep(bluetoothName, now.isBluetoothOff, folder);
    }
    if (now.hidesHeader != before.hidesHeader) {
        keep(headerName, now.hidesHeader, folder);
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
    if (now.silent != before.silent) {
        std::string names;
        for (const std::string &name : now.silent) {
            names += name + "\n";
        }
        keep({}, folder, {{silentName, names}});
    }
}

} // namespace dewmorph
