//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <string>
#include <vector>

namespace dewmorph {

struct Unit {
    const char *name;
    const char *symbol;
    // Of the one that the others of its kind are measured with, and where its zero is there.
    long double size;
    long double zero = 0;
    // The more there is of the others the less there is of it, as the liters that a car takes.
    bool isInverse = false;
};

struct UnitKind {
    const char *name;
    std::vector<Unit> units;
};

// shortcut: no currencies, whose rates have to be asked for to someone; add them once the user chooses to
// whom.
const std::vector<UnitKind> &unitKinds();

long double convert(long double value, const Unit &from, const Unit &to);

} // namespace dewmorph
