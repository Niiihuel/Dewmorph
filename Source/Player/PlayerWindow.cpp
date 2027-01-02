//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Player/PlayerWindow.h"
#include "Language/Language.h"
#include "MorphglassFFmpegPlayer.h"
#include "MorphglassSDLHost.h"
#include "Player/PlayerController.h"
#include "Windows/BareWindow.h"
#include "Windows/FileDialog.h"
#include "Windows/WindowFrame.h"
#include <cstdlib>
#include <filesystem>
#include <optional>

namespace dewmorph {
namespace {

// For the rules of the compositor.
constexpr const char *identifier = "io.github.niiihuel.Dewmorph.Player";

constexpr const char *kind = "Videos and music";
constexpr const char *extensions =
    "mp4;m4v;mov;mkv;webm;avi;mpg;mpeg;ts;m2ts;wmv;flv;ogv;3gp;mp3;m4a;flac;ogg;opus;wav";

} // namespace

int showPlayer(const char *file) {
    SDL_SetHint(SDL_HINT_APP_ID, identifier);
    const auto window = BareWindow::create(tr("Player"), 1, true, true);
    if (!window) {
        return EXIT_FAILURE;
    }
    const auto source =
        file ? std::optional<std::string>(file) : waitForFile(window->window(), tr(kind), extensions);
    if (!source) {
        return EXIT_SUCCESS;
    }
    const std::string name = std::filesystem::path(*source).filename();
    SDL_SetWindowTitle(window->window(), name.c_str());
    const auto [width, height] = PlayerController::usualSize;
    SDL_SetWindowSize(window->window(), static_cast<int>(width), static_cast<int>(height));

    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<PlayerController> player;
    std::optional<WindowFrame> frame;
    PlayerActions actions{
        .resize =
            [&](lightmorph::Size video) {
                SDL_Rect screen{0, 0, 1280, 800};
                SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window->window()), &screen);
                const auto size = PlayerController::windowSize(
                    video, {static_cast<double>(screen.w), static_cast<double>(screen.h)}
                );
                const auto ratio = static_cast<float>(video.width / video.height);
                SDL_SetWindowAspectRatio(window->window(), ratio, ratio);
                SDL_SetWindowSize(
                    window->window(), static_cast<int>(size.width), static_cast<int>(size.height)
                );
            },
        // Only while it moves: a picture that stays wears the screen out.
        .play = [](bool plays) { plays ? SDL_DisableScreenSaver() : SDL_EnableScreenSaver(); },
        .fillScreen = [&](bool fills) { SDL_SetWindowFullscreen(window->window(), fills); },
        .choose =
            [&] {
                chooseFile(window->window(), tr(kind), extensions, [](const std::string &chosen) {
                    openOwnWindow(chosen.c_str());
                });
            },
        .close = [&] { host->close(); }
    };
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] {
        player = std::make_shared<PlayerController>(
            name, morphglass::FFmpegPlayer::open(*source), std::move(actions)
        );
        frame.emplace(
            window->window(),
            PlayerController::leastSize,
            *player->view(),
            morphglass::Color::black(),
            [&player](auto point) { return player->isGrip(point); }
        );
        // What is behind the window is not for beside a film.
        player->view()->setBackgroundColor(morphglass::Color::black());
        frame->addButtons(*player->title(), morphglass::WindowButtons::besideTitle);
        return player;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    host->run();
    return EXIT_SUCCESS;
}

} // namespace dewmorph
