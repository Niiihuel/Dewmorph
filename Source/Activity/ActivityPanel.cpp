//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityPanel.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Path;
using lightmorph::Rect;

// Those of the Activity Monitor of a Mac.
constexpr double boxTop = 13;
constexpr double boxWidth = 579;
constexpr double boxHeight = 89.5;
constexpr double boxRadius = 4;
constexpr double sideMargin = 10;
constexpr double firstLine = 15;
constexpr double lineStep = 20;
constexpr double lineInset = 9;
constexpr double apartFirst = 27;
constexpr double apartStep = 18;
constexpr double textInset = 3;
constexpr double textHeight = 16;
constexpr double titleHeight = 23;
constexpr double titleInset = 12;
constexpr double chartEdge = 2;
// What does nearly nothing is not seen as much.
constexpr double leastScale = 0.1;

// The parts of the box: with the chart in the middle, and with it at the start.
constexpr std::array inMiddle{197.0, 184.0, 198.0};
constexpr std::array atStart{193.5, 192.0, 193.5};

Color edgeColor() {
    return Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? Color(0.65F, 0.65F, 0.65F)
                                                                     : Color(0.776F, 0.776F, 0.776F);
    });
}

Color boxColor() {
    return Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? tintedGray(35) : Color::white();
    });
}

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, TextAlignment alignment) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(Color::label());
    label->setTextAlignment(alignment);
    return label;
}

std::shared_ptr<View> makeLine() {
    const auto line = std::make_shared<View>();
    line->setBackgroundColor(edgeColor());
    return line;
}

// From the foot of the chart, or from its middle: up with the first one, and down with the other.
Shape areaOf(const Levels &levels, size_t which, bool isOfBoth, bool isOfAny) {
    std::vector<double> shares;
    double most = isOfBoth ? 1 : 0;
    for (const auto &level : levels) {
        most = isOfBoth ? std::max({most, level[0], level[1]}) : isOfAny ? std::max(most, level[0]) : 1;
    }
    for (const auto &level : levels) {
        shares.push_back(std::clamp(level[which] / std::max(most, leastScale), 0.0, 1.0));
    }
    return Shape::custom(
        "levels",
        [which, isOfBoth](Rect rect, const std::vector<double> &shares) {
            Path path;
            if (shares.size() < 2) {
                return path;
            }
            const double base = isOfBoth ? rect.size.height / 2 : rect.size.height;
            const double way = (which && isOfBoth ? 1 : -1) * base;
            const double step = rect.size.width / static_cast<double>(ActivityPanel::length - 1);
            const double start = rect.size.width - step * static_cast<double>(shares.size() - 1);
            path.moveToPoint({start, base});
            for (size_t index = 0; index < shares.size(); ++index) {
                path.addLineToPoint({start + step * static_cast<double>(index), base + way * shares[index]});
            }
            path.addLineToPoint({rect.size.width, base});
            path.closeSubpath();
            return path;
        },
        std::move(shares)
    );
}

Shape pastOf(const std::vector<std::pair<double, double>> &points) {
    std::vector<double> places;
    for (const auto &[x, y] : points) {
        places.insert(places.end(), {x, y});
    }
    return Shape::custom(
        "past",
        [](Rect rect, const std::vector<double> &places) {
            Path path;
            if (places.size() < 4) {
                return path;
            }
            const auto [width, height] = rect.size;
            path.moveToPoint({width * places.front(), height});
            for (size_t index = 0; index + 1 < places.size(); index += 2) {
                path.addLineToPoint({width * places[index], height * (1 - places[index + 1])});
            }
            path.addLineToPoint({width * places[places.size() - 2], height});
            path.closeSubpath();
            return path;
        },
        std::move(places)
    );
}

} // namespace

std::shared_ptr<ActivityPanel> ActivityPanel::create() {
    std::shared_ptr<ActivityPanel> panel(new ActivityPanel);
    panel->edge_ = makeLine();
    panel->addSubview(panel->edge_);
    panel->box_ = ShapeView::create(Shape::roundedRectangle(boxRadius), boxColor());
    panel->box_->setStroke(edgeColor());
    panel->box_->setStrokeStyle({.lineWidth = 1, .isInside = true});
    panel->addSubview(panel->box_);
    for (auto &wall : panel->walls_) {
        wall = makeLine();
        panel->addSubview(wall);
    }
    for (auto *lines : {&panel->facts_, &panel->others_}) {
        for (Line &line : *lines) {
            line = {
                makeLabel(11, FontWeight::Regular, TextAlignment::Left),
                makeLabel(11, FontWeight::Regular, TextAlignment::Right),
                makeLine()
            };
            panel->addSubview(line.title);
            panel->addSubview(line.value);
            panel->addSubview(line.line);
        }
    }
    for (const auto &[title, line] :
         {std::pair(&panel->title_, &panel->titleLine_), std::pair(&panel->pastTitle_, &panel->pastLine_)}) {
        *title = makeLabel(9, FontWeight::Bold, TextAlignment::Center);
        (*title)->setTextColor(Color::secondaryLabel());
        panel->addSubview(*title);
        *line = makeLine();
        panel->addSubview(*line);
    }
    panel->past_ = ShapeView::create(Shape::rectangle());
    panel->past_->setFill(Color::systemGreen().withAlphaComponent(0.3F));
    panel->past_->setStroke(Color::systemGreen());
    panel->addSubview(panel->past_);
    for (auto &area : panel->areas_) {
        area = ShapeView::create(Shape::rectangle());
        panel->addSubview(area);
    }
    return panel;
}

