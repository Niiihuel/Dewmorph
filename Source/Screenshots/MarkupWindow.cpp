//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/MarkupWindow.h"
#include "MorphglassSDLHost.h"
#include "Screenshots/MarkupView.h"
#include "Screenshots/ScreenshotService.h"
#include "Windows/BackgroundBlur.h"
#include "Windows/BareWindow.h"
#include "XDGShell.h"
#include <cstdio>
#include <cstdlib>
#include <wayland-client.h>

namespace dewmorph {
namespace {
using lightmorph::Size;

// For the rules of the compositor.
constexpr const char *identifier = "io.github.niiihuel.Dewmorph.Markup";
// How near the edge of the window makes it larger, in points.
constexpr int edge = 5;
constexpr float clearness = 0.72F;

SDL_HitTestResult partAt(SDL_Window *window, const SDL_Point *point, void *view) {
    int width = 0;
    int height = 0;
    SDL_GetWindowSize(window, &width, &height);
    const bool isLeft = point->x < edge;
    const bool isRight = point->x >= width - edge;
    if (point->y < edge) {
        return isLeft    ? SDL_HITTEST_RESIZE_TOPLEFT
               : isRight ? SDL_HITTEST_RESIZE_TOPRIGHT
                         : SDL_HITTEST_RESIZE_TOP;
    }
    if (point->y >= height - edge) {
        return isLeft    ? SDL_HITTEST_RESIZE_BOTTOMLEFT
               : isRight ? SDL_HITTEST_RESIZE_BOTTOMRIGHT
                         : SDL_HITTEST_RESIZE_BOTTOM;
    }
    if (isLeft || isRight) {
        return isLeft ? SDL_HITTEST_RESIZE_LEFT : SDL_HITTEST_RESIZE_RIGHT;
    }
    const bool isGrip = static_cast<MarkupView *>(view)->isGrip(
        {static_cast<double>(point->x), static_cast<double>(point->y)}
    );
    return isGrip ? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
}

// Compositors float a window that has one size only, as a dialog, unless the user has a rule for it. Once it
// is on the screen, which is when this comes, it has any.
void loosen(void *data, wl_callback *shown, uint32_t) {
    wl_callback_destroy(shown);
    auto *window = static_cast<SDL_Window *>(data);
    constexpr Size least = MarkupView::smallest;
    SDL_SetWindowResizable(window, true);
    SDL_SetWindowMinimumSize(window, static_cast<int>(least.width), static_cast<int>(least.height));
    // Or the compositor is told with the next thing that is drawn.
    wl_surface_commit(surfaceOf(window));
    // SDL did not heed the size that the compositor had for it. This, which changes nothing else, has the
    // compositor tell it again.
    xdg_toplevel_unset_maximized(
        static_cast<xdg_toplevel *>(SDL_GetPointerProperty(
            SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_XDG_TOPLEVEL_POINTER, nullptr
        ))
    );
}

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
             .share = [&](Markup markup,
                          Sharing sharing) { screenshots.share(file, picture, std::move(markup), sharing); },
             .canMail = &ScreenshotService::canMail,
             .signatures = [] { return keptSignatures(); },
             .keepSignatures = [](const auto &signatures) { keep(signatures); }}
        );
        const auto &view = controller->view();
        if (blurBehind(window->window())) {
            view->setBackgroundColor(morphglass::Color::systemBackground().withAlphaComponent(clearness));
        }
        SDL_SetWindowHitTest(window->window(), partAt, view.get());
        return controller;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    static constexpr wl_callback_listener shown{.done = loosen};
    wl_callback_add_listener(wl_surface_frame(surfaceOf(window->window())), &shown, window->window());
    host->run();
    return EXIT_SUCCESS;
}

} // namespace dewmorph
