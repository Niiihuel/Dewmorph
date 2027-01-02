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
constexpr double ringGap = 2;
// On macOS 27.
constexpr double formTrack = 6;
constexpr lightmorph::Size thumbSize{20, 16};
constexpr double markSide = 2;
constexpr double markTop = 6;

// The ring of the kit's goes on the thumb, which this one does not have.
class Track final : public Slider {
    public:
    std::optional<FocusEffect> focusEffect() const override {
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
    slider_->setThumblessTrack(formTrack, 0);
    slider_->setMinimumTrackTintColor(accentColor());
    slider_->setMaximumTrackTintColor(Color::label().withAlphaComponent(0.1F));
    for (const auto &symbol : {lowSymbol_, highSymbol_}) {
        symbol->setTintColor(Color::secondaryLabel());
    }
    parts_ = marks;
    for (size_t index = 0; index < marks.size(); ++index) {
        const auto mark = std::make_shared<View>();
        mark->setUserInteractionEnabled(false);
        mark->setBackgroundColor(Color::label().withAlphaComponent(0.25F));
        mark->layer()->setCornerRadius(markSide / 2);
        addSubview(mark);
        marks_.push_back(mark);
    }
    if (stopsAtMarks) {
        slider_->setMinimumTrackTintColor(slider_->maximumTrackTintColor());
        fill_ = std::make_shared<View>();
        fill_->setUserInteractionEnabled(false);
        fill_->layer()->setCornerRadius(formTrack / 2);
        addSubview(fill_);
    }
    thumb_ = std::make_shared<View>();
    thumb_->setUserInteractionEnabled(false);
    thumb_->setBackgroundColor(Color::white());
    thumb_->layer()->setCornerRadius(thumbSize.height / 2);
    thumb_->layer()->setShadowOpacity(0.2F);
    thumb_->layer()->setShadowRadius(3);
    thumb_->layer()->setShadowOffset({0, 1});
    addSubview(thumb_);
    slider_->addAction([this](const auto &) { setNeedsLayout(); }, ControlEvent::ValueChanged);
}

void SliderRow::setValue(double value) {
    if (!slider_->isTracking()) {
        slider_->setValue(static_cast<float>(value), window() != nullptr && !thumb_);
        setNeedsLayout();
    }
    if (fill_) {
        fill_->setBackgroundColor(accentColor());
    } else if (thumb_) {
        slider_->setMinimumTrackTintColor(accentColor());
    }
}

lightmorph::Size SliderRow::sizeThatFits(lightmorph::Size available) const {
    return {available.width > 0 ? available.width : usualWidth, height};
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
    if (!thumb_) {
        return;
    }
    const double room = slider_->frame().size.width - thumbSize.width;
    double part = slider_->value();
    if (fill_) {
        part = *std::ranges::min_element(parts_, {}, [part](double mark) { return std::abs(mark - part); });
        fill_->setFrame(
            {low_.track, (size.height - formTrack) / 2, part * room + thumbSize.width / 2, formTrack}
        );
    }
    thumb_->setFrame(
        {low_.track + part * room, (size.height - thumbSize.height) / 2, thumbSize.width, thumbSize.height}
    );
    for (size_t index = 0; index < marks_.size(); ++index) {
        marks_[index]->setFrame(
            {low_.track + (thumbSize.width - markSide) / 2 + parts_[index] * room,
             size.height / 2 + markTop,
             markSide,
             markSide}
        );
    }
}

} // namespace dewmorph
