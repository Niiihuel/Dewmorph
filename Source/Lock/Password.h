//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <string>

namespace dewmorph {

struct PasswordAnswer {
    bool isRight = false;
    // What the system has to say of it, as that there were too many tries.
    std::string message{};
};

// Asks PAM whether it is the password of the user who runs this, which takes seconds when it is not: it goes
// on a thread of its own. `folder` has the rules in place of the system's.
PasswordAnswer checkPassword(const std::string &password, const char *folder = nullptr);

// Goes through the rules of `service` for the user who runs this. The result is one of PAM's, and `message`
// the last thing that it said.
int authenticate(
    const char *service, const std::string &password, std::string &message, const char *folder = nullptr
);

} // namespace dewmorph
