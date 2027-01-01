//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include <string>

namespace dewmorph {

// What `dewmorph desktop SCREEN` does: the widgets of the desktop and its menu, on the screen of this name and
// over the wallpaper, until its input ends. It is told there of the batteries and of whether there is a window
// in front, and writes "wallpaper" to have one chosen.
int showDesktop(const std::string &screen);

} // namespace dewmorph
