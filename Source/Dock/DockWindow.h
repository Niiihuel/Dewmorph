//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include <string>

namespace dewmorph {

// What `dewmorph dock SCREEN` does: the Dock, on the screen of this name, until its input ends. It is a
// program of its own, as the kit draws a single window, and writes there what it asks the shell for: a word
// of those that the keys say.
int showDock(const std::string &screen);

} // namespace dewmorph
