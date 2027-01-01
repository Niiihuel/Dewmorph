//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Menus/EdgeFade.h"
#include <algorithm>

namespace dewmorph {
using namespace morphglass;

void EdgeFade::update(View &view, const ScrollView &list, bool scrolls, bool fadesBelow) {
    // The reach of a soft scroll edge effect, in the kit.
    static constexpr double reach = 40;
    const double height = list.bounds().size.height;
    if (!scrolls || height < 2 * reach) {
        view.setMask(nullptr);
        return;
    }
    const double offset = list.contentOffset().y;
    const double above = std::clamp(offset, 0.0, reach);
    const double below = fadesBelow ? std::clamp(list.contentSize().height - height - offset, 0.0, reach) : 0;
    const auto edge = [](double beyond) { return Color::black().withAlphaComponent(beyond > 0 ? 0 : 1); };
    auto gradient = Gradient::linear(
        {{edge(above), 0},
         {Color::black(), above / height},
         {Color::black(), 1 - below / height},
         {edge(below), 1}}
    );
    if (mask_) {
        mask_->setGradient(std::move(gradient));
    } else {
        mask_ = GradientView::create(std::move(gradient));
    }
    mask_->setFrame(list.frame());
    if (view.mask() != mask_) {
        view.setMask(mask_);
    }
}

} // namespace dewmorph
