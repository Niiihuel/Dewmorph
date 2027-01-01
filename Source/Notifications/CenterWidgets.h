//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Widget/Widget.h"
#include "Services/Kept.h"
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace dewmorph {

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

// The kinds that there are. `charges` is asked each time that the batteries are drawn.
std::vector<morphglass::Widget> centerWidgets(std::function<std::vector<Charge>()> charges);

} // namespace dewmorph
