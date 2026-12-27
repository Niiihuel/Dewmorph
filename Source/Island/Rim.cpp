//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Island/Rim.h"

namespace dewmorph {
using namespace morphglass;

std::shared_ptr<ShapeView> makeRim(double cornerRadius) {
    const auto rim = ShapeView::create(Shape::roundedRectangle(cornerRadius), std::nullopt);
    rim->setStroke(
        Gradient::linear(
            {{Color::white().withAlphaComponent(0.06), 0},
             {Color::white().withAlphaComponent(0.1), 0.6},
             {Color::white().withAlphaComponent(0.55), 1}}
        )
    );
    StrokeStyle line;
    line.isInside = true;
    rim->setStrokeStyle(line);
    rim->setUserInteractionEnabled(false);
    return rim;
}

} // namespace dewmorph
