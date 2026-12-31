//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityPanel.h"
#include "Appearance/Accent.h"
#include "Language/Language.h"
#include "Morphglass/Charts/Chart.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double margin = 22;
constexpr double topHeight = 30;
constexpr double factsHeight = 34;
constexpr double gap = 14;
constexpr size_t mostFacts = 6;
constexpr size_t mostParts = 3;

// Of the second chart, which goes when there is no room for both.
constexpr double partsWidth = 210;
constexpr double leastWidth = 540;
constexpr double mostRing = 104;
constexpr double legendHeight = 19;
constexpr double dotSide = 8;

constexpr double leastHeight = 210;
constexpr double mostHeight = 330;
constexpr double heightShare = 0.44;

constexpr int secondsEach = 2;

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, const Color &color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    return label;
}

// The accent for what there is most reason to look at, and gray for what is left.
Color partColor(size_t part, size_t count) {
    return part == 0           ? accentColor()
           : part + 1 == count ? Color::tertiarySystemFill()
                               : accentColor().withAlphaComponent(0.4);
}

Color lineColor(size_t line) {
    return line ? Color::secondaryLabel() : accentColor();
}

std::shared_ptr<Chart> makeChart() {
    auto chart = Chart::create();
    chart->setXAxis(std::vector<AxisMarks>{});
    chart->setYAxis(std::vector<AxisMarks>{});
    chart->setLegend({.isHidden = true});
    return chart;
}

AxisMarks axisOf(std::vector<Plottable> values, std::vector<std::string> texts) {
    return {
        .values = AxisMarkValues::exactly(std::move(values)),
        .content = [texts = std::move(texts)](const AxisValue &value) {
            return AxisMark{
                .gridLine = AxisGridLine{.color = Color::separator().withAlphaComponent(0.35)},
                .label = AxisValueLabel{
                    .text = texts[std::min(value.index, texts.size() - 1)],
                    .font = Font::systemFont(10),
                    .color = Color::tertiaryLabel()
                }
            };
        }
    };
}

} // namespace

std::shared_ptr<ActivityPanel> ActivityPanel::create() {
    std::shared_ptr<ActivityPanel> panel(new ActivityPanel);
    panel->value_ = makeLabel(20, FontWeight::Semibold, Color::label());
    panel->about_ = makeLabel(12, FontWeight::Regular, Color::secondaryLabel());
    panel->chart_ = makeChart();
    constexpr int last = static_cast<int>(length) - 1;
    panel->chart_->setXScale({.domain = {0, last}});
    AxisMarks times = axisOf({0, last / 2, last}, {"2 min", "1 min", tr("Now")});
    times.preset = AxisMarkPreset::Aligned;
    panel->chart_->setXAxis(std::vector{std::move(times)});
    panel->chart_->setXSelectionHandler([self = panel.get()](const Plottable &time) {
        const double *number = time.number();
        self->point(
            number ? std::optional(static_cast<size_t>(std::max(0L, std::lround(*number)))) : std::nullopt
        );
    });
    panel->partsTitle_ = makeLabel(12, FontWeight::Regular, Color::secondaryLabel());
    panel->parts_ = makeChart();
    panel->parts_->setUserInteractionEnabled(false);
    panel->whole_ = makeLabel(14, FontWeight::Semibold, Color::label());
    panel->whole_->setTextAlignment(TextAlignment::Center);
    for (const auto &view : std::initializer_list<std::shared_ptr<View>>{
             panel->chart_, panel->parts_, panel->value_, panel->about_, panel->partsTitle_, panel->whole_
         }) {
        panel->addSubview(view);
    }
    const auto addFact = [&](std::vector<Fact> &facts, bool isPart) {
        Fact fact{
            makeLabel(11, FontWeight::Regular, Color::secondaryLabel()),
            makeLabel(isPart ? 11 : 12, FontWeight::Medium, Color::label())
        };
        if (isPart) {
            fact.value->setTextAlignment(TextAlignment::Right);
            fact.dot = std::make_shared<View>();
            fact.dot->layer()->setCornerRadius(dotSide / 2);
            panel->addSubview(fact.dot);
        }
        panel->addSubview(fact.title);
        panel->addSubview(fact.value);
        facts.push_back(std::move(fact));
    };
    for (size_t index = 0; index < mostFacts; ++index) {
        addFact(panel->facts_, false);
    }
    for (size_t index = 0; index < mostParts; ++index) {
        addFact(panel->legend_, true);
    }
    return panel;
}

double ActivityPanel::heightWithin(double height) {
    return std::round(std::clamp(height * heightShare, leastHeight, mostHeight));
}

const std::string &ActivityPanel::value() const {
    return value_->text();
}

