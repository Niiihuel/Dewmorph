//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FilesView.h"
#include "Appearance/Accent.h"
#include "Files/FilesParts.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Interactions/DragInteraction/DragInteraction.h"
#include "Morphglass/Interactions/DropInteraction/DropInteraction.h"
#include "Morphglass/Menus/ContextMenuConfiguration/ContextMenuConfiguration.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BackgroundConfiguration/BackgroundConfiguration.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/CollectionView/CollectionViewCell.h"
#include "Morphglass/Views/CollectionViewFlowLayout/CollectionViewFlowLayout.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <ctime>
#include <glib.h>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;
using lightmorph::Rect;
using lightmorph::Size;

constexpr const char *cellName = "file";

// Measured on the Finder of macOS 27, as it has them at first.
constexpr double tileWidth = 112;
constexpr double tileHeight = 112;
constexpr double tileMargin = 9.5;
constexpr double tileTop = 10;
constexpr double iconSide = 64;
constexpr double iconMargin = 4;
// A picture leaves some of that room around it.
constexpr double pictureShare = 0.89;
constexpr double iconRadius = 8;
constexpr double nameGap = 2.5;
constexpr double namePadding = 5;
constexpr double nameRadius = 5;

constexpr double rowInset = 9.5;
constexpr double rowTop = 6;
constexpr double rowIcon = 15;
constexpr double rowGap = 5.5;
constexpr double rowRadius = 5;
// Of what is in a column, from its line and to the next one.
constexpr double columnStart = 8;
constexpr double columnEnd = 6.5;
constexpr double columnLine = 15;
constexpr double leastName = 170;
constexpr double pictureRadius = 4;
constexpr double chevronWidth = 14;
constexpr double dotSide = 9;
// Each is over a part of the one before.
constexpr double dotStep = 5;
constexpr size_t mostDots = 3;

// In a line under what is in one of them.
constexpr double stripTile = 59;
constexpr double stripIcon = 48;
constexpr double stripMargin = 2.5;

// How many go with the pointer. The rest are only counted.
constexpr size_t mostDragged = 12;

// How long after a letter the next one goes on with the name.
constexpr double typingPause = 1;

struct Column {
    FileOrder order;
    const char *title;
    double width;
};

// After the name, which has the rest. From the line before each one to the next.
constexpr std::array columns{
    Column{FileOrder::Modified, "Date Modified", 181},
    Column{FileOrder::Size, "Size", 97},
    Column{FileOrder::Kind, "Kind", 121}
};

double rowHeight(FilesWay way) {
    return way == FilesWay::List ? 20 : 22;
}

// Up to the icon. In a list there is room for what opens a folder in its place.
double rowMargin(FilesWay way) {
    return way == FilesWay::List ? 26 : 16;
}

// Their places in a row of this width. Those that have no room have no width, the last ones first.
std::array<Rect, columns.size()> columnFrames(double width, double height, FilesWay way) {
    std::array<Rect, columns.size()> frames;
    if (way != FilesWay::List) {
        return frames;
    }
    const double room = width - rowMargin(way) - rowInset - rowIcon - leastName;
    size_t count = 0;
    double used = 0;
    while (count < columns.size() && used + columns[count].width <= room) {
        used += columns[count++].width;
    }
    double start = width - rowInset - used;
    for (size_t index = 0; index < count; ++index) {
        frames[index] = {start + columnStart, 0, columns[index].width - columnStart - columnEnd, height};
        start += columns[index].width;
    }
    return frames;
}

double nameEnd(double width, FilesWay way) {
    if (way == FilesWay::Columns) {
        return width - rowInset - chevronWidth - 4;
    }
    const auto first = columnFrames(width, 0, way).front();
    return first.size.width > 0 ? first.origin.x - 2 * columnStart : width - rowInset - columnStart;
}

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, const Color &color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    return label;
}

bool intersects(const Rect &one, const Rect &other) {
    return one.origin.x < other.origin.x + other.size.width &&
           other.origin.x < one.origin.x + one.size.width &&
           one.origin.y < other.origin.y + other.size.height &&
           other.origin.y < one.origin.y + one.size.height;
}

std::string sizeOf(const FileEntry &entry) {
    return entry.isFolder ? "--" : fileSizeText(entry.size);
}

// In a Mac Control makes a press that of the other button. Here it adds one more file.
bool isAdding(const GestureRecognizer &gesture) {
    return gesture.buttonMask() == EventButtonMask::Primary &&
           (gesture.modifierFlags() & KeyModifierFlags::Control) != KeyModifierFlags::None;
}

double secondsNow() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace

// The same one for both ways, so that what is selected, pressed or typed is so in both.
class FilesView::Cell final : public CollectionViewCell {
    public:
    void install(FilesView &files) {
        files_ = &files;
        const auto content = contentView();
        plate_ = std::make_shared<View>();
        plate_->layer()->setCornerRadius(iconRadius);
        content->addSubview(plate_);
        shade_ = std::make_shared<View>();
        shade_->setBackgroundColor(Color::white());
        shade_->layer()->setCornerRadius(pictureRadius);
        shade_->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
        shade_->layer()->setShadowOpacity(0.22F);
        shade_->layer()->setShadowRadius(2.5);
        shade_->layer()->setShadowOffset({0, 1});
        content->addSubview(shade_);
        icon_ = std::make_shared<ImageView>();
        icon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        icon_->setTintColor(Color::secondaryLabel());
        content->addSubview(icon_);
        pill_ = std::make_shared<View>();
        pill_->layer()->setCornerRadius(nameRadius);
        content->addSubview(pill_);
        name_ = makeLabel(12, FontWeight::Regular, Color::label());
        name_->setLineBreakMode(LineBreakMode::TruncatingMiddle);
        content->addSubview(name_);
        for (const Column &column : columns) {
            values_.push_back(makeLabel(13, FontWeight::Regular, Color::secondaryLabel()));
            values_.back()->setTextAlignment(
                column.order == FileOrder::Size ? TextAlignment::Right : TextAlignment::Left
            );
            content->addSubview(values_.back());
        }
        for (size_t index = 0; index < mostDots; ++index) {
            const auto dot = std::make_shared<View>();
            dot->layer()->setCornerRadius(dotSide / 2);
            content->addSubview(dot);
            dots_.push_back(dot);
        }
        chevron_ = makeSymbol("chevron.forward", 9, Color::tertiaryLabel());
        content->addSubview(chevron_);
    }

