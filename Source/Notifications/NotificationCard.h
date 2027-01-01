//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Notifications/NotificationService.h"
#include <optional>
#include <span>

namespace morphglass {
class Button;
class ImageView;
class Label;
class HoverGestureRecognizer;
class Timer;
} // namespace morphglass

namespace dewmorph {

// Glass over the picture of the screen of this group, or a thick material without one: glass is nothing
// without what is behind it.
template <class View = morphglass::VisualEffectView>
std::shared_ptr<View> makeGlass(const std::optional<std::string> &group) {
    using namespace morphglass;
    return group ? std::make_shared<View>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular), group)
                 : std::make_shared<View>(BlurEffect::effectWithStyle(BlurEffectStyle::SystemThickMaterial));
}

// What the glass of this group has behind it: a picture of the screen from its corner on, which is not drawn.
// It goes behind all that the panel of the desktop has.
std::shared_ptr<morphglass::BackdropSourceView>
makeBackdrop(const std::string &group, const std::shared_ptr<const morphglass::Image> &picture);

// Its text is that of the notifications, and it has no background until it is pressed but for `color`.
std::shared_ptr<morphglass::Button>
makeCapsule(std::optional<std::string> title, double radius, morphglass::Color color);

// With a spring, or at once with less motion.
void animateCards(
    const morphglass::View &view,
    const std::function<void()> &changes,
    std::function<void()> completion = {},
    double duration = 0.45
);

// A notification on glass. Those of one program lie in a pile, one behind the other, as on a Mac.
class NotificationCard final : public morphglass::VisualEffectView {
    public:
    // A little wider than the menus, as on a Mac.
    static constexpr double width = 344;
    static constexpr double cornerRadius = 24;
    // Between them, and to the edge of the screen, as the menus.
    static constexpr double gap = 8;
    // What is seen of a pile: the first one and the edges of the next.
    static constexpr size_t mostInPile = 3;
    // How much lower each one is than the one before it.
    static constexpr double pileStep = 7;

    struct Look {
        // Has all of its text and its buttons, and not the first ones.
        bool isWhole = false;
        // How many there are behind it that it stands for: a press is for all of them, and it has no buttons.
        size_t others = 0;
        // When it came.
        std::string time{};

        bool operator==(const Look &) const = default;
    };

    using VisualEffectView::VisualEffectView;

    std::function<void()> open;
    std::function<void(const std::string &action)> invoke;
    std::function<void()> close;
    // After its time, if it has any.
    std::function<void()> end;

    void show(const Notification &notification, Look look);

    const Notification &notification() const {
        return notification_;
    }

    const Look &look() const {
        return look_;
    }

    double height() const;

    // Puts those of a program, the newest first, behind each other from this point on, once they are settled.
    // Returns where they end.
    static double pile(std::span<const std::shared_ptr<NotificationCard>> cards, lightmorph::Point origin);

    // In a place of its own.
    void place(lightmorph::Point origin);

    // Where it is, or is going to be.
    const lightmorph::Rect &goal() const {
        return goal_;
    }

    // Whether it is behind another.
    bool isBehind() const {
        return depth_ > 0;
    }

    // Goes where it was placed.
    void settle();

    // Out of its view: beyond the edge of the screen, or where it is without one or when it is behind
    // another.
    void leave(std::optional<double> edge, std::function<void()> completion = {});

    // What closes it is only there for a pointer.
    bool handleKeyEvent(const morphglass::KeyEvent &event) override;

    private:
    void build();

    // At once, since what it shows does not come from anywhere.
    void layoutContent();

    void hover(morphglass::HoverGestureRecognizer &gesture);

    // After its time, but for one that waits for an answer.
    void endLater();

    void stop();

    double contentHeight() const;

    Notification notification_;
    Look look_;
    lightmorph::Rect goal_{};
    size_t depth_ = 0;
    double textHeight_ = 0;
    // All that is on it, which is not seen while it is behind another.
    std::shared_ptr<morphglass::View> body_;
    std::shared_ptr<morphglass::Button> press_;
    std::shared_ptr<morphglass::ImageView> image_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> text_;
    std::shared_ptr<morphglass::Label> time_;
    std::shared_ptr<morphglass::Button> close_;
    std::vector<std::shared_ptr<morphglass::Button>> buttons_;
    std::shared_ptr<morphglass::Timer> timer_;
    bool isHovered_ = false;
};

} // namespace dewmorph
