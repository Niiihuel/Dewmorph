//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityViews.h"
#include "Appearance/Accent.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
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

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Rect;
using lightmorph::Size;

// As in the list of the files.
constexpr double headerHeight = 28;
constexpr double rowHeight = 26;
constexpr double rowMargin = 22;
constexpr double rowInset = 10;
constexpr double rowRadius = 6;
// Above and below what is behind a row, for that of the next one not to touch it.
constexpr double rowGap = 1;
constexpr double iconSide = 18;
constexpr double arrowSide = 18;
constexpr double indent = 22;
constexpr double gap = 8;
constexpr double columnGap = 14;
constexpr const char *cellName = "row";

struct Column {
    Resource resource;
    const char *title;
    double width;
};

// After the name, which has the rest.
constexpr std::array columns{
    Column{Resource::Processor, "CPU", 66},
    Column{Resource::Memory, "Memory", 78},
    Column{Resource::Graphics, "GPU", 66},
    Column{Resource::Disk, "Disk", 78},
    Column{Resource::Network, "Network", 78}
};

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, const Color &color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    return label;
}

std::shared_ptr<const Image> symbol(const std::string &name, double size, ImageSymbolWeight weight) {
    return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size, weight));
}

// The places of the columns, from the first to the last. Those that are not there have no width.
std::vector<Rect> columnFrames(double width, double height, const std::vector<Resource> &shown) {
    std::vector<Rect> frames(columns.size());
    double end = width - rowMargin;
    for (size_t index = columns.size(); index-- > 0;) {
        const bool isShown = std::ranges::find(shown, columns[index].resource) != shown.end();
        const double own = isShown ? columns[index].width : 0;
        frames[index] = {end - own, 0, own, height};
        end -= isShown ? own + columnGap : 0;
    }
    return frames;
}

std::string textOf(const ActivityRow &row, Resource resource) {
    switch (resource) {
        case Resource::Processor:
            return percentText(row.processor);
        case Resource::Memory:
            return row.memory ? sizeText(static_cast<double>(row.memory)) : "–";
        case Resource::Graphics:
            return row.graphics > 0 ? percentText(row.graphics) : "–";
        case Resource::Network:
            return row.network > 0 ? sizeText(row.network) + "/s" : "–";
        default:
            return row.disk > 0 ? sizeText(row.disk) + "/s" : "–";
    }
}

} // namespace

class ActivityTable::Row final : public View {
    public:
    explicit Row(ActivityTable &table) : table_(table) {}

    void install() {
        arrow_ = std::make_shared<Control>();
        arrowImage_ = std::make_shared<ImageView>();
        arrowImage_->setContentGravity(lightmorph::ContentGravity::Center);
        arrowImage_->setTintColor(Color::secondaryLabel());
        arrow_->addSubview(arrowImage_);
        arrow_->addAction(
            [this](const auto &) { table_.handlers_.expand(std::string(key_)); }, ControlEvent::TouchUpInside
        );
        addSubview(arrow_);
        icon_ = std::make_shared<ImageView>();
        icon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        icon_->setTintColor(Color::secondaryLabel());
        addSubview(icon_);
        name_ = makeLabel(13, FontWeight::Regular, Color::label());
        addSubview(name_);
        count_ = makeLabel(11, FontWeight::Regular, Color::tertiaryLabel());
        addSubview(count_);
        for (size_t index = 0; index < columns.size(); ++index) {
            values_.push_back(makeLabel(12, FontWeight::Regular, Color::secondaryLabel()));
            values_.back()->setTextAlignment(TextAlignment::Right);
            addSubview(values_.back());
        }
    }

    void show(const ActivityRow &row) {
        key_ = row.key;
        isProgram_ = row.isProgram;
        name_->setText(row.title);
        name_->setTextColor(row.isProgram ? Color::secondaryLabel() : Color::label());
        count_->setText(
            row.isProgram              ? std::to_string(row.processes.front().id)
            : row.processes.size() > 1 ? std::to_string(row.processes.size())
                                       : ""
        );
        icon_->setImage(row.isProgram ? nullptr : table_.handlers_.icon(row));
        arrow_->setHidden(row.isProgram);
        arrow_->setAccessibilityLabel(
            (row.isExpanded ? tr("Hide the programs of ") : tr("Show the programs of ")) + row.title
        );
        arrowImage_->setImage(
            symbol(row.isExpanded ? "chevron.down" : "chevron.forward", 9, ImageSymbolWeight::Semibold)
        );
        for (size_t index = 0; index < columns.size(); ++index) {
            const Resource resource = columns[index].resource;
            const std::string text = textOf(row, resource);
            values_[index]->setText(text);
            values_[index]->setTextColor(
                text == "–"                         ? Color::tertiaryLabel()
                : resource == table_.sort_.resource ? Color::label()
                                                    : Color::secondaryLabel()
            );
        }
        setNeedsLayout();
    }

