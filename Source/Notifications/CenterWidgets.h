//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Widget/Widget.h"
#include "Morphglass/Views/Widget/WidgetBoard.h"
#include "Services/Kept.h"
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace dewmorph {

class PluginWidgets;

struct CenterWidget {
    std::string kind;
    morphglass::WidgetFamily family = morphglass::WidgetFamily::Small;

    bool operator==(const CenterWidget &) const = default;
};

// What the notification center has under the notifications.
struct CenterLayout {
    // From the top.
    std::vector<CenterWidget> widgets{
        {"calendar", morphglass::WidgetFamily::Large}, {"clock"}, {"batteries"}
    };

    bool operator==(const CenterLayout &) const = default;
};

CenterLayout keptCenterLayout(const std::filesystem::path &folder = keptFolder());

void keep(const CenterLayout &layout, const std::filesystem::path &folder = keptFolder());

// What has a battery: the computer, or a device.
struct Charge {
    std::string symbol;
    std::string name;
    // From 0 to 1.
    double level = 0;
    bool isCharging = false;
};

// In one line, for a program that cannot ask for them.
std::string lineOf(const std::vector<Charge> &charges);

std::vector<Charge> chargesOf(const std::string &line);

// Those of the desktop of a screen, with their places in it.
std::vector<morphglass::WidgetPlacement>
keptDesktopWidgets(const std::string &screen, const std::filesystem::path &folder = keptFolder());

void keepDesktopWidgets(
    const std::vector<morphglass::WidgetPlacement> &widgets,
    const std::string &screen,
    const std::filesystem::path &folder = keptFolder()
);

// The kinds that there are, with those of the plugins. `charges` is asked each time that the batteries are
// drawn. With `isGlass` all are of glass, and not only those that ask for it.
std::vector<morphglass::Widget> centerWidgets(
    std::function<std::vector<Charge>()> charges, const PluginWidgets *plugins = nullptr, bool isGlass = false
);

} // namespace dewmorph
