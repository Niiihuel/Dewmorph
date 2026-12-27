//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Audio/AudioService.h"
#include "Bar/BarController.h"
#include "Media/MediaService.h"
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
    std::unique_ptr<dewmorph::MediaService> media;
    const auto bar = std::make_shared<BarController>(
        [&audio](const std::vector<uint32_t> &nodes, double volume) { audio->setVolume(nodes, volume); },
        dewmorph::MediaActions{
            .setPlaying = [&media](const auto &player, bool playing) { media->setPlaying(player, playing); },
            .skip = [&media](const auto &player, bool forward) { media->skip(player, forward); },
            .seek = [&media](const auto &player, double time) { media->seek(player, time); },
            .setVolume = {}
        },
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
    media = std::make_unique<dewmorph::MediaService>([&bar](const std::vector<dewmorph::MediaItem> &items) {
        bar->island()->setMedia(items);
    });
    host->run();
    // Before the bar they tell.
    media.reset();
    audio.reset();
    return 0;
}
