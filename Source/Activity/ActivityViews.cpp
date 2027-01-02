//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityViews.h"
#include "Appearance/Accent.h"
#include "Language/Language.h"
#include "Files/FilesParts.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/ContextMenuConfiguration/ContextMenuConfiguration.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BackgroundConfiguration/BackgroundConfiguration.h"
#include "Morphglass/Views/ContentConfiguration/HostingConfiguration.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/TableView/TableView.h"
#include "Morphglass/Views/TableView/TableViewCell.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Rect;
using lightmorph::Size;

// Those of the Activity Monitor of a Mac.
constexpr double rowHeight = 24;
constexpr double rowsTop = 5;
constexpr double rowInset = 10;
constexpr double rowRadius = 5;
constexpr double iconStart = 28;
constexpr double iconSide = 16;
constexpr double nameStart = 54;
constexpr double arrowStart = 10;
constexpr double arrowSide = 18;
constexpr double arrowSize = 9;
constexpr double indent = 16;
constexpr double titleStart = 29;
constexpr double wallHeight = 16;
constexpr double leastName = 120;
constexpr double leastColumn = 44;
// Where the pointer takes the line between two columns, and how far an arrow moves it.
constexpr double dividerWidth = 9;
constexpr double dividerStep = 8;
// After the last column.
constexpr double endMargin = 45;
// Of what is in a column, and of its title, which has a sign in the one that the rows are sorted by.
constexpr double valueInset = 10.5;
constexpr double titleInset = 12.5;
constexpr double sortedInset = 26.5;
constexpr double textSize = 11;
constexpr const char *cellName = "row";

struct Column {
    ActivityColumn column;
    const char *title;
    double width;
};

constexpr Column idColumn{ActivityColumn::Id, "PID", 57};
constexpr Column userColumn{ActivityColumn::User, "User", 94};
constexpr Column threadsColumn{ActivityColumn::Threads, "Threads", 77};

std::vector<Column> columnsOf(Resource resource) {
    switch (resource) {
        case Resource::Memory:
            return {{ActivityColumn::Memory, "Memory", 81}, threadsColumn, idColumn, userColumn};
        case Resource::Energy:
            return {
                {ActivityColumn::Energy, "Energy Impact", 117},
                {ActivityColumn::Power, "12 hr Power", 97},
                {ActivityColumn::Nap, "App Nap", 87},
                {ActivityColumn::Awake, "Preventing Sleep", 113},
                userColumn
            };
        case Resource::Disk:
            return {
                {ActivityColumn::Written, "Bytes Written", 109},
                {ActivityColumn::Read, "Bytes Read", 109},
                idColumn,
                userColumn
            };
        case Resource::Network:
            return {
                {ActivityColumn::Sent, "Sent Bytes", 97},
                {ActivityColumn::Received, "Rcvd Bytes", 97},
                idColumn,
                userColumn
            };
        default:
            return {
                {ActivityColumn::Processor, "% CPU", 92},
                {ActivityColumn::ProcessorTime, "CPU Time", 87},
                threadsColumn,
                {ActivityColumn::Graphics, "% GPU", 92},
                {ActivityColumn::GraphicsTime, "GPU Time", 92},
                idColumn,
                userColumn
            };
    }
}

// Those of the rows that are not there, as a list of a Mac has them to its end.
Shape stripesFrom(size_t row) {
    return Shape::custom(
        "stripes",
        [row](Rect rect, const std::vector<double> &) {
            lightmorph::Path path;
            for (size_t each = row | 1;; each += 2) {
                const double top = rowsTop + static_cast<double>(each) * rowHeight;
                if (top >= rect.size.height) {
                    return path;
                }
                path.appendPath(
                    lightmorph::Path::roundedRectangle(
                        {rowInset, top, std::max(0.0, rect.size.width - 2 * rowInset), rowHeight}, rowRadius
                    )
                );
            }
        },
        {static_cast<double>(row)}
    );
}

