//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <functional>

namespace dewmorph {

// What covers the screen for a moment and has the keyboard, for the user to choose something.
class Overlay : public morphglass::View {
    public:
    // The size of the screen, once the panel of the desktop has it.
    virtual void enter(lightmorph::Size room) = 0;

    virtual void leave(std::function<void()> completion) = 0;

    // What Escape does.
    virtual void cancel() = 0;

    // Whether it is not on its way out.
    bool isIn() const {
        return isIn_;
    }

    protected:
    bool isIn_ = false;
};

} // namespace dewmorph