    Size sizeThatFits(Size size) const override {
        return {size.width, rowHeight};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const auto frames = columnFrames(size.width, size.height, table_.resources_);
        const double start = rowMargin - 4;
        arrow_->setFrame({start, (size.height - arrowSide) / 2, arrowSide, arrowSide});
        arrowImage_->setFrame(arrow_->bounds());
        const double icon = start + arrowSide + 4;
        icon_->setFrame({icon, (size.height - iconSide) / 2, iconSide, iconSide});
        const double name = icon + iconSide + gap + (isProgram_ ? indent - iconSide + 8 : 0);
        const double room = std::max(0.0, frames.front().origin.x - columnGap - name);
        const double count = std::ceil(count_->sizeThatFits({}).width);
        const double text = std::min(room, std::ceil(name_->sizeThatFits({}).width));
        // The name goes first.
        count_->setHidden(text + gap + count > room);
        name_->setFrame({name, 0, text, size.height});
        count_->setFrame({name + text + gap, 0, count, size.height});
        for (size_t index = 0; index < values_.size(); ++index) {
            values_[index]->setFrame(frames[index]);
            values_[index]->setHidden(frames[index].size.width == 0);
        }
    }

    private:
    ActivityTable &table_;
    std::string key_;
    bool isProgram_ = false;
    std::shared_ptr<Control> arrow_;
    std::shared_ptr<ImageView> arrowImage_;
    std::shared_ptr<ImageView> icon_;
    std::shared_ptr<Label> name_;
    // How many programs it has, or the number of the one that it is.
    std::shared_ptr<Label> count_;
    std::vector<std::shared_ptr<Label>> values_;
};

class ActivityTable::Cell final : public TableViewCell {
    public:
    std::shared_ptr<Row> row;

    // It comes and goes softly under the pointer, and at once in a row that takes the place of another.
    void setHovered(bool isHovered, bool isAnimated) {
        isHovered_ = isHovered;
        const auto apply = [this] { plate_->setAlpha(isHovered_ && !isSelected() ? 1 : 0); };
        if (isAnimated) {
            View::animate(isHovered ? 0.08 : 0.18, apply);
        } else {
            View::performWithoutAnimation(apply);
        }
    }

    double hover() const {
        return plate_->alpha();
    }

    void install() {
        plate_ = std::make_shared<View>();
        plate_->setUserInteractionEnabled(false);
        plate_->layer()->setCornerRadius(rowRadius);
        plate_->setBackgroundColor(Color::quaternarySystemFill());
        plate_->setAlpha(0);
        insertSubview(plate_, 0);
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
        background.backgroundColor = state.isSelected      ? accentColor().withAlphaComponent(0.3)
                                     : state.isHighlighted ? Color::tertiarySystemFill()
                                                           : Color::clear();
        setBackgroundConfiguration(background);
        plate_->setAlpha(isHovered_ && !state.isSelected ? 1 : 0);
    }

    void layoutSubviews() override {
        TableViewCell::layoutSubviews();
        const auto size = bounds().size;
        plate_->setFrame({rowInset, rowGap, size.width - 2 * rowInset, size.height - 2 * rowGap});
    }

    private:
    std::shared_ptr<View> plate_;
    bool isHovered_ = false;
};

// The arrows select, as in a Mac, and those to the sides open and close a row.
class ActivityTable::List final : public TableView {
    public:
    explicit List(ActivityTable &table) : table_(table) {}

    bool handleKeyEvent(const KeyEvent &event) override {
        if (event.pressed && event.key == Key::Return && table_.selected()) {
            table_.handlers_.info();
            return true;
        }
        const bool isAcross = event.key == Key::Left || event.key == Key::Right;
        const bool isAlong = event.key == Key::Up || event.key == Key::Down;
        const auto place = indexPathForSelectedRow();
        if (!event.pressed || (!isAcross && !isAlong) || (isAlong && !place)) {
            return TableView::handleKeyEvent(event);
        }
        if (isAcross) {
            const auto *row = table_.selected();
            if (row && !row->isProgram && row->isExpanded == (event.key == Key::Left)) {
                table_.handlers_.expand(std::string(row->key));
            }
            return true;
        }
        const size_t last = table_.rows_.size() - 1;
        const size_t next =
            event.key == Key::Down ? std::min(last, place->item + 1) : std::max<size_t>(1, place->item) - 1;
        table_.select(std::string(table_.rows_[next].key));
        focusItemAtIndexPath(IndexPath::forItem(next, 0));
        return true;
    }