    void show(size_t index) {
        index_ = index;
        const FileEntry &entry = files_->entries_[index];
        const bool isRow = files_->isRow();
        name_->setText(entry.name);
        name_->setFont(Font::systemFont(isRow ? 13 : 12));
        name_->setNumberOfLines(isRow ? 1 : 2);
        name_->setTextAlignment(isRow ? TextAlignment::Left : TextAlignment::Center);
        const std::string size = sizeOf(entry);
        const std::string date = dateText(entry.modified, std::time(nullptr));
        values_[0]->setText(date);
        values_[1]->setText(size);
        values_[2]->setText(entry.kind);
        // What is hidden is paler, as in the Finder.
        contentView()->setAlpha(entry.isHidden ? 0.55 : 1);
        // It may still be laid out once the files are others.
        hasPicture_ = !entry.picture.empty();
        shownDots_ = files_->way_ == FilesWay::Gallery ? 0 : std::min(entry.tags.size(), mostDots);
        for (size_t dot = 0; dot < dots_.size(); ++dot) {
            const bool isThere = dot < shownDots_;
            dots_[dot]->setHidden(!isThere);
            dots_[dot]->setBackgroundColor(isThere ? tagColor(entry.tags[dot]) : Color::clear());
        }
        chevron_->setHidden(files_->way_ != FilesWay::Columns || !entry.isFolder);
        setAccessibilityLabel(entry.name);
        setAccessibilityValue(entry.isFolder ? entry.kind : entry.kind + ", " + size);
        showLook();
        setNeedsUpdateConfiguration();
        setNeedsLayout();
    }

    void showLook() {
        icon_->setImage(files_->handlers_.look(files_->entries_[index_], files_->isRow()));
        setNeedsLayout();
    }

    size_t index() const {
        return index_;
    }

    // Whether what is there is the file, and not what is around it.
    bool isAt(Point point) const {
        const auto isIn = [&](const Rect &frame) {
            return point.x >= frame.origin.x && point.x < frame.origin.x + frame.size.width &&
                   point.y >= frame.origin.y && point.y < frame.origin.y + frame.size.height;
        };
        return files_->isRow() || isIn(plate_->frame()) || isIn(pill_->frame());
    }

    // What goes with the pointer when it is dragged.
    const std::shared_ptr<ImageView> &icon() const {
        return icon_;
    }

    // Of the name, for the field that takes its place.
    Rect nameFrame() const {
        return files_->isRow()
                   ? Rect{name_->frame().origin.x - namePadding,
                          2,
                          nameEnd(bounds().size.width, files_->way_) - name_->frame().origin.x + namePadding,
                          rowHeight(files_->way_) - 4}
                   : Rect{2, pill_->frame().origin.y, bounds().size.width - 4, 22};
    }

    void setNameHidden(bool isHidden) {
        const bool isStrip = files_->way_ == FilesWay::Gallery;
        name_->setHidden(isHidden || isStrip);
        pill_->setHidden(isHidden || isStrip);
    }

    // The gestures ask what was touched, which is the whole of it.
    std::shared_ptr<View> hitTest(Point point) override {
        return CollectionViewCell::hitTest(point) ? shared_from_this() : nullptr;
    }

    bool gestureRecognizerShouldBegin(const GestureRecognizer &gesture) override {
        return !isAdding(gesture) && CollectionViewCell::gestureRecognizerShouldBegin(gesture);
    }

    // What is selected shows where the keyboard is.
    std::optional<FocusEffect> focusEffect() const override {
        return std::nullopt;
    }

    void focusDidChange(bool isFocused) override {
        CollectionViewCell::focusDidChange(isFocused);
        if (isFocused && index_ < files_->entries_.size() &&
            !files_->selected_.contains(files_->entries_[index_].uri)) {
            files_->press(index_, false, false);
        }
    }

    protected:
    void updateConfiguration(const CellConfigurationState &state) override {
        CollectionViewCell::updateConfiguration(state);
        const bool isRow = files_->isRow();
        const bool isTarget = !files_->target_.empty() && index_ < files_->entries_.size() &&
                              files_->entries_[index_].uri == files_->target_;
        auto background = BackgroundConfiguration::clear();
        if (isRow) {
            background.cornerRadius = rowRadius;
            background.backgroundInsets = {0, rowInset, 0, rowInset};
            // Of the columns the path is gray, and only where the keyboard is has the accent.
            background.backgroundColor = isTarget || (state.isSelected && files_->isActive_) ? accentColor()
                                         : state.isSelected ? Color::secondarySystemFill()
                                         : index_ % 2 && files_->way_ == FilesWay::List ? windowStripe()
                                                                                        : Color::clear();
        }
        const bool isVivid = isRow && (isTarget || (state.isSelected && files_->isActive_));
        for (const auto &value : values_) {
            value->setTextColor(isVivid ? Color::white() : Color::secondaryLabel());
        }
        chevron_->setTintColor(isVivid ? Color::white() : Color::tertiaryLabel());
        setBackgroundConfiguration(background);
        const bool isTile = (state.isSelected || isTarget) && !isRow;
        plate_->setBackgroundColor(
            !isTile                             ? Color::clear()
            : files_->way_ == FilesWay::Gallery ? Color::systemGray().withAlphaComponent(0.55F)
                                                : Color::secondarySystemFill()
        );
        pill_->setBackgroundColor(isTile ? accentColor() : Color::clear());
        name_->setTextColor(isTile || isVivid ? Color::white() : Color::label().withAlphaComponent(0.85F));
    }

