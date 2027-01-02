//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Scene/ImageContent.h"
#include <cstdint>
#include <filesystem>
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
    // Null when it has none.
    std::shared_ptr<const morphglass::Image> icon{};
    // Of its window in use, or 0.
    uint32_t process = 0;
    // Of its window in use. shortcut: never in niri, which does not tell; add it once its windows do.
    bool isZoomed = false;
    bool isFullScreen = false;
    // shortcut: not in Hyprland nor in a niri without Dewmorph's changes, which have nothing to bring a
    // window back with; send them to a special workspace if the Dock is ever used there.
    bool canMinimize = false;

    bool operator==(const ApplicationState &) const = default;
};

struct Workspace {
    // Its number for the compositor.
    std::string id{};
    // What its key has.
    int index = 0;
    bool isActive = false;
    bool hasWindows = false;

    bool operator==(const Workspace &) const = default;
};

// A window that is open, whether it is seen or not.
struct OpenWindow {
    // For the compositor, and in ext-foreign-toplevel-list in niri.
    std::string id{};
    // Its identifier in Wayland.
    std::string application{};
    std::string title{};
    bool isFocused = false;
    bool isMinimized = false;
    // It calls for the user.
    bool isUrgent = false;

    bool operator==(const OpenWindow &) const = default;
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

// What niri has in its configuration for all the windows.
struct NiriLook {
    double gap = 16;
    double cornerRadius = 0;
};

// With what other files add to it.
// shortcut: the last number that it has, also for a rule that is only for some windows; read the rules when
// somebody has more than one.
NiriLook niriLook(const std::filesystem::path &configuration);

// The same in niri, from what it answers to `"Windows"`, `"Workspaces"` and `"FocusedOutput"`. They have no
// identifier. It does not tell which part of its columns is in view, which is found in a picture of the
// screen: where the sides of the windows are. The picture can be null.
// shortcut: what other programs keep for themselves is over the windows, and not at another side, and only
// of the screen in use; ask for more when niri tells it.
std::vector<DesktopWindow> windowsInColumns(
    const std::string &windows,
    const std::string &workspaces,
    const std::string &screen,
    const NiriLook &look,
    const morphglass::Image *picture
);

// What to write to it to turn the screens off or on, or nothing where it is not known.
std::string requestForScreens(Compositor compositor, bool on);

// The same to end it without a question, or nothing where the session is ended.
std::string requestToLogOut(Compositor compositor);

// The windows, from what the compositor writes.
class WindowList final {
    public:
    struct Window {
        // Its identifier in Wayland, which is that of its entry in the menus.
        std::string application;
        std::string workspace{};
        uint32_t process = 0;
        bool isZoomed = false;
        bool isFullScreen = false;
        std::string title{};
        bool isMinimized = false;
        bool isUrgent = false;
    };

    explicit WindowList(Compositor compositor) : compositor_(compositor) {}

    // An event of aqua-tide or of niri, which is a line.
    void read(const char *event);

    // What Hyprland answers to `j/clients` and `j/activewindow`.
    void read(const char *windows, const char *focused);

    // The same to `j/workspaces`, `j/activeworkspace` and `j/monitors`.
    void readWorkspaces(const char *all, const char *active, const char *screens = "[]");

    // The name of the one in use, or nothing where the compositor does not tell.
    std::string screen() const;

    // Those of a screen, or of the one in use, in their order. None where the compositor does not tell.
    // shortcut: not in aqua-tide; read them when the shell is used in it.
    std::vector<Workspace> workspaces(const std::string &screen = {}) const;

    // What to write to the compositor to go to one, or nothing.
    std::string requestToGo(const std::string &workspace) const;

    // Null when no window is in use.
    const Window *focused() const;

    // All of them, in the order that they were opened.
    std::vector<OpenWindow> windows() const;

    bool canMinimize() const {
        return compositor_ == Compositor::AquaTide || tellsMinimized_;
    }

    // What to write to the compositor for one of them, or nothing.
    std::string requestToFocus(const std::string &window) const;

    std::string requestToClose(const std::string &window) const;

    std::string requestToMinimize(const std::string &window) const;

