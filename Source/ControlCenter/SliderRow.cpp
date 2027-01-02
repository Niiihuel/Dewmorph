//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "ControlCenter/SliderRow.h"
#include "Appearance/Accent.h"
#include "Language/Language.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

// Measured on macOS 26, with the ends of each slider below.
constexpr double height = 24;
constexpr double trackHeight = 4;
constexpr double symbolSize = 13;
// Between these widths the second symbol leaves its room to the track.
constexpr double narrow = 146;
constexpr double wide = 176;
constexpr double narrowEnd = 18;
constexpr double usualWidth = 240;
constexpr double plainWidth = 200;
constexpr double ringGap = 2;

// The ring of the kit's goes on the thumb, which this one does not have out of a form.
class Track final : public Slider {
    public:
    std::optional<FocusEffect> focusEffect() const override {
        if (sliderStyle() == SliderStyle::Default) {
            return Slider::focusEffect();
        }
        const auto track = trackRectForBounds(bounds());
        return FocusEffect{
            {track.origin.x - ringGap,
             track.origin.y - ringGap,
             track.size.width + 2 * ringGap,
             track.size.height + 2 * ringGap},
            track.size.height / 2 + ringGap
        };
    }
};

} // namespace

std::shared_ptr<SliderRow> SliderRow::brightness(std::function<void(double)> changed) {
    return create(tr("Display"), {"sun.min.fill", 23, 36}, {"sun.max.fill", 23.5, 37}, std::move(changed));
}

std::shared_ptr<SliderRow> SliderRow::volume(std::function<void(double)> changed) {
    return volume(tr("Sound"), std::move(changed));
}

std::shared_ptr<SliderRow> SliderRow::volume(const char *name, std::function<void(double)> changed) {
    return create(name, {"speaker.fill", 21, 34}, {"speaker.wave.3.fill", 26.5, 43}, std::move(changed));
}

std::shared_ptr<SliderRow> SliderRow::microphone(std::function<void(double)> changed) {
    return create(tr("Input volume"), {"mic", 21, 34}, {"mic.fill", 26.5, 43}, std::move(changed));
}

std::shared_ptr<SliderRow> SliderRow::glass(std::function<void(double)> changed) {
    return create("Liquid Glass", {"glass.clear", 18, 31.5}, {"glass.tinted", 18, 32}, std::move(changed));
}

std::shared_ptr<SliderRow> SliderRow::plain(const char *name, std::function<void(double)> changed) {
    return create(name, {nullptr, 0, 0}, {nullptr, 0, 0}, std::move(changed));
}

std::shared_ptr<SliderRow>
SliderRow::create(const char *name, const End &low, const End &high, std::function<void(double)> changed) {
    const auto row = std::make_shared<SliderRow>();
    row->low_ = low;
    row->high_ = high;
    const auto symbol = [&](const End &end) {
        const auto symbol = std::make_shared<ImageView>(
            !end.symbol ? nullptr
                        : Image::systemNamed(end.symbol, ImageSymbolConfiguration::withPointSize(symbolSize))
        );
        symbol->setTintColor(Color::label());
        const auto size = symbol->sizeThatFits({});
        symbol->setBounds({0, 0, size.width, size.height});
        row->addSubview(symbol);
        return symbol;
    };
    row->lowSymbol_ = symbol(low);
    row->highSymbol_ = symbol(high);
    const auto slider = std::make_shared<Track>();
    slider->setSliderStyle(SliderStyle::Thumbless);
    slider->setThumblessTrack(trackHeight, 1.5);
    slider->setMinimumTrackTintColor(Color::label());
    slider->setMaximumTrackTintColor(Color::label().withAlphaComponent(0.15));
    slider->setAccessibilityLabel(name);
    slider->addAction(
        [changed = std::move(changed), weak = std::weak_ptr(slider)](const auto &) {
            if (const auto slider = weak.lock()) {
                changed(slider->value());
            }
        },
        ControlEvent::ValueChanged
    );
    row->addSubview(slider);
    row->slider_ = slider;
    return row;
}

void SliderRow::setForForm(const std::vector<double> &marks, bool stopsAtMarks) {
    slider_->setSliderStyle(SliderStyle::Default);
    slider_->setMinimumTrackTintColor(accentColor());
    slider_->setMaximumTrackTintColor({});
    for (const auto &symbol : {lowSymbol_, highSymbol_}) {
        symbol->setTintColor(Color::secondaryLabel());
    }
    slider_->setTicks({marks.begin(), marks.end()}, stopsAtMarks);
}

void SliderRow::setValue(double value) {
    if (!slider_->isTracking()) {
        slider_->setValue(static_cast<float>(value), window() != nullptr);
    }
    if (slider_->sliderStyle() == SliderStyle::Default) {
        slider_->setMinimumTrackTintColor(accentColor());
    }
}

lightmorph::Size SliderRow::sizeThatFits(lightmorph::Size available) const {
    return {available.width > 0 ? available.width : hasSymbols() ? usualWidth : plainWidth, height};
}

void SliderRow::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    lowSymbol_->setCenter({low_.middle, size.height / 2});
    highSymbol_->setCenter({size.width - high_.middle, size.height / 2});
    const double shown = std::clamp((size.width - narrow) / (wide - narrow), 0.0, 1.0);
    highSymbol_->setAlpha(static_cast<float>(shown));
    const double end = std::lerp(narrowEnd, high_.track, shown);
    slider_->setFrame({low_.track, 0, size.width - low_.track - end, size.height});
}

} // namespace dewmorph
