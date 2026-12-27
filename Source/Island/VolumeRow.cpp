//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Island/VolumeRow.h"
#include "Applications/ApplicationIcon.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Scene/BlurFilter.h"
#include <algorithm>

namespace dewmorph {
namespace {
using namespace morphglass;

// Placed as in the concept, and as small as what a phone's island shows on one line.
const lightmorph::Rect track{22, 0, 146, VolumeRow::size.height};
constexpr double iconMiddle = 197;
constexpr double speakerSide = 22;
constexpr double applicationSide = 20;
constexpr double hiddenBlur = 8;

const char *speaker(double volume, bool muted) {
    if (muted) {
        return "speaker.slash.fill";
    }
    if (volume <= 0) {
        return "speaker.fill";
    }
    return volume < 0.4 ? "speaker.wave.1.fill" : "speaker.wave.3.fill";
}

} // namespace

std::shared_ptr<VolumeRow> VolumeRow::create(const AudioStream &stream, bool isOutput, Handler changed) {
    std::shared_ptr<VolumeRow> row(new VolumeRow());
    row->nodes_ = stream.nodes;
    row->name_ = stream.name;
    row->isOutput_ = isOutput;
    row->setAlpha(0);
    row->setAnimatableData({hiddenBlur});

    const auto slider = std::make_shared<Slider>();
    slider->setSliderStyle(SliderStyle::Thumbless);
    slider->setThumblessTrack(8, 1.4);
    slider->setMinimumTrackTintColor(Color::white());
    slider->setMaximumTrackTintColor(Color::white().withAlphaComponent(0.1));
    slider->setAccessibilityLabel(isOutput ? "Volume" : "Volume of " + stream.name);
    slider->setFrame(track);
    slider->addAction(
        [changed = std::move(changed), weak = std::weak_ptr<Slider>(slider)](const auto &) {
            if (const auto slider = weak.lock()) {
                changed(slider->value());
            }
        },
        ControlEvent::ValueChanged
    );
    row->addSubview(slider);
    row->slider_ = slider;

    const double side = isOutput ? speakerSide : applicationSide;
    const auto icon = std::make_shared<ImageView>();
    icon->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    icon->setTintColor(Color::white().withAlphaComponent(0.65));
    icon->setFrame({iconMiddle - side / 2, (size.height - side) / 2, side, side});
    if (!isOutput) {
        const auto image = applicationIcon(stream.iconNames);
        icon->setImage(image ? image : Image::systemNamed("waveform"));
    }
    row->addSubview(icon);
    row->icon_ = icon;

    row->setStream(stream);
    return row;
}

void VolumeRow::setStream(const AudioStream &stream) {
    if (!slider_->isTracking()) {
        slider_->setValue(static_cast<float>(stream.muted ? 0 : std::min(stream.volume, 1.0)), revealed_);
    }
    if (!isOutput_) {
        icon_->setAlpha(stream.muted ? 0.5 : 1);
    } else if (const std::string symbol = speaker(stream.volume, stream.muted); symbol != symbol_) {
        symbol_ = symbol;
        // The speaker stays where it is, and its waves come and go.
        View::animate(revealed_ ? 0.2 : 0, [&] { icon_->setImage(Image::systemNamed(symbol)); });
    }
}

void VolumeRow::setRevealed(bool revealed, double delay) {
    if (std::exchange(revealed_, revealed) == revealed) {
        return;
    }
    const AnimationOptions options(
        revealed ? AnimationCurve::EaseOut : AnimationCurve::EaseIn, 1, false, false, false, true
    );
    View::animate(revealed ? 0.3 : 0.2, delay, options, [&] {
        setAlpha(revealed ? 1 : 0);
        setAnimatableData({revealed ? 0 : hiddenBlur});
    });
}

void VolumeRow::animatableDataDidChange() {
    const double radius = animatableData().front();
    if (radius <= 0.01) {
        layer()->setFilters({});
        blur_.reset();
        return;
    }
    if (!blur_) {
        blur_ = std::make_shared<lightmorph::BlurFilter>();
        layer()->setFilters({blur_});
    }
    blur_->setRadius(radius);
}

} // namespace dewmorph
