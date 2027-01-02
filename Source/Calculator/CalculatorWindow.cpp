//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Calculator/CalculatorWindow.h"
#include "Appearance/Accent.h"
#include "Appearance/AppearanceService.h"
#include "Calculator/CalculatorController.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Window.h"
#include "MorphglassSDLHost.h"
#include "Services/SystemBus.h"
#include "Windows/BareWindow.h"
#include "Windows/WindowFrame.h"
#include <cstdlib>
#include <optional>

namespace dewmorph {
namespace {

// For the rules of the compositor.
constexpr const char *identifier = "io.github.niiihuel.Dewmorph.Calculator";

} // namespace

int showCalculator() {
    SDL_SetHint(SDL_HINT_APP_ID, identifier);
    const auto window = BareWindow::create(tr("Calculator"), 1, true, true);
    if (!window) {
        return EXIT_FAILURE;
    }
    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<morphglass::NavigationController> root;
    std::optional<WindowFrame> frame;
    AppearanceService appearance([&](const Appearance &now) {
        setAccent(now.accent);
        root->view()->setTintColor(accentColor());
        // As in a Mac, whatever that of the others is.
        root->view()->window()->setOverrideUserInterfaceStyle(morphglass::UserInterfaceStyle::Dark);
    });
    const auto calculator = std::make_shared<CalculatorController>(CalculatorActions{
        .resize =
            [&](lightmorph::Size least, lightmorph::Size size) {
                SDL_SetWindowMinimumSize(
                    window->window(), static_cast<int>(least.width), static_cast<int>(least.height)
                );
                SDL_SetWindowSize(
                    window->window(), static_cast<int>(size.width), static_cast<int>(size.height)
                );
            },
        .close = [&] { host->close(); }
    });
    const auto size = calculator->usualSize();
    SDL_SetWindowSize(window->window(), static_cast<int>(size.width), static_cast<int>(size.height));
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] {
        root = CalculatorController::create(calculator);
        const auto ground = tintedGray(28);
        frame.emplace(
            window->window(),
            size,
            *root->view(),
            ground,
            [&root](auto point) { return isGripOfBar(*root, point); },
            true
        );
        root->view()->setBackgroundColor(ground);
        frame->addButtons(*root->view(), morphglass::WindowButtons::besideToolbar, false);
        return root;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    const auto session =
        std::make_unique<SystemBus>(std::vector<SystemService *>{&appearance}, G_BUS_TYPE_SESSION);
    host->run();
    return EXIT_SUCCESS;
}

} // namespace dewmorph
