//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityRows.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Control/Control.h"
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
    };

    static std::shared_ptr<ActivityTable> create(Handlers handlers);

    void setRows(std::vector<ActivityRow> rows, const ActivitySort &sort, bool isOfApplications = false);

    const std::vector<ActivityRow> &rows() const {
        return rows_;
    }

    // Null when none is.
    const ActivityRow *selected() const;

    void select(const std::string &key);

    // Those of a resource, after the name.
    void setResource(Resource resource);

    const std::shared_ptr<morphglass::TableView> &list() const {
        return list_;
    }

    // Null when the column is not there.
    std::shared_ptr<morphglass::Control> title(ActivityColumn column) const;

    protected:
    void layoutSubviews() override;

    private:
    class Content;
    class List;
    class Row;
    class Cell;

    struct Title {
        ActivityColumn column;
        double width = 0;
        std::shared_ptr<morphglass::Control> control;
        std::shared_ptr<morphglass::Label> label;
        std::shared_ptr<morphglass::ImageView> arrow;
        // Between it and the one before.
        std::shared_ptr<morphglass::View> wall;
    };

    ActivityTable() = default;

    void showSelection();

    void addTitle(ActivityColumn column, const char *text, double width);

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
};

} // namespace dewmorph