    void hover(HoverGestureRecognizer &gesture) {
        const bool isOver =
            gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
        const auto point = isOver ? gesture.locationInView(shared_from_this()) : std::nullopt;
        const auto place = point ? indexPathForRowAtPoint(*point) : std::nullopt;
        const auto row = place ? std::optional(place->item) : std::nullopt;
        if (row == table_.hovered_) {
            return;
        }
        table_.hovered_ = row;
        for (const IndexPath &path : indexPathsForVisibleRows()) {
            if (const auto cell = std::static_pointer_cast<Cell>(cellForRowAtIndexPath(path))) {
                cell->setHovered(path.item == row, true);
            }
        }
    }

    private:
    ActivityTable &table_;
};

class ActivityTable::Content final : public TableViewDataSource, public TableViewDelegate {
    public:
    explicit Content(ActivityTable &table) : table_(table) {}

    size_t numberOfRowsInSection(TableView &, size_t) override {
        return table_.rows_.size();
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &list, const IndexPath &indexPath) override {
        const auto cell = std::static_pointer_cast<Cell>(list.dequeueReusableCell(cellName, indexPath));
        if (!cell->row) {
            cell->row = std::make_shared<Row>(table_);
            cell->row->install();
            const auto hosting = std::make_shared<HostingConfiguration>(cell->row);
            hosting->ignoresMargins = true;
            hosting->minimumHeight = rowHeight;
            cell->setContentConfiguration(hosting);
        }
        // The pointer stays where it is when the rows are others.
        cell->setHovered(indexPath.item == table_.hovered_, false);
        cell->setNeedsUpdateConfiguration();
        show(*cell, table_.rows_[indexPath.item]);
        return cell;
    }

    static void show(Cell &cell, const ActivityRow &row) {
        cell.row->show(row);
        cell.setAccessibilityLabel(row.title);
        cell.setAccessibilityValue(
            "CPU " + percentText(row.processor) + tr(", memory ") + sizeText(static_cast<double>(row.memory))
        );
    }

    void didSelectRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        table_.selected_ = table_.rows_[indexPath.item].key;
        table_.handlers_.select();
        // For the arrows to go on from there.
        table_.list_->focusItemAtIndexPath(indexPath);
    }

    bool implementsContextMenuConfiguration() const override {
        return true;
    }

    std::shared_ptr<ContextMenuConfiguration> contextMenuConfigurationForRowAtIndexPath(
        TableView &, const IndexPath &indexPath, lightmorph::Point
    ) override {
        const ActivityRow &row = table_.rows_[indexPath.item];
        table_.select(row.key);
        return ContextMenuConfiguration::create(
            row.key, [this, canQuit = table_.handlers_.canQuit(row)](const auto &) {
                const auto info =
                    Action::create(tr("Get Info"), [this](Action &) { table_.handlers_.info(); });
                if (!canQuit) {
                    return Menu::create({info});
                }
                const auto quit =
                    Action::create(tr("Quit"), [this](Action &) { table_.handlers_.quit(false); });
                const auto force =
                    Action::create(tr("Force Quit"), [this](Action &) { table_.handlers_.quit(true); });
                force->setAttributes(MenuElementAttributes::Destructive);
                return Menu::create({info, quit, force});
            }
        );
    }

    private:
    ActivityTable &table_;
};

std::shared_ptr<ActivityTable> ActivityTable::create(Handlers handlers) {
    std::shared_ptr<ActivityTable> table(new ActivityTable);
    table->handlers_ = std::move(handlers);
    table->content_ = std::make_shared<Content>(*table);
    const auto list = std::make_shared<List>(*table);
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(list, &List::hover);
    list->addGestureRecognizer(hover);
    table->list_ = list;
    table->list_->registerCell(cellName, [] {
        const auto cell = std::make_shared<Cell>();
        cell->install();
        return cell;
    });
    table->list_->setRowHeight(rowHeight);
    table->list_->setSeparatorStyle(TableViewCellSeparatorStyle::None);
    // The kit gives its own background to a list that has none, which `clear` is.
    table->list_->setBackgroundColor(Color::white().withAlphaComponent(0));
    table->list_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    table->list_->setDataSource(table->content_);
    table->list_->setDelegate(table->content_);
    table->addSubview(table->list_);
    table->line_ = std::make_shared<View>();
    table->line_->setBackgroundColor(Color::separator());
    table->addSubview(table->line_);
    const auto addTitle = [&](Resource resource, const char *text) {
        Title title{.resource = resource};
        title.control = std::make_shared<Control>();
        title.control->setAccessibilityLabel(std::string(tr("Sort by ")) + text);
        title.label = makeLabel(11, FontWeight::Semibold, Color::secondaryLabel());
        title.label->setText(text);
        title.arrow = std::make_shared<ImageView>();
        title.arrow->setContentGravity(lightmorph::ContentGravity::Center);
        title.arrow->setTintColor(Color::label());
        title.control->addSubview(title.label);
        title.control->addSubview(title.arrow);
        title.control->addAction(
            [self = table.get(), resource](const auto &) { self->handlers_.sort(resource); },
            ControlEvent::TouchUpInside
        );
        table->addSubview(title.control);
        table->titles_.push_back(std::move(title));
    };
    addTitle(Resource::Name, tr("Name"));
    for (const Column &column : columns) {
        addTitle(column.resource, tr(column.title));
    }
    return table;
}

