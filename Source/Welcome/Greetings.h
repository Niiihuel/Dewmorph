//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/WelcomeController/WelcomeController.h"
#include <string>
#include <vector>

namespace dewmorph {

// In a dozen languages, with that of the user first.
std::vector<morphglass::WelcomeGreeting> greetings(const std::string &language);

} // namespace dewmorph
