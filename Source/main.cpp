//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Audio/AudioService.h"
#include "Bar/BarController.h"
#include "MorphglassSDLHost.h"
#include "Windows/LayerWindow.h"

int main() {
    using dewmorph::BarController;
    const auto panel =
        dewmorph::LayerWindow::create("dewmorph-bar", BarController::panelHeight, BarController::height);
    if (!panel) {
        return 1;
    }
    std::unique_ptr<dewmorph::AudioService> audio;
    const auto bar = std::make_shared<BarController>(
        [&audio](const std::vector<uint32_t> &nodes, double volume) { audio->setVolume(nodes, volume); },
        [&panel](lightmorph::Rect island) {
            panel->setInputRect(
                {static_cast<float>(island.origin.x),
                 static_cast<float>(island.origin.y),
                 static_cast<float>(island.size.width),
                 static_cast<float>(island.size.height)}
            );
        }
    );
    morphglass::SDLHost::Options options;
    options.window = panel->window();
    const auto host = morphglass::SDLHost::create(options, [&] { return bar; });
    if (!host) {
        return 1;
    }
    audio = std::make_unique<dewmorph::AudioService>([&bar](const dewmorph::AudioState &state) {
        bar->island()->setAudio(state);
    });
    host->run();
    // Before the bar it tells.
    audio.reset();
    return 0;
}
