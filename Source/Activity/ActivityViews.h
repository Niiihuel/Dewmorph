//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityRows.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Control/Control.h"
#include "Windows/PointerImage.h"
#include <functional>

namespace morphglass {
class ImageView;
class Label;
class ShapeView;
class TableView;
} // namespace morphglass

namespace dewmorph {

// The applications and their programs, with a title to press over each column. The row that is selected is so
// wherever it goes, until it is gone. In the way of the Activity Monitor of a Mac.
class ActivityTable final : public morphglass::View {
    public:
    static constexpr double headerHeight = 28;

    struct Handlers {
        std::function<void(ActivityColumn)> sort;
        std::function<void(const std::string &key)> expand;
        std::function<void()> select;
        // From the menu of a row, which is selected then.
        std::function<void(bool isForced)> quit;
        std::function<bool(const ActivityRow &)> canQuit;
        std::function<void()> info;
        std::function<std::shared_ptr<const morphglass::Image>(const ActivityRow &)> icon;
        // Over what makes a column wider, and when it is not there any longer.
        std::function<void(Pointer)> point;
    };

    static std::shared_ptr<ActivityTable> create(Handlers handlers);

    void setRows(std::vector<ActivityRow> rows, const ActivitySort &sort, bool isOfApplications = false);

    const std::vector<ActivityRow> &rows() const {
        return rows_;
    }

    // Null when none is.
    const ActivityRow *selected() const;

    void select(const std::string &key);

    // Those that the user gave to the columns.
    using Widths = std::map<std::pair<Resource, ActivityColumn>, double>;

    const Widths &widths() const {
        return widths_;
    }

    // Before the columns are there.
    void setWidths(Widths widths) {
        widths_ = std::move(widths);
    }

    // Those of a resource, after the name.
    void setResource(Resource resource);

    const std::shared_ptr<morphglass::TableView> &list() const {
        return list_;
    }

    // Null when the column is not there.
    std::shared_ptr<morphglass::Control> title(ActivityColumn column) const;

    // Between a column and the one before, which share what there is for both as it is dragged. Null for the
    // first one.
    std::shared_ptr<morphglass::Control> divider(ActivityColumn column) const;

    protected:
    void layoutSubviews() override;

    private:
    class Content;
    class List;
    class Row;
    class Cell;
    class Divider;

    struct Title {
        ActivityColumn column;
        double width = 0;
        std::shared_ptr<morphglass::Control> control;
        std::shared_ptr<morphglass::Label> label;
        std::shared_ptr<morphglass::ImageView> arrow;
        // Between it and the one before.
        std::shared_ptr<morphglass::View> wall;
        std::shared_ptr<Divider> divider;
    };

    ActivityTable() = default;

    void showSelection();

    void addTitle(ActivityColumn column, const char *text, double width);

    // Where a column begins, as far as it and the one before can be made narrower.
    void moveStart(ActivityColumn column, double x);

    double startOf(ActivityColumn column) const;

    // From the first to the last.
    std::vector<lightmorph::Rect> columnFrames(double width, double height) const;

    Handlers handlers_;
    std::vector<ActivityRow> rows_;
    ActivitySort sort_;
    bool isOfApplications_ = false;
    std::string selected_;
    std::shared_ptr<Content> content_;
    std::shared_ptr<morphglass::ShapeView> blanks_;
    std::shared_ptr<morphglass::TableView> list_;
    std::shared_ptr<morphglass::View> line_;
    std::vector<Title> titles_;
    Resource resource_ = Resource::Processor;
    // Those that were given by hand, for as long as the window is open.
    Widths widths_;
};

} // namespace dewmorph
