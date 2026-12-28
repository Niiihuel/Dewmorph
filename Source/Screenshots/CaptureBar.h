//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Screenshots/CaptureOptions.h"
#include <optional>

namespace morphglass {
class Button;
class Label;
} // namespace morphglass

namespace dewmorph {

// The bar at the bottom of a Mac's screen that asks what to take: to close it, the screen, a window or a part
// of it, the same three for a video, the options, and the button that takes it.
class CaptureBar final : public morphglass::VisualEffectView {
    public:
    static constexpr double height = 52;

    struct Actions {
        std::function<void(CaptureMode mode, bool records)> choose;
        std::function<void()> openOptions;
        std::function<void()> take;
        std::function<void()> close;
    };

    // Over the picture of the screen of this group, or a thick material without one. Windows and videos are
    // not offered where they cannot be had.
    static std::shared_ptr<CaptureBar>
    create(const std::optional<std::string> &group, Actions actions, bool hasWindows, bool canRecord);

    using VisualEffectView::VisualEffectView;

    void setMode(CaptureMode mode, bool records);

    // What is left before it is taken, in the place of the button, or nothing. Only closing it is possible
    // meanwhile.
    void setSeconds(std::optional<int> seconds);

    // A window is taken with a press on it, and has no button.
    double width() const;

    const std::shared_ptr<morphglass::Button> &optionsButton() const {
        return options_;
    }

    private:
    struct Mode {
        CaptureMode mode;
        bool records;
        std::shared_ptr<morphglass::Button> button;
    };

    // Returns where the next one starts.
    double addModes(bool records, bool hasWindows, double left);

    void addLine(double x);

    Actions actions_;
    std::vector<Mode> modes_;
    std::shared_ptr<morphglass::Button> options_;
    std::shared_ptr<morphglass::Button> take_;
    std::shared_ptr<morphglass::Label> takeTitle_;
    CaptureMode mode_ = CaptureMode::Screen;
    bool records_ = false;
};

} // namespace dewmorph
