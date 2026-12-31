//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Storage/StorageViews.h"
#include "Appearance/Accent.h"
#include "Files/FilesParts.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Charts/Chart.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/ContextMenuConfiguration/ContextMenuConfiguration.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BackgroundConfiguration/BackgroundConfiguration.h"
#include "Morphglass/Views/ContentConfiguration/HostingConfiguration.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TableView/TableView.h"
#include "Morphglass/Views/TableView/TableViewCell.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <glib.h>
#include <numbers>
#include <set>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;
using lightmorph::Rect;
using lightmorph::Size;
using Kind = StorageItem::Kind;

constexpr size_t colorCount = 8;
// Of the whole, to have a color and a place in the ring.
constexpr double leastSlice = 0.01;
// Of the whole too, for what is around it.
constexpr double leastPart = 0.012;

// Parts of the radius: the middle, the ring, and what is around it.
constexpr double hub = 0.5;
constexpr double ringEnd = 0.76;
constexpr double outerStart = 0.775;
constexpr double inset = 1.2;
constexpr double sliceCorner = 4;
constexpr double paler = 0.28;
constexpr double noteHeight = 34;

constexpr double rowHeight = 34;
constexpr double rowInset = 10;
constexpr double rowMargin = 24;
constexpr double rowRadius = 8;
constexpr double rowGap = 1;
constexpr double dotSide = 9;
constexpr double arrowSide = 24;
constexpr double gap = 10;
constexpr const char *cellName = "row";

// Of one lightness and one strength in OKLCH, for no folder to look more important than another: .74 and .125
// in the dark, and .64 and .15 in the light.
Color colorOf(std::optional<size_t> color) {
    struct Look {
        uint32_t dark;
        uint32_t light;
    };

    constexpr std::array<Look, colorCount> looks{
        {{0x75ADF8, 0x498DE5},
         {0x0DC1D0, 0x00A4B7},
         {0x62C288, 0x1EA662},
         {0xCCA641, 0xB28500},
         {0xEA9162, 0xD36B2D},
         {0xED889C, 0xD5607B},
         {0xD08FDA, 0xB66AC2},
         {0xAA9DF4, 0x8C79E0}}
    };
    if (!color) {
        return Color::systemGray3();
    }
    return Color::dynamic([look = looks[*color]](const TraitCollection &traits) {
        const uint32_t value = traits.userInterfaceStyle == UserInterfaceStyle::Dark ? look.dark : look.light;
        const auto part = [&](int shift) { return static_cast<float>(value >> shift & 0xFF) / 255; };
        return Color(part(16), part(8), part(0));
    });
}

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, const Color &color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    return label;
}

std::shared_ptr<Chart> makeChart() {
    auto chart = Chart::create();
    chart->setXAxis(std::vector<AxisMarks>{});
    chart->setYAxis(std::vector<AxisMarks>{});
    chart->setLegend({.isHidden = true});
    chart->setUserInteractionEnabled(false);
    return chart;
}

bool isLarge(const StorageItem &item, const StorageItem &folder) {
    return item.kind != Kind::Rest &&
           static_cast<double>(item.size) >= leastSlice * static_cast<double>(folder.size) && item.size > 0;
}

} // namespace

StorageColors storageColors(const StorageItem &folder, const StorageColors &before) {
    std::vector<std::string> names;
    // They come from the largest.
    for (const StorageItem &child : folder.children) {
        if (names.size() < colorCount && isLarge(child, folder)) {
            names.push_back(child.name);
        }
    }
    StorageColors colors;
    std::set<size_t> taken;
    for (const std::string &name : names) {
        if (const auto known = before.find(name); known != before.end()) {
            colors.insert(*known);
            taken.insert(known->second);
        }
    }
    size_t next = 0;
    for (const std::string &name : names) {
        if (colors.contains(name)) {
            continue;
        }
        while (taken.contains(next)) {
            ++next;
        }
        colors[name] = next++;
    }
    return colors;
}

std::string storageTitle(const StorageItem &item) {
    if (item.kind == Kind::Rest) {
        return tr("Smaller files");
    }
    g_autofree char *title = g_filename_display_name(item.name.c_str());
    return title;
}

