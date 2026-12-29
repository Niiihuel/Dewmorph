//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Button/Button.h"

namespace dewmorph {

// Tab goes through what is open, and not through the header behind it: the arrows go from menu to menu.
class HeaderButton final : public morphglass::Button {
    public:
    bool canBecomeFocused() const override {
        return false;
    }
};

} // namespace dewmorph
