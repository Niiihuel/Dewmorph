//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Plugins/PluginView.h"
#include "Images/ImageFile.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Status/StatusIcons.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double stackedLabelSize = 7.0;
constexpr double stackedValueSize = 11.0;

constexpr double pairTextSize = 9.2;

constexpr double defaultTextSize = 12.5;
constexpr double defaultSymbolSize = 14.0;
constexpr double defaultMeterWidth = 28.0;
constexpr double meterHeight = 6.0;
constexpr double defaultImageSide = 18.0;
// For the densest screens.
constexpr double imageScale = 3.0;
constexpr double mutedAlpha = 0.62F;
constexpr double trackAlpha = 0.22F;

std::shared_ptr<Label> makeLabel(Font font, TextAlignment alignment) {
    const auto label = std::make_shared<Label>();
    label->setFont(std::move(font));
    label->setTextAlignment(alignment);
    label->setNumberOfLines(1);
    label->setUserInteractionEnabled(false);
    return label;
}

bool sameStructure(const std::vector<PluginSegment> &a, const std::vector<PluginSegment> &b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].kind != b[i].kind) {
            return false;
        }
    }
    return true;
}

} // namespace

Color pluginToneColor(PluginTone tone) {
    switch (tone) {
        case PluginTone::Default:
            return inkColor();
        case PluginTone::Muted:
            return inkColor().withAlphaComponent(mutedAlpha);
        case PluginTone::Accent:
            return Color::tintColor();
        case PluginTone::Green:
            return Color::systemGreen();
        case PluginTone::Yellow:
            return Color::systemYellow();
        case PluginTone::Orange:
            return Color::systemOrange();
        case PluginTone::Red:
            return Color::systemRed();
        case PluginTone::Blue:
            return Color::systemBlue();
        case PluginTone::Cyan:
            return Color::systemCyan();
        case PluginTone::Purple:
            return Color::systemPurple();
        case PluginTone::Pink:
            return Color::systemPink();
    }
    return inkColor();
}

Color pluginColor(const PluginColor &color) {
    if (color.rgb) {
        const uint32_t rgb = *color.rgb;
        return Color(
            static_cast<float>((rgb >> 16) & 0xFF) / 255.0F,
            static_cast<float>((rgb >> 8) & 0xFF) / 255.0F,
            static_cast<float>(rgb & 0xFF) / 255.0F
        );
    }
    return pluginToneColor(color.tone);
}

std::shared_ptr<PluginView> PluginView::create() {
    std::shared_ptr<PluginView> view(new PluginView());
    view->setUserInteractionEnabled(false);
    return view;
}

void PluginView::setSegments(const std::vector<PluginSegment> &segments) {
    if (segments == segments_) {
        return;
    }
    const bool rebuildNeeded = !sameStructure(segments_, segments);
    segments_ = segments;
    if (rebuildNeeded) {
        rebuild();
    }
    for (size_t i = 0; i < segments_.size(); ++i) {
        apply(i, segments_[i]);
    }
    setNeedsLayout();
}

void PluginView::rebuild() {
    for (const Slot &slot : slots_) {
        slot.container->removeFromSuperview();
    }
    slots_.clear();
    slots_.reserve(segments_.size());
    for (const PluginSegment &seg : segments_) {
        Slot slot;
        slot.kind = seg.kind;
        slot.container = std::make_shared<View>();
        slot.container->setUserInteractionEnabled(false);
        switch (seg.kind) {
            case SegmentKind::Stacked:
                slot.first = makeLabel(Font::systemFont(stackedLabelSize, FontWeight::Semibold), TextAlignment::Center);
                slot.second = makeLabel(Font::systemFont(stackedValueSize, FontWeight::Bold), TextAlignment::Center);
                slot.container->addSubview(slot.first);
                slot.container->addSubview(slot.second);
                break;
            case SegmentKind::Pair:
                slot.first = makeLabel(Font::systemFont(pairTextSize, FontWeight::Semibold), TextAlignment::Left);
                slot.second = makeLabel(Font::systemFont(pairTextSize, FontWeight::Semibold), TextAlignment::Left);
                slot.container->addSubview(slot.first);
                slot.container->addSubview(slot.second);
                break;
            case SegmentKind::Text:
                slot.first = makeLabel(
                    Font::systemFont(seg.size > 0 ? seg.size : defaultTextSize, FontWeight::Medium),
                    TextAlignment::Left
                );
                slot.container->addSubview(slot.first);
                break;
            case SegmentKind::Symbol:
            case SegmentKind::Image:
                slot.symbol = std::make_shared<ImageView>();
                slot.symbol->setUserInteractionEnabled(false);
                slot.container->addSubview(slot.symbol);
                break;
            case SegmentKind::Meter:
                slot.container->setBackgroundColor(inkColor().withAlphaComponent(trackAlpha));
                slot.container->layer()->setCornerRadius(meterHeight / 2);
                slot.container->setClipsToBounds(true);
                slot.fill = std::make_shared<View>();
                slot.fill->setUserInteractionEnabled(false);
                slot.fill->layer()->setCornerRadius(meterHeight / 2);
                slot.container->addSubview(slot.fill);
                break;
        }
        addSubview(slot.container);
        slots_.push_back(std::move(slot));
    }
}