bool isCentered(ActivityColumn column) {
    return column == ActivityColumn::Nap || column == ActivityColumn::Awake;
}

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, const Color &color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    return label;
}

std::shared_ptr<const Image> symbol(const std::string &name, double size, ImageSymbolWeight weight) {
    return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size, weight));
}

} // namespace

class ActivityTable::Row final : public View {
    public:
    explicit Row(ActivityTable &table) : table_(table) {}

    void install() {
        arrow_ = makeSymbolButton("", "chevron.forward", arrowSize, Color::secondaryLabel(), [this] {
            table_.handlers_.expand(std::string(key_));
        });
        addSubview(arrow_);
        icon_ = std::make_shared<ImageView>();
        icon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        addSubview(icon_);
        name_ = makeLabel(textSize, FontWeight::Regular, Color::label());
        addSubview(name_);
    }

    void show(const ActivityRow &row) {
        key_ = row.key;
        isInside_ = row.isProgram && !row.isFirst && table_.isOfApplications_;
        name_->setText(row.title);
        icon_->setImage(row.isProgram && !row.isFirst ? nullptr : table_.handlers_.icon(row));
        arrow_->setHidden(row.isProgram);
        arrow_->setAccessibilityLabel(
            (row.isExpanded ? tr("Hide the programs of ") : tr("Show the programs of ")) + row.title
        );
        isExpanded_ = row.isExpanded;
        const size_t count = table_.titles_.size() - 1;
        while (values_.size() > count) {
            values_.back()->removeFromSuperview();
            values_.pop_back();
        }
        while (values_.size() < count) {
            values_.push_back(makeLabel(textSize, FontWeight::Regular, Color::label()));
            addSubview(values_.back());
        }
        for (size_t index = 0; index < count; ++index) {
            const ActivityColumn column = table_.titles_[index + 1].column;
            values_[index]->setText(columnText(row, column));
            values_[index]->setTextAlignment(
                column == ActivityColumn::User ? TextAlignment::Left
                : isCentered(column)           ? TextAlignment::Center
                                               : TextAlignment::Right
            );
        }
        paint();
        setNeedsLayout();
    }

    void setSelected(bool isSelected) {
        isSelected_ = isSelected;
        paint();
    }

    Size sizeThatFits(Size size) const override {
        return {size.width, rowHeight};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const auto frames = table_.columnFrames(size.width, size.height);
        arrow_->setFrame({arrowStart, (size.height - arrowSide) / 2, arrowSide, arrowSide});
        icon_->setFrame({iconStart, (size.height - iconSide) / 2, iconSide, iconSide});
        const double name = nameStart + (isInside_ ? indent : 0);
        name_->setFrame({name, 0, std::max(0.0, frames.front().size.width - valueInset - name), size.height});
        for (size_t index = 0; index < values_.size(); ++index) {
            const Rect frame = frames[index + 1];
            values_[index]->setFrame(
                {frame.origin.x + valueInset,
                 0,
                 std::max(0.0, frame.size.width - 2 * valueInset),
                 size.height}
            );
        }
    }

    private:
    void paint() {
        const Color color = isSelected_ ? Color::white() : Color::label();
        name_->setTextColor(color);
        icon_->setTintColor(isSelected_ ? color : Color::secondaryLabel());
        arrow_->setConfiguration(symbolLook(
            isExpanded_ ? "chevron.down" : "chevron.forward",
            arrowSize,
            isSelected_ ? color : Color::secondaryLabel()
        ));
        for (const auto &value : values_) {
            value->setTextColor(color);
        }
    }

    ActivityTable &table_;
    std::string key_;
    bool isInside_ = false;
    bool isSelected_ = false;
    std::shared_ptr<Button> arrow_;
    bool isExpanded_ = false;
    std::shared_ptr<ImageView> icon_;
    std::shared_ptr<Label> name_;
    std::vector<std::shared_ptr<Label>> values_;
};