    void layoutSubviews() override {
        CollectionViewCell::layoutSubviews();
        const auto size = bounds().size;
        const bool isRow = files_->isRow();
        const bool isStrip = files_->way_ == FilesWay::Gallery;
        const double side = isRow ? rowIcon : isStrip ? stripIcon : iconSide;
        const Point center =
            isRow || isStrip
                ? Point{isRow ? rowMargin(files_->way_) + rowIcon / 2 : size.width / 2, size.height / 2}
                : Point{size.width / 2, iconMargin + iconSide / 2};
        plate_->setFrame(
            {center.x - side / 2 - iconMargin,
             center.y - side / 2 - iconMargin,
             side + 2 * iconMargin,
             side + 2 * iconMargin}
        );
        layoutIcon(center, side);
        const auto frames = columnFrames(size.width, size.height, files_->way_);
        for (size_t index = 0; index < values_.size(); ++index) {
            values_[index]->setHidden(!isRow || frames[index].size.width == 0);
            values_[index]->setFrame(frames[index]);
        }
        const double dotsWidth = shownDots_ ? dotSide + dotStep * static_cast<double>(shownDots_ - 1) + 4 : 0;
        if (isRow) {
            const double start = rowMargin(files_->way_) + rowIcon + rowGap;
            const double end = nameEnd(size.width, files_->way_);
            name_->setFrame({start, 0, std::max(0.0, end - dotsWidth - start), size.height});
            pill_->setFrame(name_->frame());
            layoutDots(end - dotsWidth + 4, size.height / 2);
            chevron_->setFrame({size.width - rowInset - chevronWidth - 2, 0, chevronWidth, size.height});
            return;
        }
        const double room = size.width - 2 * namePadding - 4 - dotsWidth;
        const auto text = name_->sizeThatFits({room, 100});
        const double width = std::min(room, std::ceil(text.width));
        const double top = iconSide + 2 * iconMargin + nameGap;
        name_->setFrame(
            {std::round((size.width - width + dotsWidth) / 2), top + 1, width, std::ceil(text.height)}
        );
        pill_->setFrame(
            {name_->frame().origin.x - namePadding, top, width + 2 * namePadding, std::ceil(text.height) + 2}
        );
        layoutDots(name_->frame().origin.x - namePadding - dotsWidth + 2, top + 9);
    }

    private:
    void layoutDots(double start, double middle) {
        for (const auto &dot : dots_) {
            dot->setFrame({start, middle - dotSide / 2, dotSide, dotSide});
            start += dotStep;
        }
    }

    // A picture has its corners and its shadow where it ends, and not where the room for it does.
    void layoutIcon(Point center, double side) {
        const auto image = icon_->image();
        const bool isPicture = image && hasPicture_ && !image->isSymbolImage();
        Size shown{side, side};
        if (isPicture && image->size().width > 0 && image->size().height > 0) {
            const double room = files_->way_ == FilesWay::Gallery ? side : side * pictureShare;
            const double scale = room / std::max(image->size().width, image->size().height);
            shown = {image->size().width * scale, image->size().height * scale};
        }
        icon_->setFrame({center.x - shown.width / 2, center.y - shown.height / 2, shown.width, shown.height});
        icon_->layer()->setCornerRadius(isPicture ? pictureRadius : 0);
        icon_->setClipsToBounds(isPicture);
        shade_->setFrame(icon_->frame());
        shade_->setHidden(!isPicture || files_->isRow());
    }

    FilesView *files_ = nullptr;
    size_t index_ = 0;
    bool hasPicture_ = false;
    size_t shownDots_ = 0;
    std::shared_ptr<View> plate_;
    // Behind a picture, which is cut at its corners.
    std::shared_ptr<View> shade_;
    std::shared_ptr<ImageView> icon_;
    std::shared_ptr<View> pill_;
    std::shared_ptr<Label> name_;
    std::vector<std::shared_ptr<Label>> values_;
    std::vector<std::shared_ptr<View>> dots_;
    std::shared_ptr<ImageView> chevron_;
};

// The pointer selects as in the Finder: at once, with Control one more and with Shift all up to there, and
// from an empty place those that a box touches.
class FilesView::Grid final : public CollectionView {
    public:
    Grid(FilesView &files, std::shared_ptr<CollectionViewLayout> layout)
        : CollectionView(std::move(layout)), files_(files) {}

