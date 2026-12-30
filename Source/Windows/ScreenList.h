//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

struct timespec;
struct wl_display;

namespace dewmorph {

// The names of the screens that the compositor has, such as `eDP-1`, as they come and go. On a connection of
// its own, without a window.
class ScreenList final {
    public:
    // Null without a compositor.
    static std::unique_ptr<ScreenList> connect();

    ~ScreenList();

    ScreenList(const ScreenList &) = delete;

    ScreenList &operator=(const ScreenList &) = delete;

    // In the order that the compositor tells of them. One without a name is of an old compositor.
    std::vector<std::string> names() const;

    // Until something changes, a signal comes or the time is over, if there is one. The signals that are
    // blocked are not meanwhile. False once the compositor is gone.
    bool wait(const timespec *time);

    // In a program that was forked from the one that has it, which leaves it as it is.
    void abandon();

    private:
    struct State;

    explicit ScreenList(wl_display *display);

    std::unique_ptr<State> state_;
};

// The one that has what there is once in the desktop, as its notifications: the one that had it while it is
// there, then that of the computer itself, and then the first one.
std::string mainScreen(const std::vector<std::string> &screens, const std::optional<std::string> &before);

} // namespace dewmorph
