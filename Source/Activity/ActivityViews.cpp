//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityViews.h"
#include "Appearance/Accent.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Charts/Chart.h"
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

constexpr double cardRadius = 20;
constexpr double cardMargin = 14;
constexpr double symbolSide = 16;
constexpr double titleTop = 11;
constexpr double titleHeight = 18;
constexpr double valueTop = 33;
constexpr double valueHeight = 28;
constexpr double detailHeight = 15;
// Under the words, and to the sides up to the edge.
constexpr double chartShare = 0.42;
// Under this a card has no room for its chart.
constexpr double leastWithChart = 150;
// The times that are kept, of two seconds each.
constexpr size_t chartLength = 60;

constexpr double headerHeight = 32;
constexpr double rowHeight = 32;
constexpr double rowMargin = 20;
constexpr double rowInset = 6;
constexpr double rowRadius = 9;
constexpr double iconSide = 20;
constexpr double arrowSide = 18;
constexpr double indent = 22;
constexpr double gap = 8;
constexpr double columnGap = 14;
constexpr double heatMargin = 7;
constexpr double heatRadius = 7;
// What is hardly anything has no color.
constexpr double leastHeat = 0.09;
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

std::shared_ptr<const Image> symbol(const std::string &name, double size, ImageSymbolWeight weight) {
    return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size, weight));
}

// The places of the columns, from the first to the last.
std::vector<Rect> columnFrames(double width, double height) {
    std::vector<Rect> frames(columns.size());
    double end = width - rowMargin;
    for (size_t index = columns.size(); index-- > 0;) {
        frames[index] = {end - columns[index].width, 0, columns[index].width, height};
        end -= columns[index].width + columnGap;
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

// How much of a lot it is, from 0 to 1: what is little is told apart too.
double heatOf(const ActivityRow &row, Resource resource) {
    constexpr double muchMemory = 4.0 * 1024 * 1024 * 1024;
    constexpr double muchTraffic = 20.0 * 1024 * 1024;
    const double part = resource == Resource::Processor  ? row.processor
                        : resource == Resource::Memory   ? static_cast<double>(row.memory) / muchMemory
                        : resource == Resource::Graphics ? row.graphics
                        : resource == Resource::Disk     ? row.disk / muchTraffic
                                                         : row.network / muchTraffic;
    return std::sqrt(std::clamp(part, 0.0, 1.0));
}

} // namespace

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, const Color &color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    return label;
}

std::shared_ptr<Chart> makeChart() {
    const auto chart = Chart::create();
    chart->setXAxis(std::vector<AxisMarks>{});
    chart->setYAxis(std::vector<AxisMarks>{});
    chart->setLegend({.isHidden = true});
    chart->setXScale({.domain = {0, static_cast<int>(chartLength) - 1}});
    chart->setUserInteractionEnabled(false);
    chart->setAccessibilityElementsHidden(true);
    return chart;
}

double mostOf(const ActivityCard::Levels &levels) {
    double most = 0;
    for (const auto &each : levels) {
        most = std::max(most, *std::ranges::max_element(each));
    }
    return most;
}

std::vector<ChartMark>
chartMarks(const CardLook &look, const ActivityCard::Levels &levels, double lineWidth) {
    std::vector<ChartMark> marks;
    const size_t first = chartLength - levels.size();
    for (size_t line = levels.empty() ? 0 : levels.front().size(); line-- > 0;) {
        const Color color = line ? look.secondColor : look.color;
        for (const auto kind : {ChartMarkKind::Area, ChartMarkKind::Line}) {
            for (size_t index = 0; index < levels.size(); ++index) {
                ChartMark mark{.kind = kind};
                mark.x = {.label = "Time", .value = first + index};
                mark.y = {.label = look.title, .value = levels[index][line]};
                mark.series = {.label = "Line", .value = std::to_string(line)};
                // One is behind the other, and not on top of it.
                mark.stacking = MarkStackingMethod::Unstacked;
                mark.interpolation = InterpolationMethod::monotone();
                if (kind == ChartMarkKind::Area) {
                    mark.foregroundStyle = Gradient::linear(
                        {{color.withAlphaComponent(0.34), 0}, {color.withAlphaComponent(0.03), 1}}
                    );
                    mark.alignsStyleWithPlot = true;
                } else {
                    mark.foregroundStyle = color;
                    mark.lineStyle =
                        StrokeStyle{.lineWidth = lineWidth, .lineJoin = lightmorph::path::LineJoin::Round};
                }
                marks.push_back(std::move(mark));
            }
        }
    }
    return marks;
}

