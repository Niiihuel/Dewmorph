//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/WindowFrame.h"
#include "Windows/BackgroundBlur.h"
#include "Wallpaper/Wallpaper.h"
#include "Windows/BareWindow.h"
#include "Services/ServiceLoop.h"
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
using morphglass::Color;
using morphglass::TraitCollection;
using morphglass::UserInterfaceStyle;

// How near the edge of the window makes it larger, in points.
constexpr int edge = 5;
constexpr float clearness = 0.72F;
// Over what is in the bar.
constexpr double barMargin = 8;
// At the sides of the bar, and between two glasses.
constexpr double barSpacing = 7.5;
// Of a search that is there from the start.
constexpr double barSearchWidth = 185;

void run(std::vector<const char *> words) {
    words.push_back(nullptr);
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocess) program =
        g_subprocess_newv(words.data(), G_SUBPROCESS_FLAGS_STDOUT_SILENCE, &error);
    if (!program) {
        std::fprintf(stderr, "Dewmorph: %s cannot be started: %s\n", words.front(), error->message);
    }
}

// The niri of Dewmorph has the Dock for a window that is put away, and another one has no place for it. In
// the last workspace, which is empty, it is out of the way, and the header still has its icon to go to it.
// Hyprland has none either, and there the light is gray.
std::function<void()> putAway(SDL_Window *window) {
    if (g_getenv("NIRI_SOCKET")) {
        return [] {
            run(
                {"sh",
                 "-c",
                 "niri msg action minimize-window 2>/dev/null || "
                 "niri msg action move-window-to-workspace 255 --focus false"}
            );
        };
    }
    if (g_getenv("HYPRLAND_INSTANCE_SIGNATURE")) {
        return nullptr;
    }
    return [window] { SDL_MinimizeWindow(window); };
}

} // namespace

void openOwnWindow(const char *word, const char *part) {
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocess) program =
        g_subprocess_new(G_SUBPROCESS_FLAGS_NONE, &error, "/proc/self/exe", word, part, nullptr);
    if (!program) {
        std::fprintf(stderr, "Dewmorph: the window of the %s cannot be opened: %s\n", word, error->message);
    }
}

std::filesystem::path programBeside(const char *name) {
    std::error_code error;
    const auto own = std::filesystem::read_symlink("/proc/self/exe", error).parent_path() / name;
    return std::filesystem::exists(own, error) ? own : std::filesystem::path();
}

void openBeside(const char *name, const char *word, const char *part) {
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocess) program =
        g_subprocess_new(G_SUBPROCESS_FLAGS_NONE, &error, programBeside(name).c_str(), word, part, nullptr);
    if (!program) {
        std::fprintf(stderr, "Dewmorph: %s cannot be opened: %s\n", name, error->message);
    }
}