    void touchesBegan(const Touches &touches, const Event &event) override {
        const auto touch = touches.empty() ? nullptr : touches.front();
        const auto point = touch ? touch->locationInView(shared_from_this()) : std::nullopt;
        // The other button opens the menu.
        if (!point || touch_ || (event.buttonMask() & EventButtonMask::Secondary) != EventButtonMask::None) {
            return;
        }
        const auto lifetime = shared_from_this();
        files_.handlers_.activate();
        files_.endRenaming(true);
        const auto isHeld = [&](KeyModifierFlags flag) {
            return (event.modifierFlags() & flag) != KeyModifierFlags::None;
        };
        const bool isAdded = isHeld(KeyModifierFlags::Control);
        const bool isRange = isHeld(KeyModifierFlags::Shift);
        touch_ = touch;
        single_.reset();
        start_.reset();
        const auto index = fileAt(*point);
        const bool isPlain = !isAdded && !isRange;
        opens_ = index && isPlain && touch->tapCount() > 1;
        if (index && isPlain && files_.selected_.contains(files_.entries_[*index].uri)) {
            // The others stay until it is known that it is not the beginning of something with them all.
            single_ = index;
            return;
        }
        if (!index) {
            start_ = point;
            kept_ = isPlain ? std::set<std::string>() : files_.selected_;
            files_.setSelected(kept_);
            return;
        }
        files_.press(index, isAdded, isRange);
    }

    void touchesMoved(const Touches &touches, const Event &) override {
        const auto point = isOf(touches) ? touch_->locationInView(shared_from_this()) : std::nullopt;
        if (!point || !start_) {
            return;
        }
        const Rect box{
            std::min(start_->x, point->x),
            std::min(start_->y, point->y),
            std::abs(start_->x - point->x),
            std::abs(start_->y - point->y)
        };
        if (!box_) {
            box_ = std::make_shared<View>();
            box_->setBackgroundColor(accentColor().withAlphaComponent(0.16));
            box_->layer()->setCornerRadius(3);
            addSubview(box_);
        }
        box_->setFrame(box);
        // shortcut: it does not scroll at the edges; do it when folders with more than a window are selected
        // so.
        auto selected = kept_;
        for (const auto &each : collectionViewLayout()->layoutAttributesForElementsInRect(box)) {
            if (intersects(each->frame(), box)) {
                selected.insert(files_.entries_[each->indexPath().item].uri);
            }
        }
        files_.setSelected(std::move(selected));
    }

    void touchesEnded(const Touches &touches, const Event &) override {
        if (!isOf(touches)) {
            return;
        }
        const auto lifetime = shared_from_this();
        const bool opens = opens_;
        const auto single = single_;
        finish();
        if (single) {
            files_.press(single, false, false);
        }
        if (opens) {
            files_.handlers_.open();
        }
    }

    void touchesCancelled(const Touches &touches, const Event &) override {
        if (isOf(touches)) {
            finish();
        }
    }

    bool handleKeyEvent(const KeyEvent &event) override {
        // Not as the kit's, where Space and Return select.
        return files_.handleKeyEvent(event) || ScrollView::handleKeyEvent(event);
    }

    bool gestureRecognizerShouldBegin(const GestureRecognizer &gesture) override {
        return !isAdding(gesture) && CollectionView::gestureRecognizerShouldBegin(gesture);
    }

    std::optional<size_t> fileAt(Point point) {
        const auto place = indexPathForItemAtPoint(point);
        const auto cell = place ? std::static_pointer_cast<Cell>(cellForItemAtIndexPath(*place)) : nullptr;
        const auto inside = cell ? convertPointToView(point, cell) : std::nullopt;
        return inside && cell->isAt(*inside) ? std::optional(place->item) : std::nullopt;
    }

    private:
    bool isOf(const Touches &touches) const {
        return touch_ && std::ranges::find(touches, touch_) != touches.end();
    }

    void finish() {
        touch_.reset();
        start_.reset();
        single_.reset();
        opens_ = false;
        if (box_) {
            box_->removeFromSuperview();
            box_.reset();
        }
    }

    FilesView &files_;
    std::shared_ptr<Touch> touch_;
    std::optional<size_t> single_;
    bool opens_ = false;
    std::optional<Point> start_;
    std::set<std::string> kept_;
    std::shared_ptr<View> box_;
};