class ActivityTable::Cell final : public TableViewCell {
    public:
    std::shared_ptr<Row> row;
    bool isStriped = false;

    // What is selected shows where the keyboard is.
    std::optional<FocusEffect> focusEffect() const override {
        return isSelected() ? std::nullopt : TableViewCell::focusEffect();
    }

    protected:
    void updateConfiguration(const CellConfigurationState &state) override {
        TableViewCell::updateConfiguration(state);
        auto background = BackgroundConfiguration::clear();
        background.cornerRadius = rowRadius;
        background.backgroundInsets = {0, rowInset, 0, rowInset};
        background.backgroundColor = state.isSelected ? accentColor()
                                     : isStriped      ? windowStripe()
                                                      : Color::clear();
        setBackgroundConfiguration(background);
        if (row) {
            row->setSelected(state.isSelected);
        }
    }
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

    private:
    ActivityTable &table_;
};

// The line between two columns, which the pointer drags, and the arrows when it has the keyboard.
class ActivityTable::Divider final : public Control {
    public:
    Divider(ActivityTable &table, ActivityColumn column) : table_(table), column_(column) {}

    void install() {
        const auto hover = std::make_shared<HoverGestureRecognizer>();
        hover->addTarget(std::static_pointer_cast<Divider>(shared_from_this()), &Divider::hover);
        addGestureRecognizer(hover);
    }

    bool handleKeyEvent(const KeyEvent &event) override {
        if (!event.pressed || (event.key != Key::Left && event.key != Key::Right)) {
            return Control::handleKeyEvent(event);
        }
        table_.moveStart(
            column_, table_.startOf(column_) + (event.key == Key::Left ? -dividerStep : dividerStep)
        );
        return true;
    }

    protected:
    bool beginTracking(const std::shared_ptr<Touch> &touch, const Event &) override {
        const auto place = touch->locationInView(superview());
        if (!place) {
            return false;
        }
        // From where it was taken.
        offset_ = table_.startOf(column_) - place->x;
        isHeld_ = true;
        point();
        return true;
    }

    bool continueTracking(const std::shared_ptr<Touch> &touch, const Event &) override {
        if (const auto place = touch->locationInView(superview())) {
            table_.moveStart(column_, place->x + offset_);
        }
        return true;
    }

    void endTracking(const std::shared_ptr<Touch> &touch, const Event &event) override {
        Control::endTracking(touch, event);
        release();
    }

    void cancelTracking(const Event *event) override {
        Control::cancelTracking(event);
        release();
    }

    private:
    void hover(HoverGestureRecognizer &recognizer) {
        const auto state = recognizer.state();
        isUnder_ = state == GestureState::Began || state == GestureState::Changed;
        point();
    }

    void release() {
        isHeld_ = false;
        point();
    }

    void point() {
        const bool isShown = isUnder_ || isHeld_;
        if (std::exchange(isShown_, isShown) != isShown && table_.handlers_.point) {
            table_.handlers_.point(isShown ? Pointer::LeftRight : Pointer::Arrow);
        }
    }