    // What to write to the compositor for the one in use, one request for each.
    std::vector<std::string> requests(WindowAction action) const;

    // The application of each program that has windows, by the number of its process.
    std::map<uint32_t, std::string> applications() const;

    // To close the windows of an application that is not the one in use.
    std::vector<std::string> requestsToQuit(const std::string &application) const;

    // To go to a window of the application, known by its identifier in any case: the one of the first of
    // these processes that has one, when there are more. Without any, to that of one of the processes, as the
    // terminal where a command runs.
    // shortcut: any of those that a single process has; ask for an activation token when that is missed.
    std::vector<std::string>
    requestsToFocus(const std::string &application, const std::vector<uint32_t> &processes = {}) const;

    private:
    Compositor compositor_;
    // Of niri, which does not without Dewmorph's changes.
    bool tellsMinimized_ = false;
    // By its number, or its address in Hyprland.
    std::map<std::string, Window> windows_;
    std::string focused_;

    struct Place {
        int index = 0;
        std::string screen;
        // The one that is in use when the workspace is. Only in niri.
        std::string window{};
    };

    // The workspaces, and the one in use.
    std::map<std::string, Place> places_;
    std::string place_;
    // The one that each screen shows, by its name.
    std::map<std::string, std::string> shown_;
};

// What the compositor tells of the windows, on a thread of its own.
// shortcut: only Hyprland, with its configuration in Lua, niri and aqua-tide; add
// wlr-foreign-toplevel-management when the shell is used in others, where the header does not name the
// application for now.
class CompositorService final {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const ApplicationState &, const std::vector<Workspace> &)>;

    // Too, with the word that a key of the user's says, and the screen in use: in Hyprland,
    // `hl.dsp.event("dewmorph:word")`.
    using WordHandler = std::function<void(const std::string &word, const std::string &screen)>;

    // The workspaces are those of the screen of this name, or of the one in use.
    explicit CompositorService(Handler changed, WordHandler told, std::string screen = {});

    ~CompositorService();

    CompositorService(const CompositorService &) = delete;

    CompositorService &operator=(const CompositorService &) = delete;

    // Called on the main thread, at once and after each change. Hyprland only tells of some of them.
    void followWindows(std::function<void(const std::vector<OpenWindow> &)> changed);

    void perform(WindowAction action);

    void focusWindow(std::string window);

    void closeWindow(std::string window);

    void minimizeWindow(std::string window);

    // Tells niri where the icons of the Dock are, from where its windows open and where they go: the last one
    // of those that come together, as while an icon grows.
    void placeDock(std::string request);

    // As `WindowList::requestsToFocus`.
    void focus(std::string application, std::vector<uint32_t> processes = {});

    // Closes its windows, as the user would.
    void quit(std::string application);

    // On the main thread, with those of `WindowList::applications`.
    void findApplications(std::function<void(std::map<uint32_t, std::string>)> found);

    void goToWorkspace(std::string id);

    // The one in use, on the main thread, or nothing where the compositor does not tell.
    void findScreen(std::function<void(const std::string &screen)> found);

    // On the main thread, with none where the compositor does not tell where they are.
    // `picture` is what the screen shows, or null.
    // shortcut: not in aqua-tide, which needs to tell of the place of its windows first.
    void findWindows(
        std::shared_ptr<const morphglass::Image> picture,
        std::function<void(std::vector<DesktopWindow>)> found
    );

    // aqua-tide locks the screen itself, and does it before the computer sleeps too. False in another
    // compositor, where something else listens to logind for it, as hypridle.
    bool lock();

    bool sleep();

    // niri ends by itself, and with it the session. To end the session under it leaves the niri of a user that
    // lingers running without a screen, and the next one that logs in finds it and goes back out. False in
    // another compositor, which logind ends.
    bool logOut();

    // Turns all the screens off, or on again.
    // shortcut: not in others, as Sway; add wlr-output-power-management when the shell is used in one.
    void setScreensOn(bool on);

    private:
    class Connection;

    // None in others.
    std::unique_ptr<Connection> connection_;
};

} // namespace dewmorph