class FilesView::Content final : public CollectionViewDataSource,
                                 public CollectionViewDelegate,
                                 public DragInteractionDelegate,
                                 public DropInteractionDelegate {
    public:
    explicit Content(FilesView &files) : files_(files) {}

    // Also for a press to be one of a pointer, which the kit's window makes a finger's where nothing is
    // dragged: a finger scrolls, and a pointer draws a box.
    std::vector<DragItem> itemsForBeginningDrag(DragInteraction &, Point location) override {
        const auto grid = std::static_pointer_cast<Grid>(files_.grid_);
        if (files_.field_ || !grid->fileAt(location)) {
            return {};
        }
        std::vector<DragItem> items;
        for (const FileEntry &entry : files_.selected()) {
            items.push_back({.item = {.url = entry.uri}, .localObject = entry.uri});
        }
        return items;
    }

    std::optional<TargetedPreview> previewForLiftingItem(DragInteraction &, const DragItem &item) override {
        const auto index = files_.indexOf(item.item.url);
        const auto cell = index ? std::static_pointer_cast<Cell>(files_.cell(*index)) : nullptr;
        if (!cell || lifted_ >= mostDragged) {
            return std::nullopt;
        }
        ++lifted_;
        return TargetedPreview(cell->icon());
    }

    void sessionWillBegin(DragInteraction &, DragSession &) override {
        isOut_ = false;
    }

    void sessionDidMove(DragInteraction &, DragSession &session) override {
        const auto window = files_.window();
        const auto point = window ? session.locationInView(window) : std::nullopt;
        if (!point || isOut_) {
            return;
        }
        const auto size = window->bounds().size;
        if (point->x < 0 || point->y < 0 || point->x >= size.width || point->y >= size.height) {
            isOut_ = true;
            std::vector<std::string> uris;
            for (const DragItem &item : session.items()) {
                uris.push_back(item.item.url);
            }
            files_.handlers_.dragOut(uris);
        }
    }

    void sessionDidEnd(DragInteraction &, DragSession &, DropOperation) override {
        lifted_ = 0;
    }

    DropOperation sessionDidUpdate(DropInteraction &, const DragSession &session) override {
        const std::string folder = folderAt(session);
        const auto operation = files_.handlers_.propose(folder, session);
        files_.setTarget(operation == DropOperation::Cancel ? "" : folder);
        // Between those that would not take it is the folder that they are in.
        return operation == DropOperation::Cancel && !folder.empty() ? files_.handlers_.propose("", session)
                                                                     : operation;
    }

    void sessionDidExit(DropInteraction &, const DragSession &) override {
        files_.setTarget("");
    }

    void performDrop(DropInteraction &, const DragSession &session) override {
        std::string folder = folderAt(session);
        files_.setTarget("");
        if (!folder.empty() && files_.handlers_.propose(folder, session) == DropOperation::Cancel) {
            folder.clear();
        }
        files_.handlers_.drop(folder, session);
    }

    size_t numberOfItemsInSection(CollectionView &, size_t) override {
        return files_.entries_.size();
    }

    std::shared_ptr<CollectionViewCell>
    cellForItemAtIndexPath(CollectionView &grid, const IndexPath &place) override {
        const auto cell = std::static_pointer_cast<Cell>(grid.dequeueReusableCell(cellName, place));
        cell->show(place.item);
        cell->setNameHidden(files_.field_ && files_.entries_[place.item].uri == files_.renamed_);
        return cell;
    }

    bool implementsContextMenuConfiguration() const override {
        return true;
    }

    std::shared_ptr<ContextMenuConfiguration> contextMenuConfigurationForItemsAtIndexPaths(
        CollectionView &, const std::vector<IndexPath> &, Point point
    ) override {
        files_.handlers_.activate();
        files_.endRenaming(true);
        const auto index = std::static_pointer_cast<Grid>(files_.grid_)->fileAt(point);
        if (!index) {
            files_.setSelected({});
        } else if (!files_.selected_.contains(files_.entries_[*index].uri)) {
            files_.press(index, false, false);
        }
        return ContextMenuConfiguration::create("files", [this](const auto &) {
            return files_.handlers_.menu();
        });
    }

    private:
    std::string folderAt(const DragSession &session) const {
        const auto point = session.locationInView(files_.grid_);
        const auto index =
            point ? std::static_pointer_cast<Grid>(files_.grid_)->fileAt(*point) : std::nullopt;
        return index && files_.entries_[*index].isFolder ? files_.entries_[*index].uri : "";
    }

    FilesView &files_;
    size_t lifted_ = 0;
    bool isOut_ = false;
};

std::shared_ptr<FilesView> FilesView::create(Handlers handlers) {
    std::shared_ptr<FilesView> files(new FilesView);
    auto *self = files.get();
    files->handlers_ = std::move(handlers);
    files->layout_ = std::make_shared<CollectionViewFlowLayout>();
    files->layout_->setMinimumInteritemSpacing(0);
    files->content_ = std::make_shared<Content>(*files);
    files->grid_ = std::make_shared<Grid>(*files, files->layout_);
    files->grid_->registerCell(cellName, [self] {
        const auto cell = std::make_shared<Cell>();
        cell->install(*self);
        return cell;
    });
    files->grid_->setAllowsMultipleSelection(true);
    files->grid_->setAlwaysBounceVertical(true);
    files->grid_->setAccessibilityLabel(tr("Files"));
    files->grid_->setDataSource(files->content_);
    files->grid_->setDelegate(files->content_);
    files->grid_->addInteraction(std::make_shared<DragInteraction>(files->content_));
    files->grid_->addInteraction(std::make_shared<DropInteraction>(files->content_));
    files->grid_->topEdgeEffect().setHidden(true);
    // Behind the rows, and where there are none.
    files->stripes_ = std::make_shared<View>();
    files->stripes_->setUserInteractionEnabled(false);
    files->grid_->insertSubview(files->stripes_, 0);
    files->addSubview(files->grid_);
    files->line_ = std::make_shared<View>();
    files->line_->setBackgroundColor(windowLine());
    files->addSubview(files->line_);
    const auto addTitle = [&](FileOrder order, const char *text) {
        Title title{.order = order};
        title.control = std::make_shared<Control>();
        title.control->setAccessibilityLabel(std::string(tr("Sort by ")) + text);
        title.label = makeLabel(11, FontWeight::Medium, Color::secondaryLabel());
        title.label->setText(text);
        title.arrow = std::make_shared<ImageView>();
        title.arrow->setContentGravity(lightmorph::ContentGravity::Center);
        title.arrow->setTintColor(Color::secondaryLabel());
        title.control->addSubview(title.label);
        title.control->addSubview(title.arrow);
        title.control->addAction(
            [self, order](const auto &) { self->handlers_.sort(order); }, ControlEvent::TouchUpInside
        );
        files->addSubview(title.control);
        title.line = std::make_shared<View>();
        title.line->setBackgroundColor(windowLine());
        files->addSubview(title.line);
        files->titles_.push_back(std::move(title));
    };
    addTitle(FileOrder::Name, tr("Name"));
    for (const Column &column : columns) {
        addTitle(column.order, tr(column.title));
    }
    files->setOrder(FileOrder::Name, true);
    return files;
}

std::shared_ptr<View> FilesView::cell(size_t index) const {
    return grid_->cellForItemAtIndexPath(IndexPath::forItem(index, 0));
}