void ActivityPanel::show(ResourceUse use, Levels levels) {
    use_ = std::move(use);
    levels_ = std::move(levels);
    showLines(facts_, use_.facts);
    showLines(others_, use_.others);
    title_->setText(use_.title);
    pastTitle_->setText(use_.pastTitle);
    for (const std::shared_ptr<View> &view : std::initializer_list<std::shared_ptr<View>>{pastLine_, past_}) {
        view->setHidden(use_.past.empty());
    }
    past_->setShape(pastOf(use_.past));
    for (size_t index = 0; index < areas_.size(); ++index) {
        const bool isThere = index < use_.levels.size();
        areas_[index]->setHidden(!isThere);
        if (isThere) {
            const Color color = use_.startsWithChart && !use_.isOfAny ? Color::systemGreen()
                                : index                               ? Color::systemRed()
                                                                      : Color::systemCyan();
            areas_[index]->setFill(color.withAlphaComponent(0.3F));
            areas_[index]->setStroke(color);
            areas_[index]->setShape(areaOf(levels_, index, use_.isOfBoth, use_.isOfAny));
        }
    }
    setNeedsLayout();
}

void ActivityPanel::showLines(
    const std::array<Line, most> &lines, const std::vector<ResourceUse::Fact> &facts
) {
    for (size_t index = 0; index < lines.size(); ++index) {
        const Line &line = lines[index];
        const bool isThere = index < facts.size();
        line.title->setText(isThere ? facts[index].title + ":" : "");
        line.value->setText(isThere ? facts[index].value : "");
        const auto tint = isThere ? facts[index].tint : ResourceUse::Tint::None;
        line.value->setTextColor(
            tint == ResourceUse::Tint::First    ? Color::systemCyan()
            : tint == ResourceUse::Tint::Second ? Color::systemRed()
                                                : Color::label()
        );
        line.line->setHidden(!isThere || index + 1 == lines.size());
    }
}

void ActivityPanel::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    edge_->setFrame({0, 0, size.width, 1});
    const double width = std::min(boxWidth, size.width - 2 * sideMargin);
    const double left = std::round(size.width - width) / 2;
    box_->setFrame({left, boxTop, width, boxHeight});
    const bool isFirst = use_.startsWithChart;
    const auto &parts = isFirst ? atStart : inMiddle;
    std::array<Rect, 3> rooms;
    double x = left;
    for (size_t index = 0; index < rooms.size(); ++index) {
        const double own = parts[index] * width / boxWidth;
        rooms[index] = {x, boxTop, own, boxHeight};
        x += own;
        if (index < walls_.size()) {
            walls_[index]->setFrame({x, boxTop, 1, boxHeight});
        }
    }
    const auto place = [](const std::array<Line, most> &lines, Rect room, bool isApart) {
        // That of what the memory used is made of, beside a list that it comes from.
        const double step = isApart ? apartStep : lineStep;
        double middle = room.origin.y + (isApart ? apartFirst : firstLine);
        for (const Line &line : lines) {
            const double start = room.origin.x + lineInset;
            const double own = room.size.width - 2 * lineInset;
            const double value = std::ceil(line.value->sizeThatFits({}).width);
            const double top = middle - textHeight / 2;
            line.value->setFrame({start + own - 1 - value, top, value, textHeight});
            line.title->setFrame(
                {start + textInset, top, std::max(0.0, own - value - 2 * textInset), textHeight}
            );
            line.line->setFrame({start, middle + step / 2 - 0.5, own, isApart ? 0 : 1.0});
            middle += step;
        }
    };
    place(facts_, rooms[isFirst ? 1 : 0], false);
    place(others_, rooms[2], isFirst);
    const auto placeChart = [](const auto &title, const auto &line, const auto &area, Rect room) {
        const double x = room.origin.x;
        const double own = room.size.width;
        title->setFrame({x, boxTop + 3, own, textHeight});
        line->setFrame({x + titleInset, boxTop + titleHeight - 0.5, own - 2 * titleInset, 1});
        area->setFrame(
            {x + 1, boxTop + titleHeight + 6, own - 1 - chartEdge, boxHeight - chartEdge - titleHeight - 6}
        );
    };
    for (const auto &area : areas_) {
        placeChart(title_, titleLine_, area, rooms[isFirst ? 0 : 1]);
    }
    placeChart(pastTitle_, pastLine_, past_, rooms[2]);
}

} // namespace dewmorph
