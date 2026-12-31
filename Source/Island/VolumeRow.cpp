//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Island/VolumeRow.h"
#include "Applications/ApplicationIcon.h"
#include "Language/Language.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include <algorithm>

namespace dewmorph {
namespace {
using namespace morphglass;

// Placed as in the concept, and as small as what a phone's island shows on one line.
const lightmorph::Rect track{22, 0, 146, VolumeRow::size.height};
constexpr double iconMiddle = 197;
constexpr double speakerSide = 18;
constexpr double applicationSide = 18;

const char *symbolFor(VolumeRow::Kind kind, double volume, bool muted) {
    if (kind == VolumeRow::Kind::Light) {
        return volume < 0.5 ? "sun.min.fill" : "sun.max.fill";
    }
    if (muted) {
        return "speaker.slash.fill";
    }
    if (volume <= 0) {
        return "speaker.fill";
    }
    return volume < 0.4 ? "speaker.wave.1.fill" : "speaker.wave.3.fill";
}

} // namespace

std::shared_ptr<VolumeRow> VolumeRow::create(const AudioStream &stream, Kind kind, Handler changed) {
    std::shared_ptr<VolumeRow> row(new VolumeRow());
    row->nodes_ = stream.nodes;
    row->name_ = stream.name;
    row->kind_ = kind;
    const bool isApplication = kind == Kind::Application;
    row->install();

    const auto slider = std::make_shared<Slider>();
    slider->setSliderStyle(SliderStyle::Thumbless);
    slider->setThumblessTrack(7, 1.5);
    slider->setMinimumTrackTintColor(Color::white());
    slider->setMaximumTrackTintColor(Color::white().withAlphaComponent(0.1));
    slider->setAccessibilityLabel(isApplication ? tr("Volume of ") + stream.name : stream.name);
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

    const double side = isApplication ? applicationSide : speakerSide;
    const auto icon = std::make_shared<ImageView>();
    icon->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    icon->setTintColor(Color::white().withAlphaComponent(0.65));
    icon->setFrame({iconMiddle - side / 2, (size.height - side) / 2, side, side});
    if (isApplication) {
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
        slider_->setValue(static_cast<float>(stream.muted ? 0 : std::min(stream.volume, 1.0)), isRevealed());
    }
    if (kind_ == Kind::Application) {
        icon_->setAlpha(stream.muted ? 0.5 : 1);
    } else if (const std::string symbol = symbolFor(kind_, stream.volume, stream.muted); symbol != symbol_) {
        symbol_ = symbol;
        // The speaker stays where it is, and its waves come and go.
        View::animate(isRevealed() ? 0.2 : 0, [&] { icon_->setImage(Image::systemNamed(symbol)); });
    }
}

} // namespace dewmorph
