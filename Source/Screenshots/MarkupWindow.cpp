//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/MarkupWindow.h"
#include "Appearance/Accent.h"
#include "Appearance/AppearanceService.h"
#include "MorphglassSDLHost.h"
#include "Screenshots/CaptureOptions.h"
#include "Screenshots/MarkupView.h"
#include "Screenshots/ScreenshotService.h"
#include "Services/SystemBus.h"
#include "Windows/BareWindow.h"
#include "Windows/WindowFrame.h"
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace dewmorph {
namespace {
using lightmorph::Size;

// For the rules of the compositor.
constexpr const char *identifier = "io.github.niiihuel.Dewmorph.Markup";

} // namespace

int markUp(const std::filesystem::path &file) {
    SDL_SetHint(SDL_HINT_APP_ID, identifier);
    const auto window = BareWindow::create(file.filename().c_str(), 1, true, true);
    if (!window) {
        return EXIT_FAILURE;
    }
    // shortcut: with more than one screen it is of the size for the first one; ask the compositor for the one
    // in use when somebody has two that differ.
    const SDL_DisplayID display = SDL_GetPrimaryDisplay();
    SDL_Rect screen{0, 0, 1280, 800};
    SDL_GetDisplayUsableBounds(display, &screen);
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(display);
    const auto picture = morphglass::Image::fromFile(file, mode ? mode->pixel_density : 1);
    if (!picture) {
        std::fprintf(stderr, "Dewmorph: %s is not a picture\n", file.c_str());
        return EXIT_FAILURE;
    }
    const Size size = MarkupView::windowSize(
        picture->size(), {static_cast<double>(screen.w), static_cast<double>(screen.h)}
    );
    SDL_SetWindowSize(window->window(), static_cast<int>(size.width), static_cast<int>(size.height));

    // It ends what it was asked for before it goes.
    ScreenshotService screenshots;
    std::shared_ptr<morphglass::SDLHost> host;
    std::optional<WindowFrame> frame;
    std::shared_ptr<MarkupView> view;
    AppearanceService appearance([&](const Appearance &now) {
        setAccent(now.accent);
        view->window()->setOverrideUserInterfaceStyle(styleOf(now));
    });
    const auto close = [&host] { host->close(); };
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] {
        const auto controller = MarkupView::makeController(
            picture,
            {.point = showPointer,
             .done =
                 [&](Markup markup) {
                     if (markup != Markup{}) {
                         screenshots.draw(file, picture, std::move(markup));
                     }
                     close();
                 },
             .remove =
                 [&] {
                     screenshots.remove(file);
                     close();
                 },
             .close = close,
             .change =
                 [&frame](bool isEdited) {
                     if (frame) {
                         frame->buttons()->setEdited(isEdited);
                     }
                 },
             .share = [&](Markup markup,
                          Sharing sharing) { screenshots.share(file, picture, std::move(markup), sharing); },
             .canMail = &canMail,
             .signatures = [] { return keptSignatures(); },
             .keepSignatures = [](const auto &signatures) { keep(signatures); },
             .tools = [] { return keptMarkupTools(); },
             .keepTools = [](const auto &tools) { keep(tools); }}
        );
        view = std::static_pointer_cast<MarkupView>(controller->view());
        frame.emplace(
            window->window(),
            MarkupView::smallest,
            *view,
            morphglass::Color::systemBackground(),
            [view = view.get()](auto point) { return view->isGrip(point); },
            !keptCaptureOptions().tilesEditor
        );
        frame->addButtons(*view, MarkupView::buttonsMargin);
        return controller;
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