std::shared_ptr<Control> FilesView::title(FileOrder order) const {
    return std::ranges::find(titles_, order, &Title::order)->control;
}

std::optional<size_t> FilesView::indexOf(const std::string &uri) const {
    const auto found = std::ranges::find(entries_, uri, &FileEntry::uri);
    return found == entries_.end() ? std::nullopt
                                   : std::optional(static_cast<size_t>(found - entries_.begin()));
}

std::vector<FileEntry> FilesView::selected() const {
    std::vector<FileEntry> all;
    std::ranges::copy_if(entries_, std::back_inserter(all), [this](const FileEntry &entry) {
        return selected_.contains(entry.uri);
    });
    return all;
}

void FilesView::setEntries(std::vector<FileEntry> entries, bool isOther) {
    if (isOther) {
        endRenaming(false);
        selected_.clear();
        lead_.clear();
        anchor_.clear();
    }
    if (entries != entries_) {
        const auto owner = window();
        const auto focused = owner ? owner->focusSystem().focusedView() : nullptr;
        const bool hadFocus = focused && focused->isDescendantOfView(grid_);
        entries_ = std::move(entries);
        std::erase_if(selected_, [this](const std::string &uri) { return !indexOf(uri); });
        // The field stays over its file while others come and go.
        if (field_ && !indexOf(renamed_)) {
            endRenaming(false);
        }
        grid_->reloadData();
        grid_->layoutIfNeeded();
        placeStripes();
        if (hadFocus && !isOther && selected_.contains(lead_)) {
            focusLead();
        }
    }
    if (isOther) {
        grid_->setContentOffset({0, -grid_->adjustedContentInset().top_}, false);
    }
    placeField();
    showSelection();
    handlers_.select();
}

void FilesView::setOrder(FileOrder order, bool isAscending) {
    order_ = order;
    isAscending_ = isAscending;
    for (const Title &title : titles_) {
        const bool isSorted = title.order == order;
        title.label->setTextColor(isSorted ? Color::label() : Color::secondaryLabel());
        title.label->setFont(Font::systemFont(11, isSorted ? FontWeight::Semibold : FontWeight::Medium));
        title.arrow->setImage(
            isSorted ? Image::systemNamed(
                           isAscending ? "chevron.up" : "chevron.down",
                           ImageSymbolConfiguration::withPointSize(8, ImageSymbolWeight::Medium)
                       )
                     : nullptr
        );
    }
    setNeedsLayout();
}

void FilesView::setWay(FilesWay way) {
    if (way == way_) {
        return;
    }
    endRenaming(true);
    way_ = way;
    const bool isStrip = way == FilesWay::Gallery;
    layout_->setScrollDirection(
        isStrip ? CollectionViewScrollDirection::Horizontal : CollectionViewScrollDirection::Vertical
    );
    grid_->setAlwaysBounceVertical(!isStrip);
    grid_->setAlwaysBounceHorizontal(isStrip);
    setNeedsLayout();
    layoutIfNeeded();
    grid_->reloadData();
    grid_->setContentOffset({0, -grid_->adjustedContentInset().top_}, false);
    grid_->layoutIfNeeded();
    showSelection();
    showLead(false);
}

void FilesView::showLead(bool isAnimated) {
    if (const auto index = indexOf(lead_)) {
        grid_->scrollToItemAtIndexPath(
            IndexPath::forItem(*index, 0),
            way_ == FilesWay::Gallery ? CollectionViewScrollPosition::CenteredHorizontally
                                      : CollectionViewScrollPosition::CenteredVertically,
            isAnimated
        );
    }
}

void FilesView::setActive(bool isActive) {
    if (std::exchange(isActive_, isActive) != isActive) {
        for (const auto &cell : grid_->visibleCells()) {
            cell->setNeedsUpdateConfiguration();
        }
    }
}

void FilesView::focus() {
    if (selected_.empty() && !entries_.empty()) {
        press(0, false, false);
    } else {
        focusLead();
    }
}

void FilesView::setTarget(const std::string &uri) {
    if (uri == target_) {
        return;
    }
    target_ = uri;
    for (const auto &cell : grid_->visibleCells()) {
        cell->setNeedsUpdateConfiguration();
    }
}

void FilesView::updateLooks() {
    for (const auto &cell : grid_->visibleCells()) {
        std::static_pointer_cast<Cell>(cell)->showLook();
    }
}

void FilesView::press(std::optional<size_t> index, bool isAdded, bool isRange) {
    if (!index || *index >= entries_.size()) {
        return;
    }
    if (isRange) {
        extendTo(*index);
        return;
    }
    const std::string &uri = entries_[*index].uri;
    auto selected = isAdded ? selected_ : std::set<std::string>();
    if (!selected.erase(uri)) {
        selected.insert(uri);
    }
    lead_ = anchor_ = uri;
    setSelected(std::move(selected));
    focusLead();
}

void FilesView::extendTo(size_t index) {
    const size_t from = indexOf(anchor_).value_or(0);
    std::set<std::string> selected;
    for (size_t each = std::min(from, index); each <= std::max(from, index); ++each) {
        selected.insert(entries_[each].uri);
    }
    anchor_ = entries_[from].uri;
    lead_ = entries_[index].uri;
    setSelected(std::move(selected));
    focusLead();
}

void FilesView::select(const std::vector<std::string> &uris) {
    std::set<std::string> selected;
    std::ranges::copy_if(uris, std::inserter(selected, selected.end()), [this](const std::string &uri) {
        return indexOf(uri).has_value();
    });
    lead_ = anchor_ = selected.empty() ? "" : *selected.begin();
    setSelected(std::move(selected));
    focusLead();
}

