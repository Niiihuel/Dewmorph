//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Storage/StorageWindow.h"
#include "Appearance/Accent.h"
#include "Appearance/AppearanceService.h"
#include "Files/GioFile.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Window.h"
#include "MorphglassSDLHost.h"
#include "Services/SystemBus.h"
#include "Storage/StorageController.h"
#include "Windows/BareWindow.h"
#include "Windows/WindowFrame.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>

namespace dewmorph {
namespace {

// For the rules of the compositor.
constexpr const char *identifier = "io.github.niiihuel.Dewmorph.Storage";

// What pkexec ends with when the user does not give the password.
constexpr int dismissed = 126;

// Of pacman, whose folder is of the administrator.
std::string cleanPackages() {
    Error error;
    g_autoptr(GSubprocess) program = g_subprocess_new(
        G_SUBPROCESS_FLAGS_STDOUT_SILENCE, &error.error, "pkexec", "/usr/bin/paccache", "-rk1", nullptr
    );
    if (!program || !g_subprocess_wait(program, nullptr, &error.error)) {
        return error.text();
    }
    const int end = g_subprocess_get_if_exited(program) ? g_subprocess_get_exit_status(program) : -1;
    return end == 0 || end == dismissed ? "" : tr("It needs paccache, of pacman-contrib, and the password.");
}

} // namespace

int showStorage() {
    SDL_SetHint(SDL_HINT_APP_ID, identifier);
    const auto window = BareWindow::create(tr("Storage"), 1, true, true);
    if (!window) {
        return EXIT_FAILURE;
    }
    const auto [width, height] = StorageController::usualSize;
    SDL_SetWindowSize(window->window(), static_cast<int>(width), static_cast<int>(height));

    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<morphglass::SplitViewController> root;
    std::shared_ptr<StorageController> storage;
    std::optional<WindowFrame> frame;
    AppearanceService appearance([&](const Appearance &now) {
        setAccent(now.accent);
        root->view()->setTintColor(accentColor());
        root->view()->window()->setOverrideUserInterfaceStyle(styleOf(now));
    });
    std::array<ServiceLoop, storageQueueCount> loops;
    StorageActions actions{
        .perform =
            [&](StorageQueue queue, std::function<void()> work, std::function<void()> done) {
                loops[static_cast<size_t>(queue)].perform([work = std::move(work), done = std::move(done)] {
                    work();
                    performOnMainThread(done);
                });
            },
        .post = performOnMainThread,
        .showInFolder = showInFolder,
        .cleanPackages = cleanPackages,
        .close = [&] { host->close(); }
    };
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] {
        std::error_code error;
        const std::string home = std::filesystem::weakly_canonical(g_get_home_dir(), error).string();
        storage = std::make_shared<StorageController>(std::move(actions), storagePlaces(home), home);
        root = StorageController::create(storage);
        frame.emplace(
            window->window(),
            StorageController::leastSize,
            *root->view(),
            MenuController::formBackground(),
            [&root](auto point) { return isGripOfColumns(*root, point); }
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
    // What is being thrown away is finished first, without a window that does not answer.
    SDL_HideWindow(window->window());
    storage->stop();
    for (ServiceLoop &loop : loops) {
        loop.stop();
    }
    return EXIT_SUCCESS;
}

} // namespace dewmorph
