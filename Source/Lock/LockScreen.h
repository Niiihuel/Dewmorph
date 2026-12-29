//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <string>
#include <vector>

namespace dewmorph {

// What the locker writes to its standard output, a line for each, for who runs it.
inline constexpr const char *lockerLocked = "locked";
inline constexpr const char *lockerUnlocked = "unlocked";

// Locks the screen until the password of the user is typed, as a program of its own (`dewmorph lock`): what
// happens to the header does not matter to it. When what shows it ends without unlocking the session, which
// nobody could do then, it starts again. The screen goes off a while after nobody touches it.
// Returns the status of the program.
int lockScreen();

// The same screen at the start of the computer, to enter as `user` and run `command`. greetd runs it, in a
// compositor of its own (`dewmorph greet user command…`; see Greeter/).
int loginScreen(const std::string &user, const std::vector<std::string> &command);

} // namespace dewmorph
