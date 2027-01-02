//
//  Created by niihuel on 2027/1/1.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Windows/SidebarList.h"
#include "Appearance/Accent.h"
#include "Morphglass/Text/Font/Font.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ListContent/ListContentConfiguration.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double inset = 10;
constexpr double radius = 8;
constexpr double headerHeight = 32;
// Its words are at the foot of that.
constexpr double headerFoot = 3;
constexpr double headerStart = 6;
constexpr double end = 10;
// Before what is at the start of a row, which is not quite in the middle of its room.
constexpr double edge = 2;

std::shared_ptr<CollectionLayoutItem> itemOf(double height) {
    return CollectionLayoutItem::make(
        {CollectionLayoutDimension::fractionalWidth(1), CollectionLayoutDimension::absolute(height)}
    );
}

} // namespace

std::shared_ptr<SidebarList> SidebarList::create(Look look, std::function<void(size_t row)> open) {
    std::shared_ptr<SidebarList> list(new SidebarList(std::move(look)));
    list->open_ = std::move(open);
    list->install();
    return list;
}

void SidebarList::install() {
    const auto weak = std::weak_ptr(std::static_pointer_cast<SidebarList>(shared_from_this()));
    list_ = std::make_shared<CollectionView>(std::make_shared<CollectionViewCompositionalLayout>(
        [weak](size_t section, const CollectionLayoutEnvironment &) -> std::shared_ptr<CollectionLayoutSection> {
            const auto self = weak.lock();
            const auto id = self ? self->data_->sectionIdentifierForIndex(section) : std::nullopt;
            if (!id) {
                return nullptr;
            }
            // shortcut: each part is one group with all its rows, whatever can be seen of them; they are some
            // tens, give each row its own group if a list has thousands.
            std::vector<std::shared_ptr<CollectionLayoutItem>> items;
            double height = 0;
            for (const std::string &item : self->data_->snapshot().itemIdentifiersInSection(*id)) {
                const Row &row = self->rows_[*self->indexOf(item)];
                items.push_back(itemOf(row.height));
                height += row.height;
            }
            const auto part = CollectionLayoutSection::make(CollectionLayoutGroup::vertical(
                {CollectionLayoutDimension::fractionalWidth(1), CollectionLayoutDimension::absolute(height)},
                std::move(items)
            ));
            const Row &first = self->rows_[*self->indexOf(*id)];
            const bool hasHeader = first.header && !first.header->empty();
            DirectionalEdgeInsets insets{0, inset, 0, inset};
            insets.top = section == 0 ? self->look_.top : hasHeader ? 0 : self->look_.gap;
            insets.bottom = self->data_->sectionIdentifierForIndex(section + 1) ? 0 : inset;
            part->setContentInsets(insets);
            if (hasHeader) {
                part->setBoundarySupplementaryItems({CollectionLayoutBoundarySupplementaryItem::make(
                    {CollectionLayoutDimension::fractionalWidth(1),
                     CollectionLayoutDimension::absolute(headerHeight)},
                    CollectionElementKindSectionHeader,
                    RectAlignment::Top
                )});
            }
            return part;
        }
    ));
    list_->setBackgroundColor(Color::clear());
    list_->setAlwaysBounceVertical(true);
    list_->setDelegate(weak.lock());
    addSubview(list_);
    const CollectionView::CellRegistration<CollectionViewListCell, std::string> cells(
        [weak](CollectionViewListCell &cell, const IndexPath &, const std::string &id) {
            if (const auto self = weak.lock()) {
                View::performWithoutAnimation([&] { self->configure(cell, id); });
            }
        }
    );
    data_ = DataSource::make(list_, [cells](CollectionView &list, const IndexPath &path, const auto &id) {
        return list.dequeueConfiguredReusableCell(cells, path, id);
    });
    const CollectionView::SupplementaryRegistration<CollectionViewListCell> headers(
        CollectionElementKindSectionHeader,
        [weak](CollectionViewListCell &cell, const std::string &, const IndexPath &path) {
            const auto self = weak.lock();
            const auto id = self ? self->data_->sectionIdentifierForIndex(path.section) : std::nullopt;
            if (!id) {
                return;
            }
            auto content = ListContentConfiguration::sidebarHeader();
            content.text = self->rows_[*self->indexOf(*id)].header;
            content.textProperties.font = Font::systemFont(11, FontWeight::Semibold);
            content.textProperties.color = Color::secondaryLabel();
            content.textProperties.numberOfLines = 1;
            content.axesPreservingSuperviewLayoutMargins = Axis::Neither;
            content.directionalLayoutMargins = {headerHeight / 2 - headerFoot, headerStart, headerFoot, 0};
            cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
            cell.setBackgroundConfiguration(BackgroundConfiguration::clear());
        }
    );
    data_->setSupplementaryViewProvider(
        [headers](CollectionView &list, const std::string &, const IndexPath &path) {
            return list.dequeueConfiguredReusableSupplementary(headers, path);
        }
    );
}