// MARK: - StorageRing

namespace {

// Those of both are in the same order: if not, they would go over each other on their way.
bool isInOrder(const std::vector<StorageRing::Slice> &before, const std::vector<StorageRing::Slice> &now) {
    const auto common = [](const auto &of, const auto &with) {
        std::vector<std::string> names;
        for (const auto &slice : of) {
            if (std::ranges::find(with, slice.name, &StorageRing::Slice::name) != with.end()) {
                names.push_back(slice.name);
            }
        }
        return names;
    };
    return common(before, now) == common(now, before);
}

} // namespace

std::vector<StorageRing::Slice> StorageRing::slices(const StorageItem &folder, const StorageColors &colors) {
    std::vector<Slice> all;
    Slice rest;
    const double least = leastPart * static_cast<double>(folder.size);
    for (const StorageItem &child : folder.children) {
        const auto color = colors.find(child.name);
        if (child.kind == Kind::Rest || color == colors.end()) {
            rest.size += child.size;
            continue;
        }
        Slice slice{child.name, color->second, child.size};
        uint64_t left = child.size;
        for (const StorageItem &part : child.children) {
            if (part.kind != Kind::Rest && static_cast<double>(part.size) >= least) {
                slice.parts.push_back(part.size);
                left -= std::min(left, part.size);
            }
        }
        // What is left is not a sliver of its own, and a file has nothing in it.
        if (child.kind == Kind::Folder && (slice.parts.empty() || static_cast<double>(left) >= least)) {
            slice.parts.push_back(left);
        } else if (!slice.parts.empty()) {
            slice.parts.back() += left;
        }
        all.push_back(std::move(slice));
    }
    if (rest.size > 0) {
        all.push_back(std::move(rest));
    }
    return all;
}

std::shared_ptr<StorageRing> StorageRing::create(Handlers handlers) {
    std::shared_ptr<StorageRing> ring(new StorageRing);
    ring->handlers_ = std::move(handlers);
    ring->inner_ = makeChart();
    ring->outer_ = makeChart();
    ring->size_ = makeLabel(26, FontWeight::Semibold, Color::label());
    ring->name_ = makeLabel(13, FontWeight::Regular, Color::secondaryLabel());
    ring->name_->setLineBreakMode(LineBreakMode::TruncatingMiddle);
    ring->note_ = makeLabel(12, FontWeight::Regular, Color::secondaryLabel());
    for (const auto &label : {ring->size_, ring->name_, ring->note_}) {
        label->setTextAlignment(TextAlignment::Center);
    }
    for (const auto &view : std::initializer_list<std::shared_ptr<View>>{
             ring->inner_, ring->outer_, ring->size_, ring->name_, ring->note_
         }) {
        ring->addSubview(view);
    }
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(ring, &StorageRing::hover);
    ring->addGestureRecognizer(hover);
    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(ring, &StorageRing::tap);
    ring->addGestureRecognizer(tap);
    return ring;
}

void StorageRing::show(const StorageItem &folder, const StorageColors &colors, bool isOther) {
    auto now = slices(folder, colors);
    if (!isOther && now == slices_) {
        return;
    }
    const bool isSteady = isInOrder(slices_, now);
    slices_ = std::move(now);
    pointed_.clear();
    if (isOther) {
        highlighted_.clear();
    }
    draw(!isOther && isSteady);
    if (!isOther || traitCollection().accessibilityReduceMotion) {
        return;
    }
    const std::array charts{inner_, outer_};
    View::performWithoutAnimation([&] {
        for (const auto &chart : charts) {
            chart->setAlpha(0);
            chart->setTransform(lightmorph::Transform3D::scale(0.94, 0.94, 1));
        }
    });
    View::animateSpring(0.4, 0, 0, 0, {}, [&] {
        for (const auto &chart : charts) {
            chart->setAlpha(1);
            chart->setTransform(lightmorph::Transform3D::identity);
        }
    });
}

void StorageRing::setHighlighted(const std::string &name) {
    const bool isThere = std::ranges::find(slices_, name, &Slice::name) != slices_.end();
    if (std::string next = isThere ? name : ""; next != highlighted_) {
        highlighted_ = std::move(next);
        draw(true);
    }
}

