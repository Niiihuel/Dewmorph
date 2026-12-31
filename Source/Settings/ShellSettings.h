//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "ControlCenter/ControlLayout.h"
#include "Screenshots/CaptureOptions.h"
#include "Status/StatusMenus.h"
#include <set>
#include <string>

namespace dewmorph {

// What the shell keeps and the settings change too, which are another program. The file that it is kept in is
// what both of them follow.
struct ShellSettings {
    static constexpr int usualIdleMinutes = 5;

    // None once its time has come.
    Quiet quiet{};
    bool isNightShift = false;
    // As the user left it, for the next time.
    bool isBluetoothOff = false;
    // The header goes away while it is not used, and the windows have its place.
    bool hidesHeader = false;
    // Dark at night and light by day.
    bool isAutomatic = false;
    // What the shell speaks, "es", or empty for that of the system.
    std::string language{};
    // The welcome was already gone through.
    bool isWelcomed = false;
    // What was chosen there to be installed, until the shell does it: the packages, with a colon between
    // them.
    std::string wantedPackages{};
    ControlLayout layout{};
    CaptureOptions capture{};
    // Without the user, until the screen is locked and goes off.
    int idleMinutes = usualIdleMinutes;
    // The programs whose notifications are not seen as they come.
    std::set<std::string> silent{};
    // Whether it looks for updates by itself.
    bool checksUpdates = true;
    // How many the last look found. Who looks keeps it, and not this.
    size_t updates = 0;

    bool operator==(const ShellSettings &) const = default;
};

ShellSettings keptShellSettings(const std::filesystem::path &folder = keptFolder());

// Only what is not as before: the other program may have changed the rest meanwhile.
void keep(
    const ShellSettings &now, const ShellSettings &before, const std::filesystem::path &folder = keptFolder()
);

} // namespace dewmorph