std::shared_ptr<Control> ActivityTable::title(Resource resource) const {
    return std::ranges::find(titles_, resource, &Title::resource)->control;
}

const ActivityRow *ActivityTable::selected() const {
    const auto found = std::ranges::find(rows_, selected_, &ActivityRow::key);
    return found == rows_.end() ? nullptr : &*found;
}

void ActivityTable::setResources(std::vector<Resource> resources) {
    resources_ = std::move(resources);
    setNeedsLayout();
}

void ActivityTable::select(const std::string &key) {
    selected_ = key;
    showSelection();
    handlers_.select();
}

void ActivityTable::setRows(std::vector<ActivityRow> rows, const ActivitySort &sort) {
    const bool isAsLong = rows.size() == rows_.size();
    const auto focused = window() ? window()->focusSystem().focusedView() : nullptr;
    const bool hadFocus = focused && focused->isDescendantOfView(list_);
    rows_ = std::move(rows);
    sort_ = sort;
    for (const Title &title : titles_) {
        const bool isSorted = title.resource == sort.resource;
        title.label->setTextColor(isSorted ? Color::label() : Color::secondaryLabel());
        title.arrow->setImage(
            isSorted ? symbol(sort.isAscending ? "chevron.up" : "chevron.down", 8, ImageSymbolWeight::Bold)
                     : nullptr
        );
    }
    setNeedsLayout();
    if (isAsLong) {
        // What the pointer is doing with a row goes on.
        for (const IndexPath &path : list_->indexPathsForVisibleRows()) {
            if (const auto cell = std::static_pointer_cast<Cell>(list_->cellForRowAtIndexPath(path))) {
                Content::show(*cell, rows_[path.item]);
            }
        }
    } else {
        list_->reloadData();
    }
    if (!selected()) {
        selected_.clear();
    }
    showSelection();
    // It goes with the row, if it is in sight: the list does not scroll by itself.
    if (hadFocus) {
        list_->layoutIfNeeded();
        const auto place = list_->indexPathForSelectedRow();
        const auto visible = list_->indexPathsForVisibleRows();
        if (place && std::ranges::find(visible, *place) != visible.end()) {
            list_->focusItemAtIndexPath(*place);
        }
    }
}

void ActivityTable::showSelection() {
    const auto found = std::ranges::find(rows_, selected_, &ActivityRow::key);
    const auto place = found == rows_.end()
                           ? std::nullopt
                           : std::optional(IndexPath::forItem(static_cast<size_t>(found - rows_.begin()), 0));
    if (list_->indexPathForSelectedRow() != place) {
        list_->selectRowAtIndexPath(place, false, TableViewScrollPosition::None);
    }
}

double ActivityTable::hover(size_t row) const {
    const auto cell =
        std::static_pointer_cast<Cell>(list_->cellForRowAtIndexPath(IndexPath::forItem(row, 0)));
    return cell ? cell->hover() : 0;
}

void ActivityTable::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const auto frames = columnFrames(size.width, headerHeight, resources_);
    for (size_t index = 0; index < titles_.size(); ++index) {
        const Title &title = titles_[index];
        const double start = rowMargin + arrowSide;
        const Rect frame =
            index ? frames[index - 1]
                  : Rect{start, 0, std::max(0.0, frames.front().origin.x - columnGap - start), headerHeight};
        title.control->setFrame(frame);
        title.control->setHidden(frame.size.width == 0);
        const double text = std::ceil(title.label->sizeThatFits({}).width);
        const double arrow = title.arrow->image() ? 12 : 0;
        const double x = index ? frame.size.width - text : 0;
        title.label->setFrame({x, 0, text, headerHeight});
        title.arrow->setFrame({index ? x - arrow - 2 : text + 2, 0, arrow, headerHeight});
    }
    const double hairline = 1 / std::max(1.0, traitCollection().displayScale);
    line_->setFrame({0, headerHeight - hairline, size.width, hairline});
    list_->setFrame({0, headerHeight, size.width, std::max(0.0, size.height - headerHeight)});
}

} // namespace dewmorph
