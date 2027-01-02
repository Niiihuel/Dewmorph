//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include <functional>
#include <memory>
#include <optional>

namespace dewmorph {

// Where a page comes from. One that is there at once takes the place of the other without moving.
enum class PageWay { Forward, Back, AtOnce };

// The pages of a window, which take each other's place as those of the navigation controller of the kit do.
// Where each one is in the past is for who has them, which goes back to any of them: this has only the one
// that is seen.
class PageStack final {
    public:
    // In `room`, which is in the view of `owner`.
    PageStack(morphglass::ViewController &owner, morphglass::View &room);

    void show(const std::shared_ptr<morphglass::ViewController> &page, PageWay way);

    // The same with a view that has no controller.
    void show(const std::shared_ptr<morphglass::View> &page, PageWay way);

    // Called when a page comes in the place of one that had the keyboard, which is then for it.
    void setTakeKeyboard(std::function<void()> take) {
        state_->takeKeyboard = std::move(take);
    }

    void place(const lightmorph::Rect &frame);

    // What of them is a bar, under that of the window: the titles over a list.
    void setHead(double height);

    void setHidden(bool isHidden);

    private:
    struct Wanted {
        std::shared_ptr<morphglass::ViewController> page;
        PageWay way;
    };

    // Of a page, and of what it asks for when it ends, which may be after this is gone.
    struct State {
        std::shared_ptr<morphglass::NavigationController> pages;
        std::function<void()> takeKeyboard;
        std::shared_ptr<double> head = std::make_shared<double>(0);
        // The last one that was asked for while another was on its way.
        std::optional<Wanted> wanted;
    };

    static void show(const std::shared_ptr<State> &state, Wanted wanted);

    const std::shared_ptr<State> state_;
};

} // namespace dewmorph
