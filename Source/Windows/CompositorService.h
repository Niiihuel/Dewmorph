//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/ImageContent.h"
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace dewmorph {

enum class Compositor : uint8_t { Other, AquaTide, Hyprland, Niri };

// The one that this runs in, as it tells its programs.
Compositor currentCompositor();

// The application in use.
struct ApplicationState {
    // As people call it. None is in use without one.
    std::string name{};
    // Of its window in use. shortcut: never in niri, which does not tell; add it once its windows do.
    bool isZoomed = false;
    bool isFullScreen = false;
    // shortcut: not in Hyprland nor in niri, which have nothing to bring a window back with; send them to a
    // special workspace once the shell has a dock.
    bool canMinimize = false;

    bool operator==(const ApplicationState &) const = default;
};

// What can be asked for the window in use. To quit closes all the windows of its application.
enum class WindowAction : uint8_t { Quit, Close, Minimize, Zoom, FullScreen };

// A window that is on the screen.
struct DesktopWindow {
    // In ext-foreign-toplevel-list, to take its picture.
    std::string identifier{};
    // In points, from the corner that all the screens are placed from.
    lightmorph::Rect frame{};
    // Of its corners, which the compositor cuts.
    double cornerRadius = 0;
};

// Those that can be seen, the first over the others, from what Hyprland answers to `j/clients`, `j/monitors`
// and `j/getoption decoration:rounding`.
std::vector<DesktopWindow>
windowsOnScreen(const std::string &windows, const std::string &screens, const std::string &rounding);

// What to write to it to turn the screens off or on, or nothing where it is not known.
std::string requestForScreens(Compositor compositor, bool on);

// The windows, from what the compositor writes.
class WindowList final {
    public:
    struct Window {
        // Its identifier in Wayland, which is that of its entry in the menus.
        std::string application;
        bool isZoomed = false;
        bool isFullScreen = false;
    };

    explicit WindowList(Compositor compositor) : compositor_(compositor) {}

    // An event of aqua-tide or of niri, which is a line.
    void read(const char *event);

    // What Hyprland answers to `j/clients` and `j/activewindow`.
    void read(const char *windows, const char *focused);

    // Null when no window is in use.
    const Window *focused() const;

    // What to write to the compositor for it, one request for each.
    std::vector<std::string> requests(WindowAction action) const;

    // To go to a window of the application, known by its identifier in any case. None when it has no window.
    std::vector<std::string> requestsToFocus(const std::string &application) const;

    private:
    Compositor compositor_;
    // By its number, or its address in Hyprland.
    std::map<std::string, Window> windows_;
    std::string focused_;
};

// What the compositor tells of the windows, on a thread of its own.
// shortcut: only Hyprland, with its configuration in Lua, niri and aqua-tide; add
// wlr-foreign-toplevel-management when the shell is used in others, where the header does not name the
// application for now.
class CompositorService final {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const ApplicationState &)>;

    // Too, with the word that a key of the user's says: in Hyprland, `hl.dsp.event("dewmorph:word")`.
    using WordHandler = std::function<void(const std::string &word)>;

    explicit CompositorService(Handler changed, WordHandler told);

    ~CompositorService();

    CompositorService(const CompositorService &) = delete;

    CompositorService &operator=(const CompositorService &) = delete;

    void perform(WindowAction action);

    void focus(std::string application);

    // On the main thread, with none where the compositor does not tell where they are.
    // shortcut: only in Hyprland; aqua-tide needs to tell of the place of its windows first.
    void findWindows(std::function<void(std::vector<DesktopWindow>)> found);

    // aqua-tide locks the screen itself, and does it before the computer sleeps too. False in another
    // compositor, where something else listens to logind for it, as hypridle.
    bool lock();

    bool sleep();

    // Turns all the screens off, or on again.
    // shortcut: not in others, as Sway; add wlr-output-power-management when the shell is used in one.
    void setScreensOn(bool on);

    private:
    class Connection;

    // None in others.
    std::unique_ptr<Connection> connection_;
};

} // namespace dewmorph
