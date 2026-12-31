//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"

namespace morphglass {
class Button;
class HoverGestureRecognizer;
class PanGestureRecognizer;
class Timer;
} // namespace morphglass

namespace dewmorph {

// The screenshot that was just taken, small, in the corner of the screen for a moment, as on a Mac. A press
// opens it, a drag to the edge sends it away, one to anywhere else takes it to a window, and it stays while the pointer is on it. What else can be done
// with it is at its foot. It is on glass, where a Mac has a white edge.
class ThumbnailView final : public morphglass::VisualEffectView {
    public:
    static constexpr double longestSide = 180;

    struct Tool {
        const char *symbol;
        const char *label;
        std::function<void()> act;
    };

    using VisualEffectView::VisualEffectView;

    // `group` has what is behind it, if it is known. `end` is called once, after its time or a press, for it
    // to leave.
    static std::shared_ptr<ThumbnailView> create(
        const std::optional<std::string> &group,
        const std::shared_ptr<const morphglass::Image> &picture,
        std::function<void()> open,
        const std::vector<Tool> &tools,
        std::function<void()> end,
        std::function<void()> dragOut = {}
    );

    // Comes to the corner of a view of this size from beyond its edge. After the first time it only stays
    // there.
    void enter(lightmorph::Size room);

    void leave(std::function<void()> completion);

    // Where it is, or is going to be. Empty until it comes and once it leaves.
    const lightmorph::Rect &takenRect() const {
        return corner_;
    }

    private:
    // Of the kit: what a press on it does, and then it leaves.
    void add(const std::shared_ptr<morphglass::Button> &button, std::function<void()> act);

    void hover(morphglass::HoverGestureRecognizer &gesture);

    void drag(morphglass::PanGestureRecognizer &gesture);

    void endLater();

    std::function<void()> end_;
    std::function<void()> dragOut_;
    std::shared_ptr<morphglass::Timer> timer_;
    lightmorph::Rect corner_{};
};

} // namespace dewmorph