void StorageRing::setText(const std::string &size, const std::string &name, const std::string &note) {
    size_->setText(size);
    name_->setText(name);
    note_->setText(note);
}

const std::string &StorageRing::size() const {
    return size_->text();
}

void StorageRing::draw(bool isAnimated) {
    std::vector<ChartMark> ring;
    std::vector<ChartMark> around;
    for (const Slice &slice : slices_) {
        const double strength = highlighted_.empty() || slice.name == highlighted_ ? 1 : paler;
        const ChartMark mark{
            .kind = ChartMarkKind::Sector,
            .angle = {tr("Size"), static_cast<double>(slice.size)},
            .innerRadius = MarkDimension::ratio(hub),
            .outerRadius = MarkDimension::ratio(ringEnd),
            .angularInset = slices_.size() > 1 ? inset : 0,
            .foregroundStyle = colorOf(slice.color),
            .cornerRadius = sliceCorner,
            .opacity = strength,
            .identifier = slice.name
        };
        ring.push_back(mark);
        ChartMark part = mark;
        part.innerRadius = MarkDimension::ratio(outerStart);
        part.outerRadius = MarkDimension::ratio(1);
        if (slice.parts.empty()) {
            // Nothing is around it, but the next ones are where they should be.
            part.opacity = 0;
            around.push_back(part);
        }
        for (size_t index = 0; index < slice.parts.size(); ++index) {
            part.angle = {tr("Size"), static_cast<double>(slice.parts[index])};
            part.angularInset = inset;
            part.opacity = strength * (index % 2 ? 0.42 : 0.58);
            part.identifier = slice.name + "/" + std::to_string(index);
            around.push_back(part);
        }
    }
    const auto apply = [&] {
        inner_->setMarks(std::move(ring));
        outer_->setMarks(std::move(around));
    };
    if (isAnimated && !traitCollection().accessibilityReduceMotion) {
        View::animate(0.22, apply);
    } else {
        View::performWithoutAnimation(apply);
    }
}

Rect StorageRing::circle() const {
    const auto size = bounds().size;
    const double side = std::max(0.0, std::min(size.width, size.height - noteHeight));
    return {(size.width - side) / 2, (size.height - noteHeight - side) / 2, side, side};
}