void FilesView::setSelected(std::set<std::string> uris) {
    if (uris != selected_) {
        selected_ = std::move(uris);
        showSelection();
        handlers_.select();
    }
}

void FilesView::showSelection() {
    const auto shown = grid_->indexPathsForSelectedItems();
    std::set<size_t> before;
    for (const IndexPath &place : shown) {
        before.insert(place.item);
    }
    for (size_t index = 0; index < entries_.size(); ++index) {
        const bool isSelected = selected_.contains(entries_[index].uri);
        if (isSelected == before.contains(index)) {
            continue;
        }
        const auto place = IndexPath::forItem(index, 0);
        if (isSelected) {
            grid_->selectItemAtIndexPath(place, false, CollectionViewScrollPosition::None);
        } else {
            grid_->deselectItemAtIndexPath(place, false);
        }
    }
}

void FilesView::focusLead() {
    // One that has the keyboard is selected, so not the one that was just let go of.
    if (const auto index = selected_.contains(lead_) ? indexOf(lead_) : std::nullopt) {
        grid_->focusItemAtIndexPath(IndexPath::forItem(*index, 0));
    }
}

void FilesView::find(const std::string &letters) {
    const double now = secondsNow();
    typed_ = now - typedAt_ > typingPause ? letters : typed_ + letters;
    typedAt_ = now;
    g_autofree char *wanted = g_utf8_casefold(typed_.c_str(), -1);
    const auto found = std::ranges::find_if(entries_, [&](const FileEntry &entry) {
        g_autofree char *name = g_utf8_casefold(entry.name.c_str(), -1);
        return g_str_has_prefix(name, wanted);
    });
    if (found != entries_.end() && !(selected_.size() == 1 && selected_.contains(found->uri))) {
        press(static_cast<size_t>(found - entries_.begin()), false, false);
    }
}

bool FilesView::handleKeyEvent(const KeyEvent &event) {
    if (!event.pressed) {
        return false;
    }
    if (field_) {
        if (event.key == Key::Escape) {
            endRenaming(false);
            return true;
        }
        return false;
    }
    if ((event.modifiers & (ControlModifier | Option | Command)) != 0) {
        return false;
    }
    if (event.key == Key::Return) {
        if (handlers_.enter()) {
            return true;
        }
        beginRenaming();
        return true;
    }
    if (event.key == Key::Escape && handlers_.leave()) {
        return true;
    }
    if (event.key == Key::Escape && !selected_.empty()) {
        setSelected({});
        return true;
    }
    if (way_ == FilesWay::Columns && (event.key == Key::Left || event.key == Key::Right)) {
        handlers_.across(event.key == Key::Left ? -1 : 1);
        return true;
    }
    const ptrdiff_t across = isRow() ? 0 : 1;
    const double room = bounds().size.width - tileMargin;
    const ptrdiff_t along = isRow() ? 1
                            : way_ == FilesWay::Gallery
                                ? 0
                                : std::max(1L, static_cast<long>(room / layout_->itemSize().width));
    const auto last = static_cast<ptrdiff_t>(entries_.size()) - 1;
    ptrdiff_t step = 0;
    switch (event.key) {
        case Key::Left:
            step = -across;
            break;
        case Key::Right:
            step = across;
            break;
        case Key::Up:
            step = -along;
            break;
        case Key::Down:
            step = along;
            break;
        case Key::Home:
            step = -last;
            break;
        case Key::End:
            step = last;
            break;
        case Key::Space:
            if (!typed_.empty() && secondsNow() - typedAt_ <= typingPause) {
                // Within a name.
                find(" ");
            } else {
                handlers_.peek();
            }
            return true;
        default:
            if (event.key != Key::Unknown || event.characters.empty() ||
                static_cast<unsigned char>(event.characters.front()) < ' ') {
                return false;
            }
            find(event.characters);
            return true;
    }
    if (last < 0) {
        return true;
    }
    const auto lead = selected_.empty() ? std::nullopt : indexOf(lead_);
    const bool isBack = event.key == Key::Up || event.key == Key::Left || event.key == Key::End;
    const ptrdiff_t from = lead ? static_cast<ptrdiff_t>(*lead) : isBack ? last : 0;
    const ptrdiff_t next = lead ? std::clamp<ptrdiff_t>(from + step, 0, last) : from;
    // There is nothing above the first line, nor below the last one.
    const bool isAlong = event.key == Key::Up || event.key == Key::Down;
    const bool isOut =
        isAlong && along > 0 && (from + step < 0 || (from + step > last && from / along == last / along));
    if (!lead || (next != from && !isOut)) {
        press(static_cast<size_t>(next), false, lead && (event.modifiers & Shift) != 0);
        if (way_ == FilesWay::Gallery) {
            showLead(true);
        }
    }
    return true;
}

void FilesView::beginRenaming() {
    const auto files = selected();
    if (files.size() != 1 || !files.front().canRename || way_ == FilesWay::Gallery) {
        return;
    }
    endRenaming(true);
    focusLead();
    const std::string name = files.front().name;
    renamed_ = files.front().uri;
    field_ = std::make_shared<TextField>();
    field_->setBorderStyle(TextFieldBorderStyle::None);
    field_->setFont(Font::systemFont(isRow() ? 13 : 12));
    field_->setTextAlignment(isRow() ? TextAlignment::Left : TextAlignment::Center);
    field_->setText(name);
    field_->setBackgroundColor(Color::systemBackground());
    field_->layer()->setCornerRadius(nameRadius);
    field_->setAccessibilityLabel(tr("Name"));
    field_->addAction([this](const auto &) { endRenaming(true); }, ControlEvent::EditingDidEndOnExit);
    // Also once another field takes the keys.
    field_->addAction([this](const auto &) { endRenaming(true); }, ControlEvent::EditingDidEnd);
    grid_->addSubview(field_);
    placeField();
    field_->becomeFirstResponder();
    // What it is stays, unless the user wants to change that too.
    const size_t dot = name.rfind('.');
    const bool hasEnding = !files.front().isFolder && dot != std::string::npos && dot > 0;
    field_->setSelectedTextRange({0, hasEnding ? dot : name.size()});
}

