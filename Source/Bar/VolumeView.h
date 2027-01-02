//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include <functional>

namespace morphglass {
class ControlSlider;
class HoverGestureRecognizer;
class Timer;
} // namespace morphglass

namespace dewmorph {

// The volume as it changes, alone at the left edge of the screen for a moment, as on a phone. It can be
// dragged, and stays while it is or while the pointer is on it.
class VolumeView final : public morphglass::VisualEffectView {
    public:
    static constexpr lightmorph::Size size{52, 176};

    using VisualEffectView::VisualEffectView;

    // `group` has what is behind it, if it is known. `end` is called after its time, for it to leave.
    static std::shared_ptr<VolumeView> create(
        const std::optional<std::string> &group, std::function<void(double volume)> changed, std::function<void()> end
    );

    void setStream(const AudioStream &stream);

    // Comes to the edge of a view of this size from beyond it, or back while it leaves. Once it is there it
    // only stays.
    void enter(lightmorph::Size room);

    // Its time begins again.
    void stay();

    void leave(std::function<void()> completion);

    bool isLeaving() const {
        return isLeaving_;
    }

    // Where it is, or is going to be. Empty until it comes and once it leaves.
    const lightmorph::Rect &takenRect() const {
        return place_;
    }

    const std::shared_ptr<morphglass::ControlSlider> &slider() const {
        return slider_;
    }

    private:
    void hover(morphglass::HoverGestureRecognizer &gesture);

    std::shared_ptr<morphglass::ControlSlider> slider_;
    std::function<void()> end_;
    std::shared_ptr<morphglass::Timer> timer_;
    lightmorph::Rect place_{};
    bool isLeaving_ = false;
    bool isUnderPointer_ = false;
};

} // namespace dewmorph