void StorageRing::layoutSubviews() {
    View::layoutSubviews();
    const Rect frame = circle();
    // Not the frame, which is that of a smaller one while it comes.
    for (const auto &chart : {inner_, outer_}) {
        chart->setBounds({0, 0, frame.size.width, frame.size.height});
        chart->setCenter({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
    }
    const double middle = frame.origin.y + frame.size.height / 2;
    const double width = frame.size.width * hub * 0.84;
    const double left = (bounds().size.width - width) / 2;
    size_->setFrame({left, middle - 26, width, 32});
    name_->setFrame({left, middle + 8, width, 18});
    note_->setFrame({0, frame.origin.y + frame.size.height + 14, bounds().size.width, 18});
}

bool StorageRing::isMiddle(Point point) const {
    const Rect frame = circle();
    const double radius = frame.size.width / 2;
    return std::hypot(point.x - frame.origin.x - radius, point.y - frame.origin.y - radius) < radius * hub;
}

std::string StorageRing::sliceAt(Point point) const {
    const Rect frame = circle();
    const double radius = frame.size.width / 2;
    const double x = point.x - frame.origin.x - radius;
    const double y = point.y - frame.origin.y - radius;
    if (isMiddle(point) || std::hypot(x, y) > radius) {
        return "";
    }
    // Clockwise from the top.
    const double turn = std::atan2(x, -y) / (2 * std::numbers::pi);
    double total = 0;
    for (const Slice &slice : slices_) {
        total += static_cast<double>(slice.size);
    }
    double left = (turn < 0 ? turn + 1 : turn) * total;
    for (const Slice &slice : slices_) {
        left -= static_cast<double>(slice.size);
        if (left < 0) {
            return slice.name;
        }
    }
    return "";
}

void StorageRing::hover(HoverGestureRecognizer &gesture) {
    const bool isOver = gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
    const auto point = isOver ? gesture.locationInView(shared_from_this()) : std::nullopt;
    if (std::string name = point ? sliceAt(*point) : ""; name != pointed_) {
        pointed_ = std::move(name);
        handlers_.point(pointed_);
    }
}

void StorageRing::tap(TapGestureRecognizer &gesture) {
    const auto point = gesture.locationInView(shared_from_this());
    if (gesture.state() != GestureState::Ended || !point) {
        return;
    }
    if (isMiddle(*point)) {
        handlers_.leave();
    } else if (const std::string name = sliceAt(*point); !name.empty()) {
        handlers_.press(name);
    }
}

// MARK: - StorageList

class StorageList::Row final : public View {
    public:
    explicit Row(StorageList &list) : list_(list) {}

    void install() {
        dot_ = std::make_shared<View>();
        dot_->layer()->setCornerRadius(dotSide / 2);
        addSubview(dot_);
        name_ = makeLabel(13, FontWeight::Regular, Color::label());
        name_->setLineBreakMode(LineBreakMode::TruncatingMiddle);
        addSubview(name_);
        size_ = makeLabel(12, FontWeight::Regular, Color::secondaryLabel());
        size_->setTextAlignment(TextAlignment::Right);
        addSubview(size_);
        arrow_ = std::make_shared<Control>();
        arrowImage_ = makeSymbol("chevron.forward", 10, Color::tertiaryLabel());
        arrow_->addSubview(arrowImage_);
        arrow_->addAction(
            [this](const auto &) { list_.handlers_.open(std::string(opens_)); }, ControlEvent::TouchUpInside
        );
        addSubview(arrow_);
    }

    void show(const Line &line) {
        opens_ = line.name;
        name_->setText(line.title);
        name_->setTextColor(line.kind == Kind::Rest ? Color::secondaryLabel() : Color::label());
        size_->setText(line.size);
        dot_->setBackgroundColor(colorOf(line.color));
        arrow_->setHidden(line.kind != Kind::Folder);
        arrow_->setAccessibilityLabel(tr("Open ") + line.title);
        setNeedsLayout();
    }

    Size sizeThatFits(Size size) const override {
        return {size.width, rowHeight};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        dot_->setFrame({rowMargin, (size.height - dotSide) / 2, dotSide, dotSide});
        const double end = size.width - rowInset - arrowSide - 4;
        arrow_->setFrame({end + 2, 0, arrowSide, size.height});
        arrowImage_->setFrame(arrow_->bounds());
        const double width = std::ceil(size_->sizeThatFits({}).width);
        size_->setFrame({end - width, 0, width, size.height});
        const double name = rowMargin + dotSide + gap;
        name_->setFrame({name, 0, std::max(0.0, end - width - gap - name), size.height});
    }

    private:
    StorageList &list_;
    std::string opens_;
    std::shared_ptr<View> dot_;
    std::shared_ptr<Label> name_;
    std::shared_ptr<Label> size_;
    std::shared_ptr<Control> arrow_;
    std::shared_ptr<ImageView> arrowImage_;
};

class StorageList::Cell final : public TableViewCell {
    public:
    std::shared_ptr<Row> row;

    void setPointed(bool isPointed) {
        if (std::exchange(isPointed_, isPointed) != isPointed) {
            setNeedsUpdateConfiguration();
        }
    }

    // What is selected shows where the keyboard is.
    std::optional<FocusEffect> focusEffect() const override {
        return isSelected() ? std::nullopt : TableViewCell::focusEffect();
    }

    protected:
    void updateConfiguration(const CellConfigurationState &state) override {
        TableViewCell::updateConfiguration(state);
        auto background = BackgroundConfiguration::clear();
        background.cornerRadius = rowRadius;
        background.backgroundInsets = {rowGap, rowInset, rowGap, rowInset};
        background.backgroundColor = state.isSelected ? accentColor().withAlphaComponent(0.3)
                                     : isPointed_ || state.isHighlighted ? Color::quaternarySystemFill()
                                                                         : Color::clear();
        setBackgroundConfiguration(background);
    }

    private:
    bool isPointed_ = false;
};

// The arrows select, and those to the sides go in and out of a folder, as in the columns of a Mac.
class StorageList::List final : public TableView {
    public:
    explicit List(StorageList &list) : list_(list) {}

    bool handleKeyEvent(const KeyEvent &event) override {
        const bool isAlong = event.key == Key::Up || event.key == Key::Down;
        const auto place = list_.indexOf(list_.selected_);
        if (!event.pressed) {
            return TableView::handleKeyEvent(event);
        }
        if (event.key == Key::Left) {
            list_.handlers_.leave();
            return true;
        }
        if (event.key == Key::Return || event.key == Key::Right) {
            list_.handlers_.open(std::string(list_.selected_));
            return true;
        }
        if (!isAlong || list_.rows_.empty()) {
            return TableView::handleKeyEvent(event);
        }
        // The first one, when none is.
        const size_t next = !place                   ? 0
                            : event.key == Key::Down ? std::min(list_.rows_.size() - 1, *place + 1)
                                                     : std::max<size_t>(1, *place) - 1;
        list_.select(std::string(list_.rows_[next].name));
        return true;
    }

    void touchesBegan(const Touches &touches, const Event &event) override {
        opens_ = !touches.empty() && touches.front()->tapCount() > 1;
        TableView::touchesBegan(touches, event);
    }

    void touchesEnded(const Touches &touches, const Event &event) override {
        const auto lifetime = shared_from_this();
        TableView::touchesEnded(touches, event);
        if (std::exchange(opens_, false)) {
            list_.handlers_.open(std::string(list_.selected_));
        }
    }

    void hover(HoverGestureRecognizer &gesture) {
        const bool isOver =
            gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
        const auto point = isOver ? gesture.locationInView(shared_from_this()) : std::nullopt;
        const auto place = point ? indexPathForRowAtPoint(*point) : std::nullopt;
        const std::string name = place ? list_.rows_[place->item].name : "";
        if (name != over_) {
            over_ = name;
            list_.handlers_.point(name);
        }
    }

    private:
    StorageList &list_;
    std::string over_;
    bool opens_ = false;
};

class StorageList::Content final : public TableViewDataSource, public TableViewDelegate {
    public:
    explicit Content(StorageList &list) : list_(list) {}

    size_t numberOfRowsInSection(TableView &, size_t) override {
        return list_.rows_.size();
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        const auto cell = std::static_pointer_cast<Cell>(table.dequeueReusableCell(cellName, indexPath));
        if (!cell->row) {
            cell->row = std::make_shared<Row>(list_);
            cell->row->install();
            const auto hosting = std::make_shared<HostingConfiguration>(cell->row);
            hosting->ignoresMargins = true;
            hosting->minimumHeight = rowHeight;
            cell->setContentConfiguration(hosting);
        }
        show(*cell, list_.rows_[indexPath.item]);
        return cell;
    }

    void show(Cell &cell, const Line &line) const {
        cell.row->show(line);
        cell.setPointed(!line.name.empty() && line.name == list_.pointed_);
        cell.setAccessibilityLabel(line.title);
        cell.setAccessibilityValue(line.size);
    }

    void didSelectRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        list_.select(std::string(list_.rows_[indexPath.item].name));
        // For the arrows to go on from there.
        list_.focus(indexPath.item);
    }

    bool implementsContextMenuConfiguration() const override {
        return true;
    }

    std::shared_ptr<ContextMenuConfiguration>
    contextMenuConfigurationForRowAtIndexPath(TableView &, const IndexPath &indexPath, Point) override {
        const Line line = list_.rows_[indexPath.item];
        if (line.kind == Kind::Rest) {
            return nullptr;
        }
        list_.select(line.name);
        return ContextMenuConfiguration::create(line.name, [this, line](const auto &) {
            std::vector<std::shared_ptr<MenuElement>> all;
            if (line.kind == Kind::Folder) {
                all.push_back(Action::create(tr("Open"), [this, line](Action &) {
                    list_.handlers_.open(line.name);
                }));
            }
            all.push_back(Action::create(tr("Show in Files"), [this, line](Action &) {
                list_.handlers_.showInFolder(line.name);
            }));
            if (list_.handlers_.canTrash(line.name)) {
                const auto trash =
                    Action::create(tr("Move to Trash"), [this](Action &) { list_.handlers_.trash(); });
                trash->setAttributes(MenuElementAttributes::Destructive);
                all.push_back(trash);
            }
            return Menu::create(std::move(all));
        });
    }

    private:
    StorageList &list_;
};

std::shared_ptr<StorageList> StorageList::create(Handlers handlers) {
    std::shared_ptr<StorageList> view(new StorageList);
    view->handlers_ = std::move(handlers);
    view->content_ = std::make_shared<Content>(*view);
    const auto list = std::make_shared<List>(*view);
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(list, &List::hover);
    list->addGestureRecognizer(hover);
    view->list_ = list;
    list->registerCell(cellName, [] { return std::make_shared<Cell>(); });
    list->setRowHeight(rowHeight);
    list->setSeparatorStyle(TableViewCellSeparatorStyle::None);
    // The kit gives its own background to a list that has none, which `clear` is.
    list->setBackgroundColor(Color::white().withAlphaComponent(0));
    list->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    list->setDataSource(view->content_);
    list->setDelegate(view->content_);
    view->addSubview(list);
    return view;
}

std::optional<size_t> StorageList::indexOf(const std::string &name) const {
    const auto found = name.empty() ? rows_.end() : std::ranges::find(rows_, name, &Line::name);
    return found == rows_.end() ? std::nullopt : std::optional(static_cast<size_t>(found - rows_.begin()));
}

void StorageList::show(const std::vector<StorageItem> &items, const StorageColors &colors) {
    const bool isAsLong = items.size() == rows_.size();
    const bool hadFocus = hasFocus();
    rows_.clear();
    for (const StorageItem &item : items) {
        const auto color = colors.find(item.name);
        rows_.push_back(
            {item.name,
             storageTitle(item),
             fileSizeText(item.size),
             item.kind,
             color == colors.end() ? std::nullopt : std::optional(color->second)}
        );
    }
    if (isAsLong) {
        // What the pointer is doing with a row goes on.
        for (const IndexPath &path : list_->indexPathsForVisibleRows()) {
            if (const auto cell = std::static_pointer_cast<Cell>(list_->cellForRowAtIndexPath(path))) {
                content_->show(*cell, rows_[path.item]);
            }
        }
    } else {
        list_->reloadData();
    }
    if (!indexOf(selected_)) {
        selected_.clear();
    }
    showSelection();
    // The keyboard stays in the list, whose rows are others.
    if (hadFocus) {
        takeKeyboard();
    }
}

bool StorageList::hasFocus() const {
    const auto focused = window() ? window()->focusSystem().focusedView() : nullptr;
    return focused && focused->isDescendantOfView(list_);
}

void StorageList::takeKeyboard() {
    if (!rows_.empty()) {
        focus(indexOf(selected_).value_or(0));
    }
}

void StorageList::focus(size_t row) {
    list_->layoutIfNeeded();
    list_->focusItemAtIndexPath(IndexPath::forItem(row, 0));
}

void StorageList::select(const std::string &name) {
    const auto row = indexOf(name);
    selected_ = row ? name : "";
    showSelection();
    if (row && hasFocus()) {
        focus(*row);
    }
    handlers_.select();
}

void StorageList::showSelection() {
    const auto index = indexOf(selected_);
    const auto place = index ? std::optional(IndexPath::forItem(*index, 0)) : std::nullopt;
    if (list_->indexPathForSelectedRow() != place) {
        list_->selectRowAtIndexPath(place, false, TableViewScrollPosition::None);
    }
}

void StorageList::setPointed(const std::string &name) {
    pointed_ = name;
    for (const IndexPath &path : list_->indexPathsForVisibleRows()) {
        if (const auto cell = std::static_pointer_cast<Cell>(list_->cellForRowAtIndexPath(path))) {
            cell->setPointed(!name.empty() && rows_[path.item].name == name);
        }
    }
}

void StorageList::layoutSubviews() {
    View::layoutSubviews();
    list_->setFrame(bounds());
}

} // namespace dewmorph
