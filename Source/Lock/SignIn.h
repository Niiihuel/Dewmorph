//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Lock/Password.h"
#include <vector>

namespace dewmorph {

// Asks greetd, which runs the login screen, to start `command` for `user` if it is their password. It starts
// once the login screen ends. As with checkPassword(), it takes seconds when it is not.
PasswordAnswer
signIn(const std::string &user, const std::string &password, const std::vector<std::string> &command);

} // namespace dewmorph