std::shared_ptr<ActivityCard> ActivityCard::create(const CardLook &look) {
    std::shared_ptr<ActivityCard> card(new ActivityCard(look));
    card->layer()->setCornerRadius(cardRadius);
    card->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    card->setClipsToBounds(true);
    card->chart_ = makeChart();
    card->addSubview(card->chart_);
    card->symbol_ = std::make_shared<ImageView>();
    card->symbol_->setImage(symbol(look.symbol, 13, ImageSymbolWeight::Semibold));
    card->symbol_->setTintColor(look.color);
    card->symbol_->setContentGravity(lightmorph::ContentGravity::Center);
    card->addSubview(card->symbol_);
    card->title_ = makeLabel(12, FontWeight::Semibold, Color::secondaryLabel());
    card->title_->setText(look.title);
    card->value_ = makeLabel(21, FontWeight::Semibold, Color::label());
    card->detail_ = makeLabel(11, FontWeight::Regular, Color::secondaryLabel());
    for (const auto &label : {card->title_, card->value_, card->detail_}) {
        card->addSubview(label);
    }
    card->setAccessibilityLabel(look.title);
    card->stateDidChange();
    return card;
}

const std::string &ActivityCard::value() const {
    return value_->text();
}

AccessibilityTraits ActivityCard::accessibilityRole() const {
    return AccessibilityTraits::Button;
}

void ActivityCard::add(const ResourceUse &use) {
    value_->setText(use.value);
    detail_->setText(use.detail);
    setAccessibilityValue(use.value + ", " + use.detail);
    levels_.push_back(use.levels);
    if (levels_.size() > chartLength) {
        levels_.pop_front();
    }
    const bool isOfBytes = look_.resource == Resource::Disk || look_.resource == Resource::Network;
    chart_->setYScale({.domain = {0, isOfBytes ? chartEnd(mostOf(levels_)) : 1}});
    chart_->setMarks(chartMarks(look_, levels_, 1.5));
}

void ActivityCard::layoutSubviews() {
    Control::layoutSubviews();
    const auto size = bounds().size;
    const double text = std::max(0.0, size.width - 2 * cardMargin);
    symbol_->setFrame({cardMargin, titleTop + (titleHeight - symbolSide) / 2, symbolSide, symbolSide});
    const double titleX = cardMargin + symbolSide + 6;
    title_->setFrame({titleX, titleTop, std::max(0.0, cardMargin + text - titleX), titleHeight});
    value_->setFrame({cardMargin, valueTop, text, valueHeight});
    detail_->setFrame({cardMargin, valueTop + valueHeight, text, detailHeight});
    chart_->setHidden(size.width < leastWithChart);
    const double chart = size.width * chartShare;
    chart_->setFrame({size.width - chart, titleTop, chart, std::max(0.0, size.height - titleTop)});
}

void ActivityCard::stateDidChange() {
    Control::stateDidChange();
    setBackgroundColor(
        isSelected() ? look_.color.withAlphaComponent(isHighlighted() ? 0.28F : 0.2F)
                     : MenuController::formCardColor(isHighlighted())
    );
    if (title_) {
        title_->setTextColor(isSelected() ? look_.color : Color::secondaryLabel());
    }
}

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
            heats_.push_back(std::make_shared<View>());
            heats_.back()->layer()->setCornerRadius(heatRadius);
            addSubview(heats_.back());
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
            (row.isExpanded ? "Hide the programs of " : "Show the programs of ") + row.title
        );
        arrowImage_->setImage(
            symbol(row.isExpanded ? "chevron.down" : "chevron.forward", 9, ImageSymbolWeight::Semibold)
        );
        for (size_t index = 0; index < columns.size(); ++index) {
            const Resource resource = columns[index].resource;
            const std::string text = textOf(row, resource);
            const double heat = heatOf(row, resource);
            values_[index]->setText(text);
            const auto color = table_.colors_.find(resource);
            heats_[index]->setBackgroundColor(
                heat < leastHeat || color == table_.colors_.end()
                    ? Color::clear()
                    : color->second.withAlphaComponent(static_cast<float>(0.06 + 0.4 * heat))
            );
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
        const auto frames = columnFrames(size.width, size.height);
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
            // As wide as its column, for them to be one under the other.
            const Rect &frame = frames[index];
            heats_[index]->setFrame({frame.origin.x, 4, frame.size.width + heatMargin, size.height - 8});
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
    std::vector<std::shared_ptr<View>> heats_;
    std::vector<std::shared_ptr<Label>> values_;
};

