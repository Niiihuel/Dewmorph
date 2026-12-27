//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Bar/BarController.h"
#include <cmath>
#include <iostream>

// The island stays whole and in the middle of any screen.
int main() {
    int failures = 0;
    for (const double width : {800.0, 1265.0, 1512.0, 2560.0, 3840.0}) {
        const auto bar = std::make_shared<dewmorph::BarController>();
        bar->view()->setFrame({0, 0, width, dewmorph::BarController::height});
        bar->view()->layoutIfNeeded();
        const auto frame = bar->island()->frame();
        const bool centered =
            std::abs(frame.origin.x * 2 + frame.size.width - width) < 1e-6 &&
            std::abs(frame.origin.y * 2 + frame.size.height - dewmorph::BarController::height) < 1e-6;
        if (!centered || frame.origin.y <= 0 || frame.size.width <= frame.size.height) {
            std::cerr << "FAILED: the island in a bar " << width << " points wide\n";
            ++failures;
        }
    }
    return failures == 0 ? 0 : 1;
}
