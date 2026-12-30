//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityPanel.h"
#include "Menus/MenuController.h"
#include "Morphglass/Charts/Chart.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Rect;

constexpr double inset = 16;
constexpr double titleHeight = 20;
constexpr double contentTop = 44;
constexpr double columnGap = 26;
// Of the chart, with its labels. The numbers have the rest.
constexpr double chartShare = 0.56;
constexpr size_t factColumns = 3;
constexpr double factHeight = 44;
constexpr double extraHeight = 48;
constexpr double barHeight = 10;
constexpr double coreGap = 4;
constexpr double widestCore = 28;
constexpr double dotSide = 7;
constexpr double barTime = 0.4;

// The parts of a whole, from the one that matters most to what is free.
float strengthOf(size_t part, size_t count) {
    constexpr std::array strengths{1.0F, 0.6F, 0.32F};
    return part + 1 == count && count > 1 ? 0.12F : strengths[std::min(part, strengths.size() - 1)];
}

} // namespace

std::shared_ptr<ActivityPanel> ActivityPanel::create() {
    std::shared_ptr<ActivityPanel> panel(new ActivityPanel);
    panel->setBackgroundColor(MenuController::formCardColor(false));
    panel->layer()->setCornerRadius(20);
    panel->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    panel->setClipsToBounds(true);
    panel->symbol_ = std::make_shared<ImageView>();
    panel->symbol_->setContentGravity(lightmorph::ContentGravity::Center);
    panel->title_ = makeLabel(15, FontWeight::Semibold, Color::label());
    panel->about_ = makeLabel(12, FontWeight::Regular, Color::secondaryLabel());
    panel->about_->setTextAlignment(TextAlignment::Right);
    panel->note_ = makeLabel(11, FontWeight::Regular, Color::secondaryLabel());
    panel->note_->setNumberOfLines(3);
    panel->chart_ = makeChart();
    panel->track_ = std::make_shared<View>();
    panel->track_->setClipsToBounds(true);
    for (const std::shared_ptr<View> &view : std::initializer_list<std::shared_ptr<View>>{
             panel->symbol_, panel->title_, panel->about_, panel->note_, panel->chart_, panel->track_
         }) {
        panel->addSubview(view);
    }
    for (size_t index = 0; index < 2 * factColumns; ++index) {
        Fact fact{
            makeLabel(11, FontWeight::Regular, Color::secondaryLabel()),
            makeLabel(15, FontWeight::Semibold, Color::label())
        };
        panel->addSubview(fact.title);
        panel->addSubview(fact.value);
        panel->facts_.push_back(std::move(fact));
    }
    return panel;
}

const std::string &ActivityPanel::title() const {
    return title_->text();
}

std::vector<std::string> ActivityPanel::facts() const {
    std::vector<std::string> all;
    for (const auto &fact : use_.facts) {
        all.push_back(fact.title + " " + fact.value);
    }
    return all;
}

void ActivityPanel::makeParts(size_t count) {
    while (parts_.size() > count) {
        for (const std::shared_ptr<View> &view : std::initializer_list<std::shared_ptr<View>>{
                 parts_.back().bar, parts_.back().dot, parts_.back().text
             }) {
            view->removeFromSuperview();
        }
        parts_.pop_back();
    }
    while (parts_.size() < count) {
        Part part{
            std::make_shared<View>(),
            std::make_shared<View>(),
            makeLabel(11, FontWeight::Regular, Color::secondaryLabel())
        };
        part.dot->layer()->setCornerRadius(dotSide / 2);
        track_->addSubview(part.bar);
        addSubview(part.dot);
        addSubview(part.text);
        parts_.push_back(std::move(part));
    }
}

void ActivityPanel::makeCores(size_t count) {
    while (cores_.size() > count) {
        cores_.back()->superview()->removeFromSuperview();
        cores_.pop_back();
    }
    while (cores_.size() < count) {
        const auto track = std::make_shared<View>();
        track->setClipsToBounds(true);
        const auto bar = std::make_shared<View>();
        track->addSubview(bar);
        addSubview(track);
        cores_.push_back(bar);
    }
}

