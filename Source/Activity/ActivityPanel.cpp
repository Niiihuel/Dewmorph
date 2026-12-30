//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityPanel.h"
#include "Appearance/Accent.h"
#include "Menus/MenuController.h"
#include "Morphglass/Charts/Chart.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double radius = 18;
constexpr double inset = 16;
constexpr double gap = 28;
constexpr size_t rows = 3;
constexpr double rowHeight = 26;
constexpr double titleHeight = 18;
constexpr double chartTop = 38;
// Of the numbers at each side.
constexpr double widestSide = 190;
constexpr double sideShare = 0.27;

std::shared_ptr<Label> makeLabel(FontWeight weight, const Color &color, TextAlignment alignment) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(12, weight));
    label->setTextColor(color);
    label->setTextAlignment(alignment);
    return label;
}

} // namespace

std::shared_ptr<ActivityPanel> ActivityPanel::create() {
    std::shared_ptr<ActivityPanel> panel(new ActivityPanel);
    panel->setBackgroundColor(MenuController::formCardColor(false));
    panel->layer()->setCornerRadius(radius);
    panel->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    panel->title_ = makeLabel(FontWeight::Regular, Color::secondaryLabel(), TextAlignment::Left);
    panel->value_ = makeLabel(FontWeight::Semibold, Color::label(), TextAlignment::Left);
    panel->about_ = makeLabel(FontWeight::Regular, Color::tertiaryLabel(), TextAlignment::Right);
    panel->chart_ = Chart::create();
    panel->chart_->setXAxis(std::vector<AxisMarks>{});
    panel->chart_->setYAxis(std::vector<AxisMarks>{});
    panel->chart_->setLegend({.isHidden = true});
    panel->chart_->setXScale({.domain = {0, static_cast<int>(length) - 1}});
    panel->chart_->setUserInteractionEnabled(false);
    panel->chart_->setAccessibilityElementsHidden(true);
    panel->addSubview(panel->chart_);
    for (const auto &label : {panel->title_, panel->value_, panel->about_}) {
        panel->addSubview(label);
    }
    for (size_t index = 0; index < 2 * rows; ++index) {
        Fact fact{
            makeLabel(FontWeight::Regular, Color::secondaryLabel(), TextAlignment::Left),
            makeLabel(FontWeight::Medium, Color::label(), TextAlignment::Right)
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

void ActivityPanel::show(const char *title, const ResourceUse &use, const Levels &levels, bool isOfBytes) {
    title_->setText(title);
    value_->setText(use.value);
    about_->setText(use.about);
    for (size_t index = 0; index < facts_.size(); ++index) {
        const bool isThere = index < use.facts.size();
        facts_[index].title->setText(isThere ? use.facts[index].title : "");
        facts_[index].value->setText(isThere ? use.facts[index].value : "");
        // With two lines, each is told by the color of its number.
        facts_[index].title->setTextColor(
            index == 0 && use.levels.size() > 1 ? accentColor() : Color::secondaryLabel()
        );
    }
    double most = 0;
    std::vector<ChartMark> marks;
    const size_t first = length - levels.size();
    for (size_t line = use.levels.size(); line-- > 0;) {
        const Color color = line ? Color::secondaryLabel() : accentColor();
        for (const auto kind : {ChartMarkKind::Area, ChartMarkKind::Line}) {
            if (line && kind == ChartMarkKind::Area) {
                continue;
            }
            for (size_t index = 0; index < levels.size(); ++index) {
                most = std::max(most, levels[index][line]);
                ChartMark mark{.kind = kind};
                mark.x = {.label = "Time", .value = first + index};
                mark.y = {.label = title, .value = levels[index][line]};
                mark.series = {.label = "Line", .value = std::to_string(line)};
                mark.stacking = MarkStackingMethod::Unstacked;
                mark.interpolation = InterpolationMethod::monotone();
                if (kind == ChartMarkKind::Area) {
                    mark.foregroundStyle = Gradient::linear(
                        {{color.withAlphaComponent(0.28), 0}, {color.withAlphaComponent(0.02), 1}}
                    );
                    mark.alignsStyleWithPlot = true;
                } else {
                    mark.foregroundStyle = color;
                    mark.lineStyle =
                        StrokeStyle{.lineWidth = 1.5, .lineJoin = lightmorph::path::LineJoin::Round};
                }
                marks.push_back(std::move(mark));
            }
        }
    }
    chart_->setYScale({.domain = {0, isOfBytes ? chartEnd(most) : 1}});
    chart_->setMarks(std::move(marks));
    setNeedsLayout();
}

void ActivityPanel::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double inner = std::max(0.0, size.width - 2 * inset);
    const double side = std::min(widestSide, inner * sideShare);
    const double top = (size.height - static_cast<double>(rows) * rowHeight) / 2;
    for (size_t index = 0; index < facts_.size(); ++index) {
        const double x = index < rows ? inset : size.width - inset - side;
        const lightmorph::Rect frame{x, top + static_cast<double>(index % rows) * rowHeight, side, rowHeight};
        facts_[index].title->setFrame(frame);
        facts_[index].value->setFrame(frame);
    }
    const double start = inset + side + gap;
    const double middle = std::max(0.0, size.width - 2 * start);
    const double title = std::ceil(title_->sizeThatFits({}).width);
    const double value = std::ceil(value_->sizeThatFits({}).width);
    title_->setFrame({start, inset - 2, title, titleHeight});
    value_->setFrame({start + title + 6, inset - 2, value, titleHeight});
    const double left = title + value + 18;
    about_->setFrame({start + left, inset - 2, std::max(0.0, middle - left), titleHeight});
    chart_->setFrame({start, chartTop, middle, std::max(0.0, size.height - chartTop - inset + 2)});
}

} // namespace dewmorph
