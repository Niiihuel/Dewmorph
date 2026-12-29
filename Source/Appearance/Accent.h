//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include <string>
#include <vector>

namespace dewmorph {

struct Accent {
    // As the setting of the desktop has it, and as people call it.
    std::string name;
    const char *title;
    morphglass::Color color;
};

// Those that the desktop knows.
const std::vector<Accent> &allAccents();

// What is on, or chosen, all over the shell. On the main thread, as the user has it. The usual one for a name
// that is not known.
void setAccent(const std::string &name);

const Accent &accent();

inline const morphglass::Color &accentColor() {
    return accent().color;
}

} // namespace dewmorph