void PluginView::apply(size_t index, const PluginSegment &seg) {
    Slot &slot = slots_[index];
    slot.minWidth = seg.minWidth;
    switch (seg.kind) {
        case SegmentKind::Stacked:
            slot.first->setText(seg.label);
            slot.first->setTextColor(pluginColor(seg.labelColor));
            slot.second->setText(seg.value);
            slot.second->setTextColor(pluginColor(seg.valueColor));
            break;
        case SegmentKind::Pair:
            slot.first->setText(seg.label);
            slot.first->setTextColor(pluginColor(seg.labelColor));
            slot.second->setText(seg.value);
            slot.second->setTextColor(pluginColor(seg.valueColor));
            break;
        case SegmentKind::Text: {
            const double size = seg.size > 0 ? seg.size : defaultTextSize;
            if (slot.first->font().pointSize() != size) {
                slot.first->setFont(Font::systemFont(size, FontWeight::Medium));
            }
            slot.first->setText(seg.value);
            slot.first->setTextColor(pluginColor(seg.valueColor));
            break;
        }
        case SegmentKind::Symbol: {
            const double size = seg.size > 0 ? seg.size : defaultSymbolSize;
            if (slot.symbolName != seg.value || slot.symbolSize != size) {
                slot.symbolName = seg.value;
                slot.symbolSize = size;
                slot.symbol->setImage(Image::systemNamed(
                    seg.value, ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Semibold)
                ));
            }
            slot.symbol->setTintColor(pluginColor(seg.valueColor));
            break;
        }
        case SegmentKind::Image: {
            const double side = seg.size > 0 ? std::min(seg.size, viewHeight) : defaultImageSide;
            if (slot.symbolName != seg.value || slot.symbolSize != side) {
                slot.symbolName = seg.value;
                slot.symbolSize = side;
                const int pixels = static_cast<int>(std::ceil(side * imageScale));
                const auto image = vectorImage(seg.value, pixels, pixels);
                slot.symbol->setImage(image ? image->withRenderingMode(ImageRenderingMode::AlwaysTemplate) : nullptr);
                slot.symbol->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
            }
            slot.symbol->setTintColor(pluginColor(seg.valueColor));
            break;
        }
        case SegmentKind::Meter:
            slot.progress = std::clamp(seg.progress, 0.0, 1.0);
            slot.fill->setBackgroundColor(pluginColor(seg.valueColor));
            break;
    }
}

double PluginView::widthOf(const Slot &slot) const {
    constexpr lightmorph::Size unbounded{200, viewHeight};
    switch (slot.kind) {
        case SegmentKind::Stacked:
        case SegmentKind::Pair: {
            const double w1 = std::ceil(slot.first->sizeThatFits(unbounded).width);
            const double w2 = std::ceil(slot.second->sizeThatFits(unbounded).width);
            return std::max({slot.minWidth, w1, w2});
        }
        case SegmentKind::Text:
            return std::max(slot.minWidth, std::ceil(slot.first->sizeThatFits(unbounded).width));
        case SegmentKind::Symbol:
            return std::max(slot.minWidth, std::ceil(slot.symbol->sizeThatFits(unbounded).width));
        case SegmentKind::Image:
            return std::max(slot.minWidth, slot.symbolSize);
        case SegmentKind::Meter:
            return slot.minWidth > 0 ? slot.minWidth : defaultMeterWidth;
    }
    return 0;
}

lightmorph::Size PluginView::sizeThatFits(lightmorph::Size) const {
    if (slots_.empty()) {
        return {0, viewHeight};
    }
    double total = 0;
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (i > 0) {
            total += segmentGap;
        }
        total += widthOf(slots_[i]);
    }
    return {total, viewHeight};
}

void PluginView::layoutSubviews() {
    View::layoutSubviews();
    double x = 0;
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (i > 0) {
            x += segmentGap;
        }
        const Slot &slot = slots_[i];
        const double width = widthOf(slot);
        switch (slot.kind) {
            case SegmentKind::Stacked: {
                slot.container->setFrame({x, 0, width, viewHeight});
                const double h1 = std::ceil(slot.first->sizeThatFits({width, viewHeight}).height);
                const double h2 = std::ceil(slot.second->sizeThatFits({width, viewHeight}).height);
                slot.first->setFrame({0, 0, width, h1});
                slot.second->setFrame({0, std::max(6.5, viewHeight - h2), width, h2});
                break;
            }
            case SegmentKind::Pair: {
                slot.container->setFrame({x, 0, width, viewHeight});
                const double h1 = std::ceil(slot.first->sizeThatFits({width, viewHeight}).height);
                const double h2 = std::ceil(slot.second->sizeThatFits({width, viewHeight}).height);
                slot.first->setFrame({0, 0, width, h1});
                slot.second->setFrame({0, std::max(9.0, viewHeight - h2), width, h2});
                break;
            }
            case SegmentKind::Text: {
                slot.container->setFrame({x, 0, width, viewHeight});
                const double h = std::ceil(slot.first->sizeThatFits({width, viewHeight}).height);
                slot.first->setFrame({0, (viewHeight - h) / 2, width, h});
                break;
            }
            case SegmentKind::Symbol: {
                slot.container->setFrame({x, 0, width, viewHeight});
                const auto fitting = slot.symbol->sizeThatFits({width, viewHeight});
                slot.symbol->setFrame(
                    {(width - fitting.width) / 2, (viewHeight - fitting.height) / 2, fitting.width, fitting.height}
                );
                break;
            }
            case SegmentKind::Image:
                slot.container->setFrame({x, 0, width, viewHeight});
                slot.symbol->setFrame(
                    {(width - slot.symbolSize) / 2, (viewHeight - slot.symbolSize) / 2, slot.symbolSize, slot.symbolSize}
                );
                break;
            case SegmentKind::Meter: {
                slot.container->setFrame({x, (viewHeight - meterHeight) / 2, width, meterHeight});
                slot.fill->setFrame({0, 0, width * slot.progress, meterHeight});
                break;
            }
        }
        x += width;
    }
}

} // namespace dewmorph
