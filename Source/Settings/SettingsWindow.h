//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <string>

namespace dewmorph {

// For the rules of the compositor, and to find the window.
inline constexpr const char *settingsIdentifier = "io.github.niiihuel.Dewmorph.Settings";

// The window of the settings, in a program of its own, until it is closed. One that is open already is the
// only one. It begins at `part` if there is such, as "updates".
int showSettings(const std::string &part = {});

} // namespace dewmorph
