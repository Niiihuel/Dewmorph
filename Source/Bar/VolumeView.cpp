//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Bar/VolumeView.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/ControlTile/ControlSlider.h"
#include "Notifications/NotificationCard.h"

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double margin = 16;
// As long as the island has what it tells.
constexpr double duration = 1.5;

} // namespace

std::shared_ptr<VolumeView> VolumeView::create(
    const std::optional<std::string> &group, std::function<void(double volume)> changed, std::function<void()> end
) {
    const auto view = makeGlass<VolumeView>(group);
    view->end_ = std::move(end);
    view->setBounds({0, 0, size.width, size.height});
    view->setContinuousCornerRadius(size.width / 2);
    const auto slider = ControlSlider::create("speaker.fill", tr("Sound"));
    slider->setShowsGlass(false);
    slider->setFrame(view->bounds());
    slider->addAction(
        [changed = std::move(changed), weak = std::weak_ptr(slider)](const auto &) {
            if (const auto slider = weak.lock()) {
                changed(slider->value());
            }
        },
        ControlEvent::ValueChanged
    );
    view->contentView()->addSubview(slider);
    view->slider_ = slider;
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(view, &VolumeView::hover);
    view->addGestureRecognizer(hover);
    return view;
}

void VolumeView::setStream(const AudioStream &stream) {
    const double volume = heardVolume(stream);
    slider_->setValue(static_cast<float>(volume), true);
    slider_->setSymbol(
        stream.muted   ? "speaker.slash.fill"
        : volume <= 0  ? "speaker.fill"
        : volume < 0.4 ? "speaker.wave.1.fill"
                       : "speaker.wave.3.fill"
    );
}

void VolumeView::enter(lightmorph::Size room) {
    const lightmorph::Rect place{margin, (room.height - size.height) / 2, size.width, size.height};
    const bool isNew = std::exchange(place_, place).size.width == 0;
    if (!isNew) {
        setFrame(place);
        return;
    }
    if (!std::exchange(isLeaving_, false)) {
        View::performWithoutAnimation([&] { setFrame({-size.width, place.origin.y, size.width, size.height}); });
    }
    setUserInteractionEnabled(true);
    animateCards(*this, [&] { setFrame(place); });
    stay();
}

void VolumeView::stay() {
    if (timer_) {
        timer_->invalidate();
        timer_.reset();
    }
    if (!window() || isLeaving_) {
        return;
    }
    timer_ = Timer::create(duration, false, [weak = weak_from_this()](Timer &) {
        const auto self = std::static_pointer_cast<VolumeView>(weak.lock());
        if (!self) {
            return;
        }
        if (self->isUnderPointer_ || self->slider_->isTracking()) {
            self->stay();
            return;
        }
        // It may take this away.
        const auto end = self->end_;
        end();
    });
    window()->eventDispatcher()->addTimer(timer_);
}

void VolumeView::leave(std::function<void()> completion) {
    if (timer_) {
        timer_->invalidate();
        timer_.reset();
    }
    isLeaving_ = true;
    setUserInteractionEnabled(false);
    auto outside = std::exchange(place_, {});
    outside.origin.x = -size.width;
    animateCards(*this, [&] { setFrame(outside); }, std::move(completion));
}

void VolumeView::hover(HoverGestureRecognizer &gesture) {
    isUnderPointer_ = gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
}

} // namespace dewmorph
