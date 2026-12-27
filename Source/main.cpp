//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Bar/BarController.h"
#include "MorphglassSDLHost.h"
#include "Windows/LayerWindow.h"

int main() {
    const auto panel = dewmorph::LayerWindow::create("dewmorph-bar", dewmorph::BarController::height);
    if (!panel) {
        return 1;
    }
    morphglass::SDLHost::Options options;
    options.window = panel->window();
    const auto host =
        morphglass::SDLHost::create(options, [] { return std::make_shared<dewmorph::BarController>(); });
    if (!host) {
        return 1;
    }
    host->run();
    return 0;
}