void FilesView::placeField() {
    const auto index = field_ ? indexOf(renamed_) : std::nullopt;
    const auto cell = index ? std::static_pointer_cast<Cell>(this->cell(*index)) : nullptr;
    if (cell) {
        cell->layoutIfNeeded();
        cell->setNameHidden(true);
        const Rect name = cell->nameFrame();
        field_->setFrame(
            {cell->frame().origin.x + name.origin.x,
             cell->frame().origin.y + name.origin.y,
             name.size.width,
             name.size.height}
        );
    }
}

void FilesView::endRenaming(bool isKept) {
    const auto field = std::exchange(field_, nullptr);
    if (!field) {
        return;
    }
    const std::string name(field->text());
    const auto index = indexOf(renamed_);
    // Another field may have taken the keys.
    const bool hadKeys = field->isFirstResponder();
    field->resignFirstResponder();
    field->removeFromSuperview();
    if (index) {
        if (const auto cell = std::static_pointer_cast<Cell>(this->cell(*index))) {
            cell->setNameHidden(false);
        }
        if (hadKeys) {
            focusLead();
        }
        const FileEntry entry = entries_[*index];
        if (isKept && !name.empty() && name != entry.name) {
            handlers_.rename(entry, name);
        }
    }
}

// Those of a list go on to the end of the window.
void FilesView::placeStripes() {
    stripes_->setHidden(way_ != FilesWay::List);
    if (stripes_->isHidden()) {
        return;
    }
    const auto size = grid_->bounds().size;
    const double height = rowHeight(way_);
    size_t used = 0;
    for (size_t row = entries_.size() | 1; rowTop + static_cast<double>(row) * height < size.height;
         row += 2) {
        if (used == stripes_->subviews().size()) {
            const auto stripe = std::make_shared<View>();
            stripe->setBackgroundColor(windowStripe());
            stripe->layer()->setCornerRadius(rowRadius);
            stripes_->addSubview(stripe);
        }
        stripes_->subviews()[used++]->setFrame(
            {rowInset,
             rowTop + static_cast<double>(row) * height,
             std::max(0.0, size.width - 2 * rowInset),
             height}
        );
    }
    while (stripes_->subviews().size() > used) {
        stripes_->subviews().back()->removeFromSuperview();
    }
    stripes_->setFrame({0, 0, size.width, size.height});
}

void FilesView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const bool hasTitles = way_ == FilesWay::List;
    const auto frames = columnFrames(size.width, headerHeight, way_);
    const double start = rowMargin(way_) + rowIcon + rowGap + columnStart;
    for (size_t index = 0; index < titles_.size(); ++index) {
        const Title &title = titles_[index];
        // Two points before what is under it.
        const Rect frame = index ? Rect{frames[index - 1].origin.x - 2,
                                        0,
                                        frames[index - 1].size.width ? frames[index - 1].size.width + 6 : 0,
                                        headerHeight}
                                 : Rect{start, 0, std::max(0.0, nameEnd(size.width, way_) - start), headerHeight};
        title.control->setHidden(!hasTitles || frame.size.width <= 0);
        title.control->setFrame(frame);
        title.label->setFrame({0, 0, std::ceil(title.label->sizeThatFits({}).width), headerHeight});
        title.arrow->setFrame({frame.size.width - 10, 0, 10, headerHeight});
        // At its end.
        const double end = index + 1 < titles_.size() && frames[index].size.width > 0
                               ? frames[index].origin.x - columnStart
                               : size.width - rowInset;
        title.line->setHidden(title.control->isHidden());
        title.line->setFrame({end - 0.5, (headerHeight - columnLine) / 2, 1, columnLine});
    }
    const double hairline = 1 / std::max(1.0, traitCollection().displayScale);
    line_->setHidden(!hasTitles);
    line_->setFrame({0, headerHeight - 2 * hairline, size.width, 2 * hairline});
    if (isRow()) {
        layout_->setItemSize({std::max(1.0, size.width), rowHeight(way_)});
        layout_->setMinimumLineSpacing(0);
        layout_->setSectionInset({rowTop, 0, 10, 0});
    } else if (way_ == FilesWay::Gallery) {
        layout_->setItemSize({stripTile, std::max(1.0, size.height)});
        layout_->setMinimumLineSpacing(0);
        layout_->setSectionInset({0, stripMargin, 0, stripMargin});
    } else {
        // As many as fit, from the left. The rest of the room stays at the right.
        const double room = std::max(tileWidth, size.width - tileMargin);
        layout_->setItemSize({tileWidth, tileHeight});
        layout_->setMinimumLineSpacing(0);
        layout_->setSectionInset({tileTop, tileMargin, tileMargin, std::fmod(room, tileWidth)});
    }
    const double begin = hasTitles ? headerHeight : 0;
    grid_->setFrame({0, begin, size.width, std::max(0.0, size.height - begin)});
    placeStripes();
    placeField();
}

} // namespace dewmorph
