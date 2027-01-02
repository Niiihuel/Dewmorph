//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Island/LightRow.h"
#include "Language/Language.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Slider/Slider.h"

namespace dewmorph {
namespace {
using namespace morphglass;

// Placed as in the concept, and as small as what a phone's island shows on one line.
const lightmorph::Rect track{22, 0, 146, LightRow::size.height};
constexpr double iconMiddle = 197;
constexpr double iconSide = 18;

} // namespace

std::shared_ptr<LightRow> LightRow::create(std::function<void(double level)> changed) {
    std::shared_ptr<LightRow> row(new LightRow());
    row->install();

    const auto slider = std::make_shared<Slider>();
    slider->setSliderStyle(SliderStyle::Thumbless);
    slider->setThumblessTrack(7, 1.5);
    slider->setMinimumTrackTintColor(Color::white());
    slider->setMaximumTrackTintColor(Color::white().withAlphaComponent(0.1));
    slider->setAccessibilityLabel(tr("Brightness"));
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

    const auto icon = std::make_shared<ImageView>();
    icon->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    icon->setTintColor(Color::white().withAlphaComponent(0.65));
    icon->setFrame({iconMiddle - iconSide / 2, (size.height - iconSide) / 2, iconSide, iconSide});
    row->addSubview(icon);
    row->icon_ = icon;
    return row;
}

void LightRow::setLevel(double level) {
    if (!slider_->isTracking()) {
        slider_->setValue(static_cast<float>(level), isRevealed());
    }
    if (const char *symbol = level < 0.5 ? "sun.min.fill" : "sun.max.fill"; symbol != symbol_) {
        symbol_ = symbol;
        View::animate(isRevealed() ? 0.2 : 0, [&] { icon_->setImage(Image::systemNamed(symbol)); });
    }
}

} // namespace dewmorph