void ActivityPanel::show(const CardLook &look, const ResourceUse &use, const ActivityCard::Levels &levels) {
    const bool isOther = resource_ != look.resource;
    resource_ = look.resource;
    use_ = use;
    symbol_->setImage(
        Image::systemNamed(
            look.symbol, ImageSymbolConfiguration::withPointSize(15, ImageSymbolWeight::Semibold)
        )
    );
    symbol_->setTintColor(look.color);
    title_->setText(look.title);
    about_->setText(use.about);
    note_->setText(use.note);
    for (size_t index = 0; index < facts_.size(); ++index) {
        const bool isThere = index < use.facts.size();
        facts_[index].title->setText(isThere ? use.facts[index].title : "");
        facts_[index].value->setText(isThere ? use.facts[index].value : "");
        // What each line of the chart is of.
        facts_[index].title->setTextColor(
            use.levels.size() > 1 && index < 2 ? (index ? look.secondColor : look.color)
                                               : Color::secondaryLabel()
        );
    }
    makeParts(use.parts.size());
    for (size_t index = 0; index < parts_.size(); ++index) {
        const auto color = look.color.withAlphaComponent(strengthOf(index, parts_.size()));
        parts_[index].bar->setBackgroundColor(color);
        parts_[index].dot->setBackgroundColor(color);
        parts_[index].text->setText(std::string(use.parts[index].title) + "  " + use.parts[index].value);
    }
    makeCores(use.cores.size());
    for (const auto &core : cores_) {
        core->setBackgroundColor(look.color);
        core->superview()->setBackgroundColor(look.color.withAlphaComponent(0.14));
    }
    track_->setBackgroundColor(look.color.withAlphaComponent(0.1));
    const bool isOfBytes = look.resource == Resource::Disk || look.resource == Resource::Network;
    const double end = isOfBytes ? chartEnd(mostOf(levels)) : 1;
    chart_->setYScale({.domain = {0, end}});
    chart_->setYAxis(
        std::vector{AxisMarks{
            .values = AxisMarkValues::exactly({0, end / 2, end}),
            .position = AxisMarkPosition::Trailing,
            .content = [isOfBytes](const AxisValue &value) {
                const double number = *value.value.number();
                return AxisMark{
                    .gridLine = AxisGridLine{.color = Color::separator()},
                    .label = AxisValueLabel{
                        .text = isOfBytes       ? sizeText(number)
                                : number == 0.5 ? "50%"
                                                : percentText(number),
                        .font = Font::systemFont(10),
                        .color = Color::secondaryLabel()
                    }
                };
            }
        }}
    );
    chart_->setMarks(chartMarks(look, levels, 2));
    setNeedsLayout();
    if (isOther || !window()) {
        placeBars();
    } else {
        View::animate(barTime, [this] { placeBars(); });
    }
}

void ActivityPanel::placeBars() {
    const double width = track_->bounds().size.width;
    double x = 0;
    for (size_t index = 0; index < parts_.size(); ++index) {
        const double part = width * std::clamp(use_.parts[index].share, 0.0, 1.0);
        parts_[index].bar->setFrame({x, 0, part, barHeight});
        x += part;
    }
    for (size_t index = 0; index < cores_.size(); ++index) {
        const auto size = cores_[index]->superview()->bounds().size;
        const double level = size.height * std::clamp(use_.cores[index], 0.0, 1.0);
        cores_[index]->setFrame({0, size.height - level, size.width, level});
    }
}

void ActivityPanel::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double inner = std::max(0.0, size.width - 2 * inset);
    symbol_->setFrame({inset, 13, titleHeight, titleHeight});
    title_->setFrame({inset + titleHeight + 6, 13, inner / 3, titleHeight});
    about_->setFrame({inset + inner / 2, 13, inner / 2, titleHeight});
    const double chart = std::floor((inner - columnGap) * chartShare);
    chart_->setFrame({inset, contentTop, chart, std::max(0.0, size.height - contentTop - 12)});
    const double start = inset + chart + columnGap;
    const double room = std::max(0.0, inner - chart - columnGap);
    const double column = room / factColumns;
    for (size_t index = 0; index < facts_.size(); ++index) {
        const double x = start + static_cast<double>(index % factColumns) * column;
        const double y = contentTop + static_cast<double>(index / factColumns) * factHeight;
        facts_[index].title->setFrame({x, y, column - 6, 14});
        facts_[index].value->setFrame({x, y + 15, column - 6, 20});
    }
    const double extra = size.height - inset - extraHeight;
    note_->setHidden(use_.note.empty());
    note_->setFrame({start, extra, room, extraHeight});
    track_->setHidden(parts_.empty());
    track_->setFrame({start, extra + 6, room, barHeight});
    track_->layer()->setCornerRadius(barHeight / 2);
    const double part = parts_.empty() ? 0 : room / static_cast<double>(std::min<size_t>(2, parts_.size()));
    for (size_t index = 0; index < parts_.size(); ++index) {
        const double x = start + static_cast<double>(index % 2) * part;
        const double y = extra + 20 + static_cast<double>(index / 2) * 15;
        parts_[index].dot->setFrame({x, y + (14 - dotSide) / 2, dotSide, dotSide});
        parts_[index].text->setFrame({x + dotSide + 5, y, std::max(0.0, part - dotSide - 8), 14});
    }
    const auto count = static_cast<double>(cores_.size());
    const double width = cores_.empty() ? 0 : std::clamp((room + coreGap) / count - coreGap, 1.0, widestCore);
    for (size_t index = 0; index < cores_.size(); ++index) {
        const auto track = cores_[index]->superview();
        track->setFrame({start + static_cast<double>(index) * (width + coreGap), extra, width, extraHeight});
        track->layer()->setCornerRadius(std::min(width / 2, 5.0));
    }
    View::performWithoutAnimation([this] { placeBars(); });
}

} // namespace dewmorph