void showInFolder(const std::string &path) {
    if (const auto own = programBeside("dewmorph-files"); !own.empty()) {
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

void openInMarkup(const std::string &path) {
    std::error_code error;
    const auto own = std::filesystem::read_symlink("/proc/self/exe", error).parent_path() / "dewmorph";
    run({own.c_str(), "markup", path.c_str()});
}

bool canMail() {
    g_autofree char *program = g_find_program_in_path("xdg-email");
    g_autoptr(GAppInfo) mail = g_app_info_get_default_for_uri_scheme("mailto");
    return program && mail;
}

void mail(const std::vector<std::string> &paths) {
    std::vector<const char *> words{"xdg-email"};
    for (const std::string &path : paths) {
        words.insert(words.end(), {"--attach", path.c_str()});
    }
    run(std::move(words));
}

bool isOnlyWindow(const char *word) {
    const auto lock =
        std::filesystem::path(g_get_user_runtime_dir()) / ("dewmorph-" + std::string(word) + ".lock");
    // For as long as the program runs.
    const int file = open(lock.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    return file < 0 || flock(file, LOCK_EX | LOCK_NB) == 0;
}

namespace {

Color either(const Color &onLight, const Color &onDark) {
    return Color::dynamic([onLight, onDark](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? onDark : onLight;
    });
}

} // namespace

Color tintedGray(double gray, double share) {
    static const auto wallpaper = sharedAverage().components();
    const auto part = [&](float color) { return static_cast<float>(gray / 255 + share * color); };
    return {part(wallpaper.red), part(wallpaper.green), part(wallpaper.blue)};
}

// The numbers of the dark ones are those of a Mac over several wallpapers.
Color windowContent() {
    return either(Color(1, 1, 1), tintedGray(28));
}

Color windowSide() {
    return either(Color(0.925F, 0.929F, 0.933F), tintedGray(27, 0.13));
}

Color windowBar() {
    return either(Color(1, 1, 1), tintedGray(36));
}

Color windowField() {
    return either(Color(1, 1, 1), tintedGray(23.5, 0.03));
}

Color windowTitle() {
    return either(Color(0.3F, 0.3F, 0.3F), Color(0.87F, 0.87F, 0.87F));
}

Color windowLine() {
    return either(Color(0.875F, 0.875F, 0.875F), tintedGray(62));
}

Color windowStripe() {
    return either(Color(0.957F, 0.961F, 0.961F), tintedGray(38));
}

void setUpBar(morphglass::NavigationController &navigation) {
    navigation.navigationBar()->setItemHeight(barItemHeight);
    navigation.navigationBar()->setItemSpacing(barSpacing);
    navigation.navigationBar()->setSearchWidth(barSearchWidth);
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

std::shared_ptr<morphglass::BarButtonItemGroup> roomForButtons(double width) {
    const auto view = std::make_shared<morphglass::View>();
    view->setFrame({0, 0, width, barItemHeight});
    const auto item = std::make_shared<morphglass::BarButtonItem>("", std::function<void()>());
    item->setCustomView(view);
    item->setHidesSharedBackground(true);
    return std::make_shared<morphglass::BarButtonItemGroup>(std::vector{item});
}

bool isGripOfBar(morphglass::NavigationController &navigation, lightmorph::Point point) {
    const auto bar = navigation.navigationBar();
    const auto end = bar->convertPointToView({0, bar->bounds().size.height}, navigation.view());
    return end && isGripOver(*navigation.view(), point, end->y);
}

bool isGripOver(morphglass::View &root, lightmorph::Point point, double foot) {
    if (point.y >= foot) {
        return false;
    }
    for (auto each = root.hitTest(point); each; each = each->superview()) {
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
    std::function<bool(lightmorph::Point)> isGrip,
    bool isSmall
)
    : window_(window), least_(least), isGrip_(std::move(isGrip)), isClear_(blurBehind(window)) {
    view.setBackgroundColor(isClear_ ? background.withAlphaComponent(clearness) : background);
    // Its own lights are in the window, so the compositor must not put a bar over it.
    SDL_SetWindowBordered(window, false);
    SDL_SetWindowHitTest(window, partAt, this);
    if (isSmall) {
        awaitFrame();
    } else {
        allowAnySize();
    }
}

WindowFrame::~WindowFrame() {
    SDL_RemoveEventWatch(watchFocus, this);
    SDL_SetWindowHitTest(window_, nullptr, nullptr);
    if (shown_) {
        wl_callback_destroy(shown_);
    }
}

void WindowFrame::addButtons(morphglass::View &inside, double margin, bool canFillScreen) {
    morphglass::WindowButtons::Handlers handlers{
        .close =
            [window = window_] {
                SDL_Event closing{
                    .window = {.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED, .windowID = SDL_GetWindowID(window)}
                };
                SDL_PushEvent(&closing);
            },
        .minimize = putAway(window_),
        .zoom = nullptr
    };
    if (canFillScreen) {
        handlers.zoom = [window = window_] {
            SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
        };
    }
    buttons_ = morphglass::WindowButtons::create(std::move(handlers), margin);
    inside.addSubview(buttons_);
    SDL_AddEventWatch(watchFocus, this);
}

bool WindowFrame::watchFocus(void *frame, SDL_Event *event) {
    const auto &self = *static_cast<WindowFrame *>(frame);
    const bool gains = event->type == SDL_EVENT_WINDOW_FOCUS_GAINED;
    if ((gains || event->type == SDL_EVENT_WINDOW_FOCUS_LOST) &&
        event->window.windowID == SDL_GetWindowID(self.window_)) {
        performOnMainThread([buttons = self.buttons_, gains] { buttons->setActive(gains); });
    }
    return true;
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
    if (const auto &buttons = static_cast<WindowFrame *>(frame)->buttons_; buttons && !buttons->isHidden()) {
        const auto place = buttons->frame();
        if (point->x >= place.origin.x && point->x < place.origin.x + place.size.width &&
            point->y >= place.origin.y && point->y < place.origin.y + place.size.height) {
            return SDL_HITTEST_NORMAL;
        }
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

void WindowFrame::allowAnySize() {
    SDL_SetWindowResizable(window_, true);
    SDL_SetWindowMinimumSize(window_, static_cast<int>(least_.width), static_cast<int>(least_.height));
}

// Compositors float a window that has one size only, as a dialog, unless the user has a rule for it. Once it
// is on the screen, which is when this comes, it has any.
void WindowFrame::loosen() {
    isLoose_ = true;
    allowAnySize();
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
