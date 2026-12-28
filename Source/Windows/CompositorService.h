//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace dewmorph {

// The application in use.
struct ApplicationState {
    // As people call it. None is in use without one.
    std::string name{};
    // Of its window in use.
    bool isZoomed = false;
    bool isFullScreen = false;

    bool operator==(const ApplicationState &) const = default;
};

// What can be asked for the window in use. To quit closes all the windows of its application.
enum class WindowAction : uint8_t { Quit, Close, Minimize, Zoom, FullScreen };

// The windows, from the events that aqua-tide writes, one in each line.
class WindowList final {
    public:
    struct Window {
        // Its identifier in Wayland, which is that of its entry in the menus.
        std::string application;
        bool isZoomed = false;
        bool isFullScreen = false;
    };

    void read(const char *event);

    // Null when no window is in use.
    const Window *focused() const;

    // What to write to the compositor for it, one request for each.
    std::vector<std::string> requests(WindowAction action) const;

    private:
    std::map<int, Window> windows_;
    int focused_ = 0;
};

// What the compositor tells of the windows, on a thread of its own.
// shortcut: only aqua-tide, through its socket; add niri's socket and wlr-foreign-toplevel-management when
// the shell is used in other compositors, where the header does not name the application for now.
class CompositorService final {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const ApplicationState &)>;

    explicit CompositorService(Handler changed);

    ~CompositorService();

    CompositorService(const CompositorService &) = delete;

    CompositorService &operator=(const CompositorService &) = delete;

    void perform(WindowAction action);

    // It locks the screen itself, and does it before the computer sleeps too. False when it is another
    // compositor, which does not.
    bool lock();

    bool sleep();

    private:
    class Connection;

    // None in another compositor.
    std::unique_ptr<Connection> connection_;
};

} // namespace dewmorph
