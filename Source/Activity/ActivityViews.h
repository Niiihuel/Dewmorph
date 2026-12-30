//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityDetails.h"
#include "Morphglass/Charts/ChartMark.h"
#include "Morphglass/Colors/Color.h"
#include "Morphglass/Text/Font/Font.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Control/Control.h"
#include <deque>
#include <functional>

namespace morphglass {
class Chart;
class ImageView;
class Label;
class TableView;
} // namespace morphglass

namespace dewmorph {

struct CardLook {
    Resource resource;
    const char *symbol;
    const char *title;
    morphglass::Color color;
    // Of the second line of its chart.
    morphglass::Color secondColor{};
};

// How much of a resource is in use, and a chart of the last minutes. A press on it shows the rest of what is
// known of it, and sorts the table by it.
class ActivityCard final : public morphglass::Control {
    public:
    // Those of each time, as in `ResourceUse`.
    using Levels = std::deque<std::vector<double>>;

    static std::shared_ptr<ActivityCard> create(const CardLook &look);

    const CardLook &look() const {
        return look_;
    }

    void add(const ResourceUse &use);

    const std::string &value() const;

    const Levels &levels() const {
        return levels_;
    }

    protected:
    void layoutSubviews() override;

    void stateDidChange() override;

    morphglass::AccessibilityTraits accessibilityRole() const override;

    private:
    explicit ActivityCard(const CardLook &look) : look_(look) {}

    const CardLook look_;
    Levels levels_;
    std::shared_ptr<morphglass::ImageView> symbol_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> value_;
    std::shared_ptr<morphglass::Label> detail_;
    std::shared_ptr<morphglass::Chart> chart_;
};

std::shared_ptr<morphglass::Label>
makeLabel(double size, morphglass::FontWeight weight, const morphglass::Color &color);

// Of the last two minutes, without axes nor legend.
std::shared_ptr<morphglass::Chart> makeChart();

// A line for each of the levels, with its area.
std::vector<morphglass::ChartMark>
chartMarks(const CardLook &look, const ActivityCard::Levels &levels, double lineWidth);

double mostOf(const ActivityCard::Levels &levels);

// The applications and their programs, with a title to press over each column. The row that is selected is so
// wherever it goes, until it is gone.
class ActivityTable final : public morphglass::View {
    public:
    struct Handlers {
        std::function<void(Resource)> sort;
        std::function<void(const std::string &key)> expand;
        std::function<void()> select;
        // From the menu of a row, which is selected then.
        std::function<void(bool isForced)> quit;
        std::function<bool(const ActivityRow &)> canQuit;
        std::function<std::shared_ptr<const morphglass::Image>(const ActivityRow &)> icon;
    };

    static std::shared_ptr<ActivityTable> create(Handlers handlers);

    void setRows(std::vector<ActivityRow> rows, const ActivitySort &sort);

    const std::vector<ActivityRow> &rows() const {
        return rows_;
    }

    // Null when none is.
    const ActivityRow *selected() const;

    void select(const std::string &key);

    // By how much of each resource a value is of, its column has more or less of this color.
    void setColors(std::map<Resource, morphglass::Color> colors);

    const std::shared_ptr<morphglass::TableView> &list() const {
        return list_;
    }

    // Of a column.
    std::shared_ptr<morphglass::Control> title(Resource resource) const;

    protected:
    void layoutSubviews() override;

    private:
    class Content;
    class List;
    class Row;
    class Cell;

    struct Title {
        Resource resource;
        std::shared_ptr<morphglass::Control> control;
        std::shared_ptr<morphglass::Label> label;
        std::shared_ptr<morphglass::ImageView> arrow;
    };

    ActivityTable() = default;

    void showSelection();

    Handlers handlers_;
    std::vector<ActivityRow> rows_;
    ActivitySort sort_;
    std::string selected_;
    std::map<Resource, morphglass::Color> colors_;
    std::shared_ptr<Content> content_;
    std::shared_ptr<morphglass::TableView> list_;
    std::shared_ptr<morphglass::View> line_;
    std::vector<Title> titles_;
};

} // namespace dewmorph
