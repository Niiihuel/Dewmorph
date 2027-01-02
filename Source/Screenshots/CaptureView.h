//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Screenshots/CaptureBar.h"
#include "Screenshots/CaptureOptions.h"

namespace morphglass {
class HoverGestureRecognizer;
class ImageView;
class PanGestureRecognizer;
class ShapeView;
class Timer;
class ViewController;
} // namespace morphglass

namespace dewmorph {

// Over all of the screen while the user chooses what to take, as Shift-Command-5 and Shift-Command-4 do on a
// Mac.
class CaptureView final : public morphglass::View {
    public:
    enum class Kind : uint8_t {
        // With the bar at the bottom.
        Bar,
        // With only a cross, that takes the part that it draws at once.
        Cross
    };

    struct Handlers {
        std::function<void(const CaptureOptions &options)> changed;
        // The dialog cannot be under this.
        std::function<void()> chooseFolder;
        // With what is to be taken, or nothing when the user leaves it. It takes this away.
        std::function<void(std::optional<CaptureTarget> target)> end;
        // After it begins to wait, or its bar moves then.
        std::function<void()> moved;
    };

    // `picture` is what the screen shows, to stay there, or null, and `behind` is for the glass of the bar,
    // which has the same picture without it. `canRecord` says whether there can be a video now.
    static std::shared_ptr<CaptureView> create(
        Kind kind,
        CaptureOptions options,
        const CaptureActions &actions,
        bool canRecord,
        std::vector<AudioInput> microphones,
        const std::shared_ptr<const morphglass::Image> &picture,
        const std::shared_ptr<const morphglass::Image> &behind,
        const std::shared_ptr<morphglass::ViewController> &presenter,
        Handlers handlers
    );

    ~CaptureView() override;

    // The size of the screen, once the panel has it.
    void enter(lightmorph::Size room);

    // What Return, Escape and the space bar do.
    void take();

    void cancel();

    void changeCross();

    // Whether it only has its bar, until its time comes. All the rest of the screen can be used then.
    bool isWaiting() const {
        return seconds_ > 0;
    }

    // Of the bar while it waits, and empty before.
    lightmorph::Rect takenRect() const;

    const CaptureOptions &options() const {
        return options_;
    }

    // Null with a cross.
    const std::shared_ptr<CaptureBar> &bar() const {
        return bar_;
    }

    // What is chosen of the screen. Empty while nothing is.
    lightmorph::Rect part() const;

    // The window under the pointer, or null.
    const DesktopWindow *windowUnder() const {
        return over_;
    }

    // Whether the screen stays as it was.
    bool isFrozen() const;

    // Its menu, or null while it is closed.
    std::shared_ptr<MenuController> menu() const {
        return menu_.lock();
    }

    std::shared_ptr<morphglass::View> hitTest(lightmorph::Point point) override;

    void touchesBegan(const morphglass::Touches &touches, const morphglass::Event &event) override;

    void touchesMoved(const morphglass::Touches &touches, const morphglass::Event &event) override;

    void touchesEnded(const morphglass::Touches &touches, const morphglass::Event &event) override;

    void touchesCancelled(const morphglass::Touches &touches, const morphglass::Event &event) override;

    private:
    // The sides of the part that a press takes. None of them, for all of it.
    struct Sides {
        bool left = false;
        bool right = false;
        bool top = false;
        bool bottom = false;

        bool operator==(const Sides &) const = default;
    };

    struct Drag {
        lightmorph::Point start{};
        lightmorph::Rect part{};
        // Nothing for a new part.
        std::optional<Sides> sides{};
    };

    CaptureView() = default;

    // What a press there would do.
    std::optional<Sides> sidesAt(lightmorph::Point point) const;

    void setOptions(CaptureOptions options);

    // Shows what the mode has.
    void update();

    void layoutPart();

    void placeBar(bool isSlow);

    void hover(morphglass::HoverGestureRecognizer &gesture);

    void moveBar(morphglass::PanGestureRecognizer &gesture);

    // The pointer, and what is said beside it or tinted under it.
    void follow(lightmorph::Point point);

    void drag(lightmorph::Point point);

    void openOptions();

    // At once, or after the seconds of the options.
    void end(CaptureTarget target);

    void tick();

    Kind kind_ = Kind::Bar;
    CaptureOptions options_;
    CaptureActions actions_;
    std::vector<AudioInput> microphones_;
    Handlers handlers_;
    std::weak_ptr<morphglass::ViewController> presenter_;
    // What the screen showed when this came, and where it is seen again.
    std::shared_ptr<const morphglass::Image> picture_;
    std::shared_ptr<morphglass::ImageView> frozen_;
    // What is behind the glass, or null without it.
    std::shared_ptr<morphglass::View> source_;
    bool isIn_ = false;
    std::vector<DesktopWindow> windows_;
    const DesktopWindow *over_ = nullptr;
    lightmorph::Point pointer_{-1, -1};
    // By a press that is for what is here, and not the one that closes the menu.
    bool isPressed_ = false;
    std::optional<Drag> drag_;
    CaptureTarget target_;
    int seconds_ = 0;
    std::shared_ptr<morphglass::Timer> timer_;

    std::shared_ptr<CaptureBar> bar_;
    // From its place at the bottom.
    lightmorph::Point barOffset_{};
    // Above, below, at the left and at the right of the part.
    std::vector<std::shared_ptr<morphglass::View>> shades_;
    std::shared_ptr<morphglass::ShapeView> outline_;
    std::vector<std::shared_ptr<morphglass::View>> handles_;
    std::shared_ptr<morphglass::View> tint_;
    // The size beside the pointer, with its white edge, and how far each is from its place.
    std::vector<std::pair<std::shared_ptr<morphglass::Label>, lightmorph::Point>> sizes_;
    std::weak_ptr<MenuController> menu_;
};

} // namespace dewmorph
