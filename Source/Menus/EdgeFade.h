//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"

namespace dewmorph {

// What goes on beyond an edge of a list fades there. The kit's own effect fades into a color, and over glass
// there is none: this is a mask, as in the kit's route picker.
class EdgeFade {
    public:
    // Of the view that has the list in it, after each step. One that is seen whole has none.
    void
    update(morphglass::View &view, const morphglass::ScrollView &list, bool scrolls, bool fadesBelow = true);

    private:
    std::shared_ptr<morphglass::GradientView> mask_;
};

} // namespace dewmorph