void ActivityPanel::show(const char *title, ResourceUse use, Levels levels, bool isOfBytes) {
    const bool isOther = name_ != title;
    name_ = title;
    use_ = std::move(use);
    levels_ = std::move(levels);
    isOfBytes_ = isOfBytes;
    if (isOther) {
        pointed_.reset();
    }
    for (size_t index = 0; index < facts_.size(); ++index) {
        const bool isThere = index < use_.facts.size();
        facts_[index].title->setText(isThere ? use_.facts[index].title : "");
        facts_[index].value->setText(isThere ? use_.facts[index].value : "");
        // With two lines, each is told by the color of its number.
        facts_[index].title->setTextColor(
            index == 0 && use_.levels.size() > 1 ? accentColor() : Color::secondaryLabel()
        );
    }
    showLevels();
    showParts(isOther);
    setNeedsLayout();
}

void ActivityPanel::point(std::optional<size_t> time) {
    if (time != pointed_) {
        pointed_ = time;
        showLevels();
        setNeedsLayout();
    }
}

void ActivityPanel::showLevels() {
    const size_t first = length - levels_.size();
    const auto textOf = [this](double level) {
        return isOfBytes_ ? sizeText(level) + "/s" : percentText(level);
    };
    const bool isPointed = pointed_ && *pointed_ >= first && *pointed_ < length;
    if (isPointed) {
        const auto &then = levels_[*pointed_ - first];
        double sum = 0;
        std::string about;
        for (size_t line = 0; line < then.size(); ++line) {
            sum += then[line];
            // The facts begin with one for each line.
            about += then.size() > 1 ? use_.facts[line].title + " " + textOf(then[line]) + ", " : "";
        }
        const size_t ago = (length - 1 - *pointed_) * secondsEach;
        value_->setText(textOf(sum));
        about_->setText(about + (ago ? std::to_string(ago) + tr(" s ago") : "now"));
    } else {
        value_->setText(use_.value);
        about_->setText(use_.about);
    }
    double most = 0;
    std::vector<ChartMark> marks;
    const auto add = [&](ChartMarkKind kind, size_t line, size_t index) -> ChartMark & {
        ChartMark mark{.kind = kind};
        mark.x = {.label = tr("Time"), .value = first + index};
        mark.y = {.label = name_, .value = levels_[index][line]};
        mark.series = {.label = tr("Line"), .value = std::to_string(line)};
        mark.stacking = MarkStackingMethod::Unstacked;
        mark.interpolation = InterpolationMethod::monotone();
        mark.foregroundStyle = lineColor(line);
        return marks.emplace_back(std::move(mark));
    };
    for (size_t line = use_.levels.size(); line-- > 0;) {
        for (size_t index = 0; index < levels_.size() && !line; ++index) {
            ChartMark &mark = add(ChartMarkKind::Area, line, index);
            mark.foregroundStyle = Gradient::linear(
                {{accentColor().withAlphaComponent(0.3), 0}, {accentColor().withAlphaComponent(0.02), 1}}
            );
            mark.alignsStyleWithPlot = true;
            mark.isAccessibilityHidden = true;
        }
        for (size_t index = 0; index < levels_.size(); ++index) {
            most = std::max(most, levels_[index][line]);
            add(ChartMarkKind::Line, line, index).lineStyle =
                StrokeStyle{.lineWidth = 1.5, .lineJoin = lightmorph::path::LineJoin::Round};
        }
    }
    if (isPointed) {
        ChartMark rule{.kind = ChartMarkKind::Rule};
        rule.x = {.label = tr("Time"), .value = *pointed_};
        rule.foregroundStyle = Color::tertiaryLabel();
        rule.lineStyle = StrokeStyle{.lineWidth = 1};
        marks.push_back(std::move(rule));
        for (size_t line = 0; line < use_.levels.size(); ++line) {
            add(ChartMarkKind::Point, line, *pointed_ - first).symbolSize = 36;
        }
    }
    const double end = isOfBytes_ ? chartEnd(most) : 1;
    chart_->setYScale({.domain = {0, end}});
    AxisMarks levels = axisOf(
        {0, end / 2, end},
        isOfBytes_ ? std::vector{std::string("0"), textOf(end / 2), textOf(end)}
                   : std::vector<std::string>{"0%", "50%", "100%"}
    );
    levels.position = AxisMarkPosition::Trailing;
    chart_->setYAxis(std::vector{std::move(levels)});
    chart_->setMarks(std::move(marks));
}

