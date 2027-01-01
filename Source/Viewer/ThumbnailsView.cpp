//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Viewer/ThumbnailsView.h"
#include "Appearance/Accent.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/CollectionView/CollectionViewCell.h"
#include "Morphglass/Views/CollectionViewFlowLayout/CollectionViewFlowLayout.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Size;

constexpr const char *cellName = "thumbnail";
constexpr double margin = 6;
constexpr double nameHeight = 19;
constexpr double plateRadius = 5;
constexpr double pictureRadius = 3;
constexpr size_t kept = 100;

} // namespace

class ThumbnailsView::Cell final : public CollectionViewCell {
    public:
    void install(ThumbnailsView &owner) {
        owner_ = &owner;
        plate_ = std::make_shared<View>();
        plate_->layer()->setCornerRadius(plateRadius);
        contentView()->addSubview(plate_);
        picture_ = std::make_shared<ImageView>();
        picture_->setContentGravity(lightmorph::ContentGravity::Resize);
        picture_->layer()->setCornerRadius(pictureRadius);
        picture_->setClipsToBounds(true);
        // For the plate to be around those that are seen through, and not behind them.
        picture_->setBackgroundColor(MenuController::formBackground());
        contentView()->addSubview(picture_);
        name_ = std::make_shared<Label>();
        name_->setFont(Font::systemFont(13));
        name_->setTextAlignment(TextAlignment::Center);
        contentView()->addSubview(name_);
    }

    void show(size_t index) {
        index_ = index;
        const auto found = owner_->pictures_.find(index);
        picture_->setImage(found == owner_->pictures_.end() ? nullptr : found->second);
        const std::string name = owner_->handlers_.name(index);
        name_->setText(name);
        setAccessibilityLabel(name);
        showSelected();
        setNeedsLayout();
    }

    void showSelected() {
        const bool isSelected = index_ == owner_->selected_;
        plate_->setBackgroundColor(isSelected ? accentColor().withAlphaComponent(0.5F) : Color::clear());
        name_->setTextColor(isSelected ? Color::white() : Color::secondaryLabel());
    }

    size_t index() const {
        return index_;
    }

    protected:
    void layoutSubviews() override {
        CollectionViewCell::layoutSubviews();
        const auto size = bounds().size;
        const double room = size.height - nameHeight - margin;
        Size shown{room, room};
        if (const auto image = picture_->image()) {
            const auto whole = image->size();
            const double scale = std::min((size.width - 2 * margin) / whole.width, room / whole.height);
            shown = {whole.width * scale, whole.height * scale};
        }
        const double x = (size.width - shown.width) / 2;
        const double y = margin + room - shown.height;
        picture_->setFrame({x, y, shown.width, shown.height});
        // With the name in it.
        plate_->setFrame({x - margin, y - margin, shown.width + 2 * margin, size.height - y + margin});
        name_->setFrame({x, size.height - nameHeight, shown.width, nameHeight});
    }

    private:
    ThumbnailsView *owner_ = nullptr;
    size_t index_ = 0;
    std::shared_ptr<View> plate_;
    std::shared_ptr<ImageView> picture_;
    std::shared_ptr<Label> name_;
};

class ThumbnailsView::Content final : public CollectionViewDataSource, public CollectionViewDelegate {
    public:
    explicit Content(ThumbnailsView &owner) : owner_(owner) {}

    size_t numberOfItemsInSection(CollectionView &, size_t) override {
        return owner_.count_;
    }

    std::shared_ptr<CollectionViewCell>
    cellForItemAtIndexPath(CollectionView &list, const IndexPath &place) override {
        const auto cell = std::static_pointer_cast<Cell>(list.dequeueReusableCell(cellName, place));
        cell->show(place.item);
        if (!owner_.pictures_.contains(place.item)) {
            // Asked for once.
            owner_.pictures_[place.item] = nullptr;
            owner_.handlers_.draw(
                place.item,
                [weak = std::weak_ptr<Responder>(owner_.shared_from_this()),
                 turn = owner_.turn_,
                 index = place.item](auto image) {
                    const auto owner = std::static_pointer_cast<ThumbnailsView>(weak.lock());
                    if (!owner || owner->turn_ != turn) {
                        return;
                    }
                    owner->pictures_[index] = std::move(image);
                    // A document of a thousand pages does not keep them all.
                    std::erase_if(owner->pictures_, [index](const auto &one) {
                        return one.first + kept < index || one.first > index + kept;
                    });
                    if (const auto shown = std::static_pointer_cast<Cell>(owner->cell(index))) {
                        shown->show(index);
                    }
                }
            );
        }
        return cell;
    }

    void willDisplayCell(CollectionView &, CollectionViewCell &cell, const IndexPath &place) override {
        // Those that were made before they were seen were not told of what came since.
        static_cast<Cell &>(cell).show(place.item);
    }

    void didSelectItemAtIndexPath(CollectionView &, const IndexPath &place) override {
        owner_.handlers_.open(place.item);
    }

    private:
    ThumbnailsView &owner_;
};

std::shared_ptr<ThumbnailsView> ThumbnailsView::create(Handlers handlers) {
    std::shared_ptr<ThumbnailsView> view(new ThumbnailsView);
    auto *self = view.get();
    view->handlers_ = std::move(handlers);
    const auto layout = std::make_shared<CollectionViewFlowLayout>();
    layout->setMinimumLineSpacing(10);
    view->layout_ = layout;
    view->content_ = std::make_shared<Content>(*view);
    view->list_ = std::make_shared<CollectionView>(layout);
    view->list_->registerCell(cellName, [self] {
        const auto cell = std::make_shared<Cell>();
        cell->install(*self);
        return cell;
    });
    view->list_->setAccessibilityLabel(tr("Thumbnails"));
    view->list_->setDataSource(view->content_);
    view->list_->setDelegate(view->content_);
    view->addSubview(view->list_);
    return view;
}

void ThumbnailsView::setCount(size_t count, double share) {
    layout_->setItemSize(
        {side + 2 * margin, std::round(side * std::min(share, mostShare)) + margin + nameHeight}
    );
    count_ = count;
    selected_ = 0;
    ++turn_;
    pictures_.clear();
    list_->reloadData();
}

void ThumbnailsView::select(size_t index) {
    if (index == selected_ || index >= count_) {
        return;
    }
    selected_ = index;
    for (const auto &cell : list_->visibleCells()) {
        std::static_pointer_cast<Cell>(cell)->showSelected();
    }
    if (list_->bounds().size.height > 0) {
        list_->layoutIfNeeded();
        list_->scrollToItemAtIndexPath(
            IndexPath::forItem(index, 0), CollectionViewScrollPosition::CenteredVertically, true
        );
    }
}

std::shared_ptr<ScrollView> ThumbnailsView::scroll() const {
    return list_;
}

std::shared_ptr<View> ThumbnailsView::cell(size_t index) const {
    return list_->cellForItemAtIndexPath(IndexPath::forItem(index, 0));
}

void ThumbnailsView::layoutSubviews() {
    View::layoutSubviews();
    list_->setFrame(bounds());
}

} // namespace dewmorph
