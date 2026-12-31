//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/WindowFrame.h"
#include "Windows/BackgroundBlur.h"
#include "Windows/BareWindow.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "XDGShell.h"
#include <algorithm>
#include <cstdio>
#include <fcntl.h>
#include <filesystem>
#include <gio/gio.h>
#include <sys/file.h>
#include <wayland-client.h>

namespace dewmorph {
namespace {

// How near the edge of the window makes it larger, in points.
constexpr int edge = 5;
constexpr float clearness = 0.72F;
// Over what is in the bar.
constexpr double barMargin = 8;

} // namespace

void openOwnWindow(const char *word, const char *part) {
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocess) program =
        g_subprocess_new(G_SUBPROCESS_FLAGS_NONE, &error, "/proc/self/exe", word, part, nullptr);
    if (!program) {
        std::fprintf(stderr, "Dewmorph: the window of the %s cannot be opened: %s\n", word, error->message);
    }
}

void showInFolder(const std::string &path) {
    std::error_code error;
    const auto own = std::filesystem::read_symlink("/proc/self/exe", error).parent_path() / "dewmorph-files";
    if (std::filesystem::exists(own, error)) {
        g_autoptr(GError) failure = nullptr;
        g_autoptr(GSubprocess) program =
            g_subprocess_new(G_SUBPROCESS_FLAGS_NONE, &failure, own.c_str(), path.c_str(), nullptr);
        if (!program) {
            std::fprintf(stderr, "Dewmorph: the files cannot be opened: %s\n", failure->message);
        }
        return;
    }
    const std::string folder = std::filesystem::path(path).parent_path().string();
    g_autofree char *uri = g_filename_to_uri(folder.c_str(), nullptr, nullptr);
    if (uri) {
        SDL_OpenURL(uri);
    }
}

bool isOnlyWindow(const char *word) {
    const auto lock =
        std::filesystem::path(g_get_user_runtime_dir()) / ("dewmorph-" + std::string(word) + ".lock");
    // For as long as the program runs.
    const int file = open(lock.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    return file < 0 || flock(file, LOCK_EX | LOCK_NB) == 0;
}

void setUpBar(morphglass::NavigationController &navigation) {
    navigation.navigationBar()->setItemHeight(barItemHeight);
    navigation.setAdditionalSafeAreaInsets({barMargin, 0, 0, 0});
}

void showUsable(
    morphglass::NavigationItem &bar, const std::vector<std::shared_ptr<morphglass::BarButtonItem>> &buttons
) {
    std::vector<std::shared_ptr<morphglass::BarButtonItemGroup>> groups;
    for (const auto &button : buttons) {
        if (button->isEnabled()) {
            groups.push_back(
                std::make_shared<morphglass::BarButtonItemGroup>(
                    std::vector<std::shared_ptr<morphglass::BarButtonItem>>{button}
                )
            );
        }
    }
    // They are made again only when there are others.
    const auto isSame = [](const auto &one, const auto &other) { return one->items() == other->items(); };
    if (!std::ranges::equal(groups, bar.trailingItemGroups(), isSame)) {
        bar.setTrailingItemGroups(std::move(groups), true);
    }
}

bool isGripOfBar(morphglass::NavigationController &navigation, lightmorph::Point point) {
    const auto bar = navigation.navigationBar();
    const auto root = navigation.view();
    const auto end = bar->convertPointToView({0, bar->bounds().size.height}, root);
    if (!end || point.y >= end->y) {
        return false;
    }
    for (auto each = root->hitTest(point); each; each = each->superview()) {
        if (std::dynamic_pointer_cast<morphglass::Control>(each) ||
            std::dynamic_pointer_cast<morphglass::SearchBar>(each)) {
            return false;
        }
    }
    return true;
}

WindowFrame::WindowFrame(
    SDL_Window *window,
    lightmorph::Size least,
    morphglass::View &view,
    const morphglass::Color &background,
    std::function<bool(lightmorph::Point)> isGrip
)
    : window_(window), least_(least), isGrip_(std::move(isGrip)), isClear_(blurBehind(window)) {
    view.setBackgroundColor(isClear_ ? background.withAlphaComponent(clearness) : background);
    SDL_SetWindowHitTest(window, partAt, this);
    awaitFrame();
}

WindowFrame::~WindowFrame() {
    SDL_SetWindowHitTest(window_, nullptr, nullptr);
    if (shown_) {
        wl_callback_destroy(shown_);
    }
}

SDL_HitTestResult WindowFrame::partAt(SDL_Window *window, const SDL_Point *point, void *frame) {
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
    const bool isGrip = static_cast<WindowFrame *>(frame)->isGrip_(
        {static_cast<double>(point->x), static_cast<double>(point->y)}
    );
    return isGrip ? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
}

void WindowFrame::awaitFrame() {
    static constexpr wl_callback_listener shown{.done = [](void *frame, wl_callback *, uint32_t) {
        auto &self = *static_cast<WindowFrame *>(frame);
        wl_callback_destroy(std::exchange(self.shown_, nullptr));
        self.isLoose_ ? self.askForSize() : self.loosen();
    }};
    shown_ = wl_surface_frame(surfaceOf(window_));
    wl_callback_add_listener(shown_, &shown, this);
}

// Compositors float a window that has one size only, as a dialog, unless the user has a rule for it. Once it
// is on the screen, which is when this comes, it has any.
void WindowFrame::loosen() {
    isLoose_ = true;
    SDL_SetWindowResizable(window_, true);
    SDL_SetWindowMinimumSize(window_, static_cast<int>(least_.width), static_cast<int>(least_.height));
    // The compositor is told with the next thing that is drawn, which is now. To commit from here would cut
    // in on the thread that draws, and what it was halfway through is an error that closes the program.
    SDL_Event drawing{.window = {.type = SDL_EVENT_WINDOW_EXPOSED, .windowID = SDL_GetWindowID(window_)}};
    SDL_PushEvent(&drawing);
    awaitFrame();
}

// SDL did not heed the size that the compositor had for it. This, which changes nothing else, has the
// compositor tell it again, once it knows that the window has any.
void WindowFrame::askForSize() {
    xdg_toplevel_unset_maximized(
        static_cast<xdg_toplevel *>(SDL_GetPointerProperty(
            SDL_GetWindowProperties(window_), SDL_PROP_WINDOW_WAYLAND_XDG_TOPLEVEL_POINTER, nullptr
        ))
    );
}

} // namespace dewmorph