void SidebarList::configure(CollectionViewListCell &cell, const std::string &id) const {
    const auto index = indexOf(id);
    if (!index) {
        return;
    }
    const Row &row = rows_[*index];
    auto content = ListContentConfiguration::sidebarCell();
    content.text = row.title;
    content.textProperties.font =
        Font::systemFont(13, row.isSelected ? FontWeight::Semibold : FontWeight::Regular);
    content.textProperties.color = !row.isEnabled   ? Color::tertiaryLabel()
                                   : row.isSelected ? look_.selectedText
                                                    : Color::label();
    content.textProperties.numberOfLines = row.lines;
    content.axesPreservingSuperviewLayoutMargins = Axis::Neither;
    content.directionalLayoutMargins = {0, row.makeIcon ? 0.0 : row.textStart, 0, row.makeEnd || !row.detail.empty() ? 0 : end};
    cell.setLayoutMargins({0, edge, 0, edge});
    cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
    std::vector<CellAccessory> accessories;
    const auto add = [&](const std::function<std::shared_ptr<View>()> &make, double width, CellAccessoryPlacement side) {
        if (make != nullptr) {
            auto accessory = CellAccessory::customView(make(), side);
            accessory.reservedLayoutWidth = width - edge;
            accessories.push_back(std::move(accessory));
        }
    };
    add(row.makeIcon, row.textStart, CellAccessoryPlacement::Leading);
    if (!row.detail.empty()) {
        // The title is cut before it is.
        const auto detail = std::make_shared<Label>();
        detail->setFont(Font::systemFont(12));
        detail->setTextColor(Color::secondaryLabel());
        detail->setText(row.detail);
        const double width = std::ceil(detail->sizeThatFits({}).width);
        add([detail] { return detail; }, width + 2 * (row.makeEnd ? 0 : end - edge) + edge, CellAccessoryPlacement::Trailing);
    }
    add(row.makeEnd, row.endWidth, CellAccessoryPlacement::Trailing);
    cell.setAccessories(std::move(accessories));
    cell.setAccessibilityLabel(row.title);
    cell.setAccessibilityValue(row.detail);
    cell.setConfigurationUpdateHandler(
        [selected = look_.selected, isTarget = target_ == index](
            CollectionViewCell &cell, const CellConfigurationState &state
        ) {
            auto background = BackgroundConfiguration::clear();
            background.cornerRadius = radius;
            background.backgroundColor = isTarget              ? accentColor().withAlphaComponent(0.3F)
                                         : state.isSelected    ? selected
                                         : state.isHighlighted ? Color::quaternarySystemFill()
                                                               : Color::clear();
            cell.setBackgroundConfiguration(background);
        }
    );
}

std::optional<size_t> SidebarList::indexOf(const std::string &id) const {
    const auto found = std::ranges::find(rows_, id, &Row::id);
    return found == rows_.end() ? std::nullopt : std::optional(static_cast<size_t>(found - rows_.begin()));
}

void SidebarList::setRows(std::vector<Row> rows) {
    const bool areSame = std::ranges::equal(rows, rows_, {}, &Row::id, &Row::id);
    rows_ = std::move(rows);
    target_.reset();
    if (areSame) {
        std::vector<std::string> all;
        for (const Row &row : rows_) {
            all.push_back(row.id);
        }
        refresh(all);
    } else {
        DataSource::Snapshot snapshot;
        for (const Row &row : rows_) {
            if (row.header || snapshot.numberOfSections() == 0) {
                snapshot.appendSections({row.id});
            }
            snapshot.appendItems({row.id});
        }
        data_->applySnapshotUsingReloadData(snapshot);
    }
    select();
}

void SidebarList::refresh(const std::vector<std::string> &ids) {
    auto snapshot = data_->snapshot();
    snapshot.reconfigureItems(ids);
    data_->apply(snapshot, false);
}

void SidebarList::select() {
    const auto chosen = std::ranges::find(rows_, true, &Row::isSelected);
    list_->selectItemAtIndexPath(
        chosen == rows_.end() ? std::nullopt : data_->indexPathForItemIdentifier(chosen->id),
        false,
        CollectionViewScrollPosition::None
    );
}

void SidebarList::setDetail(size_t row, const std::string &detail) {
    rows_[row].detail = detail;
    refresh({rows_[row].id});
}

void SidebarList::setTarget(std::optional<size_t> row) {
    if (const auto old = std::exchange(target_, row); old != row) {
        std::vector<std::string> ids;
        for (const auto &each : {old, row}) {
            if (each && *each < rows_.size()) {
                ids.push_back(rows_[*each].id);
            }
        }
        refresh(ids);
    }
}

std::optional<size_t> SidebarList::rowAt(lightmorph::Point point) const {
    const auto path = list_->indexPathForItemAtPoint(point);
    const auto id = path ? data_->itemIdentifierForIndexPath(*path) : std::nullopt;
    return id ? indexOf(*id) : std::nullopt;
}

std::shared_ptr<View> SidebarList::row(size_t index) const {
    const auto path = data_->indexPathForItemIdentifier(rows_[index].id);
    return path ? list_->cellForItemAtIndexPath(*path) : nullptr;
}

void SidebarList::didSelectItemAtIndexPath(CollectionView &, const IndexPath &path) {
    const auto id = data_->itemIdentifierForIndexPath(path);
    // What opens tells which one is on then, and a press alone does not.
    select();
    if (const auto index = id ? indexOf(*id) : std::nullopt; index && rows_[*index].isEnabled) {
        open_(*index);
    }
}

void SidebarList::layoutSubviews() {
    View::layoutSubviews();
    list_->setFrame(bounds());
}

} // namespace dewmorph