void ActivityPanel::showParts(bool isOther) {
    std::vector<ChartMark> marks;
    for (size_t core = 0; core < use_.cores.size(); ++core) {
        const auto add = [&](const char *kind, double level, const Color &color) {
            ChartMark mark{.kind = ChartMarkKind::Bar};
            mark.x = {.label = tr("Core"), .value = std::to_string(core + 1)};
            mark.y = {.label = tr("Use"), .value = level};
            mark.stacking = MarkStackingMethod::Unstacked;
            mark.width = MarkDimension::ratio(0.62);
            mark.cornerRadius = 3;
            mark.foregroundStyle = color;
            mark.identifier = kind + std::to_string(core);
            return mark;
        };
        // All that it could do is behind.
        marks.push_back(add("whole", 1, Color::quaternarySystemFill()));
        marks.back().isAccessibilityHidden = true;
        marks.push_back(add("use", std::clamp(use_.cores[core], 0.02, 1.0), accentColor()));
    }
    const bool isRing = !use_.parts.empty();
    for (size_t part = 0; part < use_.parts.size(); ++part) {
        ChartMark mark{.kind = ChartMarkKind::Sector};
        mark.angle = {.label = use_.parts[part].title, .value = std::max(0.0, use_.parts[part].share)};
        mark.innerRadius = MarkDimension::ratio(0.72);
        mark.angularInset = 1;
        mark.cornerRadius = 3;
        mark.foregroundStyle = partColor(part, use_.parts.size());
        mark.identifier = "part" + std::to_string(part);
        marks.push_back(std::move(mark));
    }
    partsTitle_->setText(use_.partsTitle);
    whole_->setText(use_.whole);
    for (size_t index = 0; index < legend_.size(); ++index) {
        const bool isThere = index < use_.parts.size();
        legend_[index].title->setText(isThere ? use_.parts[index].title : "");
        legend_[index].value->setText(isThere ? use_.parts[index].value : "");
        legend_[index].dot->setHidden(!isThere);
        legend_[index].dot->setBackgroundColor(partColor(index, use_.parts.size()));
    }
    const auto change = [&] {
        parts_->setYScale(isRing ? ChartScale{} : ChartScale{.domain = {0, 1}});
        parts_->setMarks(std::move(marks));
    };
    if (isOther) {
        View::performWithoutAnimation(change);
    } else {
        View::animate(0.4, change);
    }
}

void ActivityPanel::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const bool isRing = !use_.parts.empty();
    const bool hasParts = size.width >= leastWidth && (isRing || !use_.cores.empty());
    const double inner = std::max(0.0, size.width - 2 * margin);
    const double width = std::max(0.0, inner - (hasParts ? partsWidth + 2 * gap : 0));
    const double bottom = size.height - factsHeight - gap;

    const double value = std::ceil(value_->sizeThatFits({}).width);
    value_->setFrame({margin, 0, value, topHeight});
    about_->setFrame({margin + value + 10, 3, std::max(0.0, width - value - 10), topHeight - 3});
    chart_->setFrame({margin, topHeight + 6, width, std::max(0.0, bottom - topHeight - 6)});

    const double side = size.width - margin - partsWidth;
    partsTitle_->setHidden(!hasParts);
    parts_->setHidden(!hasParts);
    whole_->setHidden(!hasParts || !isRing);
    partsTitle_->setFrame({side, 3, partsWidth, topHeight - 3});
    const auto parts = static_cast<double>(use_.parts.size());
    const double room = std::max(0.0, bottom - topHeight - 6);
    const double ring = std::max(0.0, std::min(mostRing, room - parts * legendHeight - 8));
    parts_->setFrame(
        isRing ? lightmorph::Rect{side + (partsWidth - ring) / 2, topHeight + 6, ring, ring}
               : lightmorph::Rect{side, topHeight + 6, partsWidth, room}
    );
    whole_->setFrame(parts_->frame());
    double top = topHeight + 6 + ring + 8;
    for (const Fact &part : legend_) {
        part.dot->setFrame({side, top + (legendHeight - dotSide) / 2, dotSide, dotSide});
        part.title->setFrame({side + dotSide + 7, top, partsWidth / 2, legendHeight});
        part.value->setFrame({side + partsWidth / 2, top, partsWidth / 2, legendHeight});
        for (const std::shared_ptr<View> &view :
             {std::shared_ptr<View>(part.title), std::shared_ptr<View>(part.value)}) {
            view->setHidden(!hasParts || !isRing);
        }
        part.dot->setAlpha(hasParts ? 1 : 0);
        top += legendHeight;
    }

    const double each = inner / static_cast<double>(mostFacts);
    for (size_t index = 0; index < facts_.size(); ++index) {
        const double x = margin + each * static_cast<double>(index);
        facts_[index].title->setFrame({x, size.height - factsHeight, each - 8, 15});
        facts_[index].value->setFrame({x, size.height - factsHeight + 16, each - 8, 17});
    }
}

} // namespace dewmorph
