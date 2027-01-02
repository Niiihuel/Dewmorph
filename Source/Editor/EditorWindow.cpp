//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Editor/EditorWindow.h"
#include "Appearance/Accent.h"
#include "Appearance/AppearanceService.h"
#include "Editor/EditorController.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Window.h"
#include "MorphglassSDLHost.h"
#include "Services/ServiceLoop.h"
#include "Services/SystemBus.h"
#include "Windows/BareWindow.h"
#include "Windows/FileDialog.h"
#include "Windows/WindowFrame.h"
#include <cstdlib>
#include <optional>

namespace dewmorph {
namespace {

// For the rules of the compositor.
constexpr const char *identifier = "io.github.niiihuel.Dewmorph.Editor";

// Closing the window from the compositor asks the same as from here.
bool SDLCALL closes(void *editor, SDL_Event *event) {
    if (event->type != SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        return true;
    }
    performOnMainThread([editor] { static_cast<EditorController *>(editor)->close(); });
    return false;
}

} // namespace

int showEditor(const std::string &file) {
    SDL_SetHint(SDL_HINT_APP_ID, identifier);
    // It is the editor that says when.
    SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
    const auto window = BareWindow::create(tr("Text Editor"), 1, true, true);
    if (!window) {
        return EXIT_FAILURE;
    }
    const auto [width, height] = EditorController::usualSize;
    SDL_SetWindowSize(window->window(), static_cast<int>(width), static_cast<int>(height));
    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<morphglass::NavigationController> root;
    std::optional<WindowFrame> frame;
    AppearanceService appearance([&](const Appearance &now) {
        setAccent(now.accent);
        root->view()->setTintColor(accentColor());
        root->view()->window()->setOverrideUserInterfaceStyle(styleOf(now));
    });
    const auto editor = std::make_shared<EditorController>(
        file,
        EditorActions{
            .rename = [&](const std::string &name) { SDL_SetWindowTitle(window->window(), name.c_str()); },
            .choose =
                [&] {
                    chooseFile(window->window(), tr("All Files"), "*", [](const std::string &chosen) {
                        openOwnWindow(chosen.c_str());
                    });
                },
            .chooseNew = [&](const std::string &proposed,
                             auto done) { chooseNewFile(window->window(), proposed, std::move(done)); },
            .openWindow = [](const std::string &chosen) { openOwnWindow(chosen.c_str()); },
            .showInFolder = showInFolder,
            .close = [&] { host->close(); }
        }
    );
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] {
        root = EditorController::create(editor);
        frame.emplace(
            window->window(),
            EditorController::leastSize,
            *root->view(),
            windowSide(),
            [&editor](auto point) { return editor->isGrip(point); }
        );
        frame->addButtons(*root->view(), morphglass::WindowButtons::besideTitle);
        return root;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    const auto session =
        std::make_unique<SystemBus>(std::vector<SystemService *>{&appearance}, G_BUS_TYPE_SESSION);
    SDL_SetEventFilter(closes, editor.get());
    host->run();
    SDL_SetEventFilter(nullptr, nullptr);
    editor->finish();
    return EXIT_SUCCESS;
}

} // namespace dewmorph
