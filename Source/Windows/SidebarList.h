//
//  Created by niihuel on 2027/1/1.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/CollectionViewDiffableDataSource/CollectionViewDiffableDataSource.h"
#include "Morphglass/Views/CollectionViewListCell/CellAccessory.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class CollectionViewListCell;
}

namespace dewmorph {

// The rows at the side of a window, in a list of the kit with the sizes of a Mac.
class SidebarList final : public morphglass::View, public morphglass::CollectionViewDelegate {
    public:
    struct Row {
        // Of its own in the list.
        std::string id;
        std::string title;
        // It starts a part, under this or after a gap.
        std::optional<std::string> header;
        // At its end, paler.
        std::string detail;
        // At its start, as wide as `textStart`.
        std::function<std::shared_ptr<morphglass::View>()> makeIcon;
        double textStart = 36;
        double height = 32;
        size_t lines = 1;
        bool isSelected = false;
        bool isEnabled = true;
        // At its end.
        std::function<std::shared_ptr<morphglass::View>()> makeEnd;
        double endWidth = 0;
    };

    struct Look {
        // Behind the one that is selected, and of its text.
        morphglass::Color selected;
        morphglass::Color selectedText;
        // Under the last part, and over the first.
        double top = 0;
        double gap = 0;
    };

    static std::shared_ptr<SidebarList> create(Look look, std::function<void(size_t row)> open);

    void setRows(std::vector<Row> rows);

    void setDetail(size_t row, const std::string &detail);

    // The one that something is dragged over.
    void setTarget(std::optional<size_t> row);

    std::optional<size_t> rowAt(lightmorph::Point point) const;

    // Null while it is not seen.
    std::shared_ptr<morphglass::View> row(size_t index) const;

    const std::shared_ptr<morphglass::CollectionView> &list() const {
        return list_;
    }

    void
    didSelectItemAtIndexPath(morphglass::CollectionView &list, const morphglass::IndexPath &path) override;

    protected:
    void layoutSubviews() override;

    private:
    using DataSource = morphglass::CollectionViewDiffableDataSource<std::string, std::string>;

    explicit SidebarList(Look look) : look_(std::move(look)) {}

    void install();

    void configure(morphglass::CollectionViewListCell &cell, const std::string &id) const;

    std::optional<size_t> indexOf(const std::string &id) const;

    void refresh(const std::vector<std::string> &ids);

    void select();

    const Look look_;
    std::function<void(size_t row)> open_;
    std::vector<Row> rows_;
    std::optional<size_t> target_;
    std::shared_ptr<morphglass::CollectionView> list_;
    std::shared_ptr<DataSource> data_;
};

} // namespace dewmorph