    ActivityTable &table_;
    const ActivityColumn column_;
    double offset_ = 0;
    bool isUnder_ = false;
    bool isHeld_ = false;
    bool isShown_ = false;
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
        cell->isStriped = indexPath.item % 2 != 0;
        cell->setNeedsUpdateConfiguration();
        show(*cell, table_.rows_[indexPath.item]);
        return cell;
    }

    static void show(Cell &cell, const ActivityRow &row) {
        cell.row->show(row);
        cell.setAccessibilityLabel(row.title);
        cell.setAccessibilityValue(
            "CPU " + percentText(row.use.processor) + tr(", memory ") +
            sizeText(static_cast<double>(row.use.memory))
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
    table->list_ = list;
    table->list_->registerCell(cellName, [] { return std::make_shared<Cell>(); });
    table->list_->setRowHeight(rowHeight);
    table->list_->setSeparatorStyle(TableViewCellSeparatorStyle::None);
    // The kit gives its own background to a list that has none, which `clear` is.
    table->list_->setBackgroundColor(Color::white().withAlphaComponent(0));
    table->list_->setContentInset({rowsTop, 0, rowsTop, 0});
    table->list_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    table->list_->setDataSource(table->content_);
    table->list_->setDelegate(table->content_);
    table->blanks_ = ShapeView::create(Shape::rectangle());
    table->blanks_->setFill(windowStripe());
    table->blanks_->setClipsToBounds(true);
    table->addSubview(table->blanks_);
    table->addSubview(table->list_);
    table->line_ = std::make_shared<View>();
    table->line_->setBackgroundColor(windowLine());
    table->addSubview(table->line_);
    table->setResource(Resource::Processor);
    return table;
}

void ActivityTable::addTitle(ActivityColumn column, const char *text, double width) {
    Title title{.column = column, .width = width};
    title.control = std::make_shared<Control>();
    title.control->setAccessibilityLabel(std::string(tr("Sort by ")) + text);
    title.label = makeLabel(textSize, FontWeight::Regular, Color::label());
    title.label->setText(text);
    title.arrow = std::make_shared<ImageView>();
    title.arrow->setContentGravity(lightmorph::ContentGravity::Center);
    title.arrow->setTintColor(Color::secondaryLabel());
    title.control->addSubview(title.label);
    title.control->addSubview(title.arrow);
    title.control->addAction(
        [this, column](const auto &) { handlers_.sort(column); }, ControlEvent::TouchUpInside
    );
    addSubview(title.control);
    title.wall = std::make_shared<View>();
    title.wall->setBackgroundColor(windowLine());
    addSubview(title.wall);
    if (!titles_.empty()) {
        title.divider = std::make_shared<Divider>(*this, column);
        title.divider->install();
        title.divider->setAccessibilityLabel(std::string(tr("Resize ")) + text);
        addSubview(title.divider);
    }
    titles_.push_back(std::move(title));
}

std::shared_ptr<Control> ActivityTable::divider(ActivityColumn column) const {
    const auto found = std::ranges::find(titles_, column, &Title::column);
    return found == titles_.end() ? nullptr : found->divider;
}

double ActivityTable::startOf(ActivityColumn column) const {
    const auto found = std::ranges::find(titles_, column, &Title::column);
    return columnFrames(bounds().size.width, 0)[static_cast<size_t>(found - titles_.begin())].origin.x;
}

void ActivityTable::moveStart(ActivityColumn column, double x) {
    const auto title = std::ranges::find(titles_, column, &Title::column);
    const auto before = std::prev(title);
    // The names have what the others leave.
    const bool isOfNames = before == titles_.begin();
    const double start = startOf(column);
    const double room = isOfNames ? start - leastName : before->width - leastColumn;
    const double moved =
        std::clamp(x - start, std::min(0.0, -room), std::max(0.0, title->width - leastColumn));
    if (moved == 0) {
        return;
    }
    title->width -= moved;
    widths_[{resource_, column}] = title->width;
    if (!isOfNames) {
        before->width += moved;
        widths_[{resource_, before->column}] = before->width;
    }
    setNeedsLayout();
    for (const IndexPath &path : list_->indexPathsForVisibleRows()) {
        if (const auto cell = std::static_pointer_cast<Cell>(list_->cellForRowAtIndexPath(path))) {
            cell->row->setNeedsLayout();
        }
    }
}

std::shared_ptr<Control> ActivityTable::title(ActivityColumn column) const {
    const auto found = std::ranges::find(titles_, column, &Title::column);
    return found == titles_.end() ? nullptr : found->control;
}

std::vector<Rect> ActivityTable::columnFrames(double width, double height) const {
    double all = endMargin;
    for (const Title &title : titles_) {
        all += title.width;
    }
    // In a narrow window the last ones are not seen, and the names are.
    double x = std::max(leastName, width - all);
    std::vector<Rect> frames{{0, 0, x, height}};
    for (size_t index = 1; index < titles_.size(); ++index) {
        frames.push_back({x, 0, titles_[index].width, height});
        x += titles_[index].width;
    }
    return frames;
}

const ActivityRow *ActivityTable::selected() const {
    const auto found = std::ranges::find(rows_, selected_, &ActivityRow::key);
    return found == rows_.end() ? nullptr : &*found;
}

void ActivityTable::setResource(Resource resource) {
    for (const Title &title : titles_) {
        title.control->removeFromSuperview();
        title.wall->removeFromSuperview();
        if (title.divider) {
            title.divider->removeFromSuperview();
        }
    }
    titles_.clear();
    resource_ = resource;
    addTitle(ActivityColumn::Name, resource == Resource::Energy ? tr("App Name") : tr("Process Name"), 0);
    for (const Column &column : columnsOf(resource)) {
        const auto given = widths_.find({resource, column.column});
        addTitle(column.column, tr(column.title), given == widths_.end() ? column.width : given->second);
    }
    setNeedsLayout();
}

void ActivityTable::select(const std::string &key) {
    selected_ = key;
    showSelection();
    handlers_.select();
}

void ActivityTable::setRows(std::vector<ActivityRow> rows, const ActivitySort &sort, bool isOfApplications) {
    const bool isAsLong = rows.size() == rows_.size();
    const auto focused = window() ? window()->focusSystem().focusedView() : nullptr;
    const bool hadFocus = focused && focused->isDescendantOfView(list_);
    rows_ = std::move(rows);
    blanks_->setShape(stripesFrom(rows_.size()));
    sort_ = sort;
    isOfApplications_ = isOfApplications;
    for (const Title &title : titles_) {
        const bool isSorted = title.column == sort.column;
        title.label->setFont(Font::systemFont(textSize, isSorted ? FontWeight::Bold : FontWeight::Medium));
        title.arrow->setImage(
            isSorted
                ? symbol(sort.isAscending ? "chevron.up" : "chevron.down", 8, ImageSymbolWeight::Semibold)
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

void ActivityTable::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const auto frames = columnFrames(size.width, headerHeight);
    for (size_t index = 0; index < titles_.size(); ++index) {
        const Title &title = titles_[index];
        const Rect frame = frames[index];
        title.control->setFrame(frame);
        title.wall->setHidden(index == 0);
        title.wall->setFrame({frame.origin.x, (headerHeight - wallHeight) / 2, 1, wallHeight});
        if (title.divider) {
            title.divider->setFrame(
                {frame.origin.x + 0.5 - dividerWidth / 2, 0, dividerWidth, headerHeight - 1}
            );
        }
        const bool isSorted = title.arrow->image() != nullptr;
        const bool isAtStart = index == 0 || title.column == ActivityColumn::User;
        const double start = index ? titleInset : titleStart;
        const double end = frame.size.width - (isSorted ? sortedInset : titleInset);
        const double text =
            std::min(std::ceil(title.label->sizeThatFits({}).width), std::max(0.0, end - start / 2));
        title.label->setFrame(
            {isAtStart                               ? start
             : isCentered(title.column) && !isSorted ? (frame.size.width - text) / 2
                                                     : end - text,
             0,
             text,
             headerHeight}
        );
        title.arrow->setFrame({frame.size.width - 18, 0, 12, headerHeight});
    }
    line_->setFrame({0, headerHeight - 1, size.width, 1});
    list_->setFrame({0, headerHeight, size.width, std::max(0.0, size.height - headerHeight)});
    blanks_->setFrame(list_->frame());
}

} // namespace dewmorph