class ActivityTable::Cell final : public TableViewCell {
    public:
    std::shared_ptr<Row> row;

    protected:
    void didMoveToWindow() override {
        TableViewCell::didMoveToWindow();
        if (!hover_) {
            hover_ = std::make_shared<HoverGestureRecognizer>();
            hover_->addTarget(std::static_pointer_cast<Cell>(shared_from_this()), &Cell::hover);
            addGestureRecognizer(hover_);
        }
    }

    void updateConfiguration(const CellConfigurationState &state) override {
        TableViewCell::updateConfiguration(state);
        auto background = BackgroundConfiguration::clear();
        background.cornerRadius = rowRadius;
        background.backgroundInsets = {1, rowInset, 1, rowInset};
        background.backgroundColor = state.isSelected ? accentColor().withAlphaComponent(0.3)
                                     : isHovered_ || state.isHighlighted ? Color::quaternarySystemFill()
                                                                         : Color::clear();
        setBackgroundConfiguration(background);
    }

    private:
    void hover(HoverGestureRecognizer &gesture) {
        isHovered_ = gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
        setNeedsUpdateConfiguration();
    }

    std::shared_ptr<HoverGestureRecognizer> hover_;
    bool isHovered_ = false;
};

// The arrows select, as in a Mac, and those to the sides open and close a row.
class ActivityTable::List final : public TableView {
    public:
    explicit List(ActivityTable &table) : table_(table) {}

    bool handleKeyEvent(const KeyEvent &event) override {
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
        show(*cell, table_.rows_[indexPath.item]);
        return cell;
    }

    static void show(Cell &cell, const ActivityRow &row) {
        cell.row->show(row);
        cell.setAccessibilityLabel(row.title);
        cell.setAccessibilityValue(
            "CPU " + percentText(row.processor) + ", memory " + sizeText(static_cast<double>(row.memory))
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
        if (!table_.handlers_.canQuit(row)) {
            return nullptr;
        }
        return ContextMenuConfiguration::create(row.key, [this](const auto &) {
            const auto quit = Action::create("Quit…", [this](Action &) { table_.handlers_.quit(false); });
            const auto force =
                Action::create("Force Quit…", [this](Action &) { table_.handlers_.quit(true); });
            force->setAttributes(MenuElementAttributes::Destructive);
            return Menu::create({quit, force});
        });
    }

    private:
    ActivityTable &table_;
};

std::shared_ptr<ActivityTable> ActivityTable::create(Handlers handlers) {
    std::shared_ptr<ActivityTable> table(new ActivityTable);
    table->handlers_ = std::move(handlers);
    table->setBackgroundColor(MenuController::formCardColor(false));
    table->layer()->setCornerRadius(cardRadius);
    table->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    table->setClipsToBounds(true);
    table->content_ = std::make_shared<Content>(*table);
    table->list_ = std::make_shared<List>(*table);
    table->list_->registerCell(cellName, [] { return std::make_shared<Cell>(); });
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
        title.control->setAccessibilityLabel(std::string("Sort by ") + text);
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
    addTitle(Resource::Name, "Name");
    for (const Column &column : columns) {
        addTitle(column.resource, column.title);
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

void ActivityTable::setColors(std::map<Resource, Color> colors) {
    colors_ = std::move(colors);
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
    // The cell that had it is gone, and the list does not scroll by itself to where it was.
    if (!isAsLong && hadFocus) {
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
        const double start = rowMargin + arrowSide;
        const Rect frame =
            index ? frames[index - 1]
                  : Rect{start, 0, std::max(0.0, frames.front().origin.x - columnGap - start), headerHeight};
        title.control->setFrame(frame);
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
