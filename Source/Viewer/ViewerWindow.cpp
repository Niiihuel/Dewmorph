//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Viewer/ViewerWindow.h"
#include "Appearance/Accent.h"
#include "Appearance/AppearanceService.h"
#include "Files/FilesParts.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Morphglass/Application/Window.h"
#include "MorphglassSDLHost.h"
#include "Services/ServiceLoop.h"
#include "Services/SystemBus.h"
#include "Viewer/ViewerController.h"
#include "Windows/BareWindow.h"
#include "Windows/FileDialog.h"
#include "Windows/WindowFrame.h"
#include <array>
#include <cstdlib>
#include <optional>

namespace dewmorph {
namespace {

// For the rules of the compositor.
constexpr const char *identifier = "io.github.niiihuel.Dewmorph.Viewer";

constexpr const char *kind = "Pictures and PDF";
constexpr const char *extensions =
    "pdf;png;jpg;jpeg;gif;webp;avif;heic;heif;jxl;tif;tiff;bmp;svg;ico;qoi;exr";

} // namespace

int showViewer(std::vector<std::string> files) {
    SDL_SetHint(SDL_HINT_APP_ID, identifier);
    const auto window = BareWindow::create(tr("Viewer"), 1, true, true);
    if (!window) {
        return EXIT_FAILURE;
    }
    if (files.empty()) {
        const auto chosen = waitForFile(window->window(), tr(kind), extensions);
        if (!chosen) {
            return EXIT_SUCCESS;
        }
        files.push_back(*chosen);
    }
    // Before the window is seen, which is as large as what is in it.
    OpenedDocument first = openDocument(files[0]);
    size_t beginning = 0;
    if (files.size() == 1 && first.document && first.document->isPicture()) {
        const std::string own = files[0];
        files = picturesBeside(own);
        beginning = static_cast<size_t>(std::ranges::find(files, own) - files.begin());
    }
    const SDL_DisplayID display = SDL_GetPrimaryDisplay();
    SDL_Rect screen{0, 0, 1280, 800};
    SDL_GetDisplayUsableBounds(display, &screen);
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(display);
    const auto size = ViewerController::windowSize(
        first.document.get(),
        {static_cast<double>(screen.w), static_cast<double>(screen.h)},
        mode ? mode->pixel_density : 1
    );
    SDL_SetWindowSize(window->window(), static_cast<int>(size.width), static_cast<int>(size.height));

    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<morphglass::SplitViewController> root;
    std::shared_ptr<ViewerController> viewer;
    std::optional<WindowFrame> frame;
    AppearanceService appearance([&](const Appearance &now) {
        setAccent(now.accent);
        root->view()->setTintColor(accentColor());
        root->view()->window()->setOverrideUserInterfaceStyle(styleOf(now));
    });
    std::array<ServiceLoop, viewerQueueCount> loops;
    ViewerActions actions{
        .perform =
            [&](ViewerQueue queue, std::function<void()> work, std::function<void()> done, unsigned delay) {
                loops[static_cast<size_t>(queue)].perform(
                    [work = std::move(work), done = std::move(done)] {
                        work();
                        performOnMainThread(done);
                    },
                    delay
                );
            },
        .copy = [](const std::string &text) { morphglass::Pasteboard::general().setString(text); },
        .openAddress = [](const std::string &address) { SDL_OpenURL(address.c_str()); },
        .rename = [&](const std::string &name) { SDL_SetWindowTitle(window->window(), name.c_str()); },
        .fillScreen =
            [&] {
                const bool isFull = SDL_GetWindowFlags(window->window()) & SDL_WINDOW_FULLSCREEN;
                SDL_SetWindowFullscreen(window->window(), !isFull);
            },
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
        viewer = std::make_shared<ViewerController>(
            std::move(files), beginning, std::move(first), std::move(actions)
        );
        root = ViewerController::create(viewer);
        frame.emplace(
            window->window(),
            ViewerController::leastSize,
            *root->view(),
            MenuController::formBackground(),
            [&viewer](auto point) { return viewer->isGrip(point); }
        );
        showBehindPlaces(*root, frame->isClear());
        frame->addButtons(*root->view());
        return root;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    const auto session =
        std::make_unique<SystemBus>(std::vector<SystemService *>{&appearance}, G_BUS_TYPE_SESSION);
    for (ServiceLoop &loop : loops) {
        loop.start([] { return true; }, [] {});
    }
    host->run();
    SDL_HideWindow(window->window());
    for (ServiceLoop &loop : loops) {
        loop.stop();
    }
    return EXIT_SUCCESS;
}

} // namespace dewmorph
