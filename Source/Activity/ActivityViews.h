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
class TableView;
} // namespace morphglass

namespace dewmorph {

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
        std::function<void()> info;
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

    // Those of the columns after the name.
    void setResources(std::vector<Resource> resources);

    const std::shared_ptr<morphglass::TableView> &list() const {
        return list_;
    }

    // Of a column.
    std::shared_ptr<morphglass::Control> title(Resource resource) const;

    // How much of what is under the pointer that row has.
    double hover(size_t row) const;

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
    // The place of the row under the pointer.
    std::optional<size_t> hovered_;
    std::vector<Resource> resources_;
    std::shared_ptr<Content> content_;
    std::shared_ptr<morphglass::TableView> list_;
    std::shared_ptr<morphglass::View> line_;
    std::vector<Title> titles_;
};

} // namespace dewmorph
