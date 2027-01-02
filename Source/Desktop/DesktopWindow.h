//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Plugins/PluginTypes.h"
#include <string>
#include <vector>

namespace dewmorph {

// What `dewmorph desktop SCREEN` does: the widgets of the desktop and its menu, on the screen of this name and
// over the wallpaper, until its input ends. It is told there of the batteries and of whether there is a window
// in front, and writes "wallpaper" to have one chosen.
int showDesktop(const std::string &screen);

// What it is told after "plugins", of those whose widgets it is to offer. What is in each widget is told after
// its kind.
std::string lineOfFolders(const std::vector<PluginManifest> &plugins);

} // namespace dewmorph
