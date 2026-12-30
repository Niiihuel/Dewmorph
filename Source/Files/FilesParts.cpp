//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FilesParts.h"
#include "Activity/ActivityRows.h"
#include "Appearance/Accent.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Interactions/DropInteraction/DropInteraction.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ProgressView/ProgressView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Size;

// Measured on a window of the Finder.
constexpr double rowHeight = 32;
constexpr double rowInset = 10;
constexpr double rowRadius = 8;
constexpr double iconCenter = 20;
constexpr double iconRoom = 24;
constexpr double textStart = 37;
constexpr double headerHeight = 31;
constexpr double headerStart = 17;
constexpr double ejectSide = 24;
constexpr double topMargin = 4;

constexpr double waySide = 34;
constexpr double wayWidth = 40;

constexpr double barMargin = 8;
constexpr double mostTitle = 260;

constexpr double tabHeight = 28;
constexpr double tabMargin = 10;
constexpr double tabClose = 20;

constexpr double cardRadius = 18;
constexpr double cardMargin = 14;
constexpr double cancelSide = 24;

} // namespace

std::shared_ptr<ImageView> makeSymbol(const std::string &name, double size, const Color &color) {
    const auto icon = std::make_shared<ImageView>(
        Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Medium))
    );
    icon->setContentGravity(lightmorph::ContentGravity::Center);
    icon->setTintColor(color);
    return icon;
}

Color tagColor(const std::string &tag) {
    const std::array colors{
        Color::systemRed(),
        Color::systemOrange(),
        Color::systemYellow(),
        Color::systemGreen(),
        Color::systemBlue(),
        Color::systemPurple()
    };
    const auto place = static_cast<size_t>(std::ranges::find(fileTags, tag) - fileTags.begin());
    return place < colors.size() ? colors[place] : Color::systemGray();
}

std::string fileSizeText(uint64_t size) {
    return size == 1 ? "1 byte" : size < 1024 ? std::to_string(size) + " bytes" : sizeText(static_cast<double>(size));
}

std::string fileCountText(size_t count) {
    return count == 1 ? "1 item" : std::to_string(count) + " items";
}

class PlacesView::Row final : public Control {
    public:
    void install(const PlaceRow &row, std::function<void()> open, std::function<void()> eject) {
        layer()->setCornerRadius(rowRadius);
        setAccessibilityLabel(row.title);
        isSelected_ = row.isSelected;
        setTarget(false);
        if (row.isSelected) {
            setAccessibilityTraits(AccessibilityTraits::Button | AccessibilityTraits::Selected);
        }
        icon_ = makeSymbol(
            row.tag.empty() ? row.symbol : "circle.fill",
            row.tag.empty() ? 14 : 9,
            !row.tag.empty() ? tagColor(row.tag)
            : row.isTinted   ? accentColor()
                             : Color::secondaryLabel()
        );
        addSubview(icon_);
        name_ = std::make_shared<Label>();
        name_->setFont(Font::systemFont(13, row.isSelected ? FontWeight::Semibold : FontWeight::Regular));
        name_->setTextColor(row.isEjecting ? Color::tertiaryLabel() : Color::label());
        name_->setText(row.title);
        addSubview(name_);
        detail_ = std::make_shared<Label>();
        detail_->setFont(Font::systemFont(12));
        detail_->setTextColor(Color::secondaryLabel());
        detail_->setTextAlignment(TextAlignment::Right);
        addSubview(detail_);
        setDetail(row.detail);
        if (row.canEject) {
            eject_ = std::make_shared<Control>();
            eject_->setAccessibilityLabel("Eject " + row.title);
            eject_->setEnabled(!row.isEjecting);
            ejectIcon_ = makeSymbol("eject.fill", 10, Color::secondaryLabel());
            eject_->addSubview(ejectIcon_);
            eject_->addAction([eject](const auto &) { eject(); }, ControlEvent::TouchUpInside);
            addSubview(eject_);
        }
        addAction([open](const auto &) { open(); }, ControlEvent::TouchUpInside);
    }

    void setTarget(bool isTarget) {
        setBackgroundColor(
            isTarget      ? accentColor().withAlphaComponent(0.3)
            : isSelected_ ? Color::tertiarySystemFill()
                          : Color::clear()
        );
    }

    void setDetail(const std::string &detail) {
        detail_->setText(detail);
        setAccessibilityValue(detail);
        setNeedsLayout();
    }

    protected:
    void layoutSubviews() override {
        Control::layoutSubviews();
        const auto size = bounds().size;
        icon_->setFrame({iconCenter - iconRoom / 2, 0, iconRoom, size.height});
        const double end = size.width - (eject_ ? ejectSide + 4 : rowInset);
        const double detail = std::ceil(detail_->sizeThatFits({}).width);
        detail_->setFrame({end - detail, 0, detail, size.height});
        name_->setFrame({textStart, 0, std::max(0.0, end - textStart - detail), size.height});
        if (eject_) {
            eject_->setFrame({end, (size.height - ejectSide) / 2, ejectSide, ejectSide});
            ejectIcon_->setFrame(eject_->bounds());
        }
    }

    private:
    bool isSelected_ = false;
    std::shared_ptr<ImageView> icon_;
    std::shared_ptr<Label> name_;
    std::shared_ptr<Label> detail_;
    std::shared_ptr<Control> eject_;
    std::shared_ptr<ImageView> ejectIcon_;
};

class PlacesView::Dropping final : public DropInteractionDelegate {
    public:
    explicit Dropping(PlacesView &places) : places_(places) {}

    DropOperation sessionDidUpdate(DropInteraction &, const DragSession &session) override {
        const auto row = rowOf(session);
        const auto operation = row ? places_.handlers_.propose(*row, session) : DropOperation::Cancel;
        places_.setTarget(operation == DropOperation::Cancel ? std::nullopt : row);
        return operation;
    }

    void sessionDidExit(DropInteraction &, const DragSession &) override {
        places_.setTarget(std::nullopt);
    }

    void performDrop(DropInteraction &, const DragSession &session) override {
        const auto row = rowOf(session);
        places_.setTarget(std::nullopt);
        if (row) {
            places_.handlers_.drop(*row, session);
        }
    }

    private:
    std::optional<size_t> rowOf(const DragSession &session) const {
        for (size_t index = 0; index < places_.views_.size(); ++index) {
            const auto point = session.locationInView(places_.views_[index]);
            if (point && places_.views_[index]->pointInside(*point)) {
                return index;
            }
        }
        return std::nullopt;
    }

    PlacesView &places_;
};

std::shared_ptr<PlacesView> PlacesView::create(Handlers handlers) {
    std::shared_ptr<PlacesView> places(new PlacesView);
    places->handlers_ = std::move(handlers);
    places->scroll_ = std::make_shared<ScrollView>();
    places->scroll_->setAlwaysBounceVertical(true);
    places->addSubview(places->scroll_);
    if (places->handlers_.propose) {
        places->dropping_ = std::make_shared<Dropping>(*places);
        places->addInteraction(std::make_shared<DropInteraction>(places->dropping_));
    }
    return places;
}

std::shared_ptr<Control> PlacesView::row(size_t index) const {
    return views_[index];
}

void PlacesView::setDetail(size_t row, const std::string &detail) {
    rows_[row].detail = detail;
    views_[row]->setDetail(detail);
}

void PlacesView::setTarget(std::optional<size_t> row) {
    if (row == target_) {
        return;
    }
    if (target_ && *target_ < views_.size()) {
        views_[*target_]->setTarget(false);
    }
    target_ = row;
    if (target_) {
        views_[*target_]->setTarget(true);
    }
}

void PlacesView::setRows(std::vector<PlaceRow> rows) {
    if (rows == rows_) {
        return;
    }
    rows_ = std::move(rows);
    // They are few, and seldom others.
    for (const auto &view : views_) {
        view->removeFromSuperview();
    }
    for (const auto &header : headers_) {
        header->removeFromSuperview();
    }
    views_.clear();
    headers_.clear();
    target_.reset();
    for (size_t index = 0; index < rows_.size(); ++index) {
        const auto header = std::make_shared<Label>();
        header->setFont(Font::systemFont(11, FontWeight::Semibold));
        header->setTextColor(Color::secondaryLabel());
        header->setText(rows_[index].header);
        header->setHidden(rows_[index].header.empty());
        scroll_->addSubview(header);
        headers_.push_back(header);
        const auto view = std::make_shared<Row>();
        view->install(
            rows_[index],
            [this, index] { handlers_.open(index); },
            [this, index] { handlers_.eject(index); }
        );
        scroll_->addSubview(view);
        views_.push_back(view);
    }
    setNeedsLayout();
}

void PlacesView::safeAreaInsetsDidChange() {
    View::safeAreaInsetsDidChange();
    setNeedsLayout();
}

void PlacesView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    scroll_->setFrame({0, 0, size.width, size.height});
    const double width = std::max(0.0, size.width - 2 * rowInset);
    double top = topMargin;
    for (size_t index = 0; index < views_.size(); ++index) {
        if (!rows_[index].header.empty()) {
            headers_[index]->setFrame({headerStart, top, std::max(0.0, size.width - headerStart), headerHeight});
            top += headerHeight;
        }
        views_[index]->setFrame({rowInset, top, width, rowHeight});
        top += rowHeight;
    }
    scroll_->setContentSize({size.width, top + rowInset});
}

std::shared_ptr<ViewSwitch>
ViewSwitch::create(std::vector<Way> ways, std::function<void(size_t way)> choose) {
    std::shared_ptr<ViewSwitch> all(new ViewSwitch);
    for (size_t index = 0; index < ways.size(); ++index) {
        const auto way = std::make_shared<Control>();
        way->layer()->setCornerRadius(waySide / 2);
        way->setAccessibilityLabel(ways[index].name);
        way->addSubview(makeSymbol(ways[index].symbol, 15, Color::label()));
        way->addAction([choose, index](const auto &) { choose(index); }, ControlEvent::TouchUpInside);
        all->addSubview(way);
        all->ways_.push_back(way);
    }
    all->setFrame({0, 0, all->sizeThatFits({}).width, waySide});
    return all;
}

void ViewSwitch::setChosen(size_t chosen) {
    for (size_t index = 0; index < ways_.size(); ++index) {
        const bool isChosen = index == chosen;
        ways_[index]->setBackgroundColor(isChosen ? Color::tertiarySystemFill() : Color::clear());
        ways_[index]->setAccessibilityTraits(
            isChosen ? AccessibilityTraits::Button | AccessibilityTraits::Selected : AccessibilityTraits::Button
        );
    }
}

Size ViewSwitch::sizeThatFits(Size) const {
    return {wayWidth * static_cast<double>(ways_.size()), waySide};
}

void ViewSwitch::layoutSubviews() {
    View::layoutSubviews();
    const double height = bounds().size.height;
    for (size_t index = 0; index < ways_.size(); ++index) {
        ways_[index]->setFrame(
            {wayWidth * static_cast<double>(index), (height - waySide) / 2, wayWidth, waySide}
        );
        ways_[index]->subviews().front()->setFrame(ways_[index]->bounds());
    }
}

std::shared_ptr<TabStrip> TabStrip::create(Handlers handlers) {
    std::shared_ptr<TabStrip> strip(new TabStrip);
    strip->handlers_ = std::move(handlers);
    strip->track_ = std::make_shared<View>();
    strip->track_->setBackgroundColor(Color::quaternarySystemFill());
    strip->track_->layer()->setCornerRadius(tabHeight / 2);
    strip->addSubview(strip->track_);
    strip->add_ = std::make_shared<Control>();
    strip->add_->setAccessibilityLabel("New Tab");
    strip->add_->layer()->setCornerRadius(tabHeight / 2);
    strip->add_->setBackgroundColor(Color::quaternarySystemFill());
    strip->add_->addSubview(makeSymbol("plus", 11, Color::secondaryLabel()));
    strip->add_->addAction(
        [self = strip.get()](const auto &) { self->handlers_.add(); }, ControlEvent::TouchUpInside
    );
    strip->addSubview(strip->add_);
    return strip;
}

void TabStrip::setTabs(const std::vector<std::string> &titles, size_t chosen) {
    while (tabs_.size() > titles.size()) {
        tabs_.back().control->removeFromSuperview();
        tabs_.pop_back();
    }
    while (tabs_.size() < titles.size()) {
        const size_t index = tabs_.size();
        Tab tab{std::make_shared<Control>(), std::make_shared<Label>(), std::make_shared<Control>()};
        tab.control->layer()->setCornerRadius(tabHeight / 2);
        tab.control->addAction(
            [this, index](const auto &) { handlers_.choose(index); }, ControlEvent::TouchUpInside
        );
        tab.title->setFont(Font::systemFont(12, FontWeight::Medium));
        tab.title->setTextAlignment(TextAlignment::Center);
        tab.title->setLineBreakMode(LineBreakMode::TruncatingMiddle);
        tab.control->addSubview(tab.title);
        tab.close->addSubview(makeSymbol("xmark", 8, Color::secondaryLabel()));
        tab.close->addAction(
            [this, index](const auto &) { handlers_.close(index); }, ControlEvent::TouchUpInside
        );
        tab.control->addSubview(tab.close);
        addSubview(tab.control);
        tabs_.push_back(std::move(tab));
    }
    for (size_t index = 0; index < tabs_.size(); ++index) {
        const Tab &tab = tabs_[index];
        const bool isChosen = index == chosen;
        tab.title->setText(titles[index]);
        tab.title->setTextColor(isChosen ? Color::label() : Color::secondaryLabel());
        tab.control->setBackgroundColor(isChosen ? Color::tertiarySystemFill() : Color::clear());
        tab.control->setAccessibilityLabel(titles[index]);
        tab.control->setAccessibilityTraits(
            isChosen ? AccessibilityTraits::Button | AccessibilityTraits::Selected : AccessibilityTraits::Button
        );
        tab.close->setAccessibilityLabel("Close " + titles[index]);
    }
    setNeedsLayout();
}

void TabStrip::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double top = (size.height - tabHeight) / 2;
    const double width = std::max(0.0, size.width - 2 * tabMargin - tabHeight - 6);
    track_->setFrame({tabMargin, top, width, tabHeight});
    add_->setFrame({tabMargin + width + 6, top, tabHeight, tabHeight});
    add_->subviews().front()->setFrame(add_->bounds());
    const double each = width / static_cast<double>(std::max<size_t>(1, tabs_.size()));
    for (size_t index = 0; index < tabs_.size(); ++index) {
        const Tab &tab = tabs_[index];
        tab.control->setFrame({tabMargin + each * static_cast<double>(index), top, each, tabHeight});
        tab.close->setFrame({4, (tabHeight - tabClose) / 2, tabClose, tabClose});
        tab.close->subviews().front()->setFrame(tab.close->bounds());
        tab.title->setFrame({tabClose + 6, 0, std::max(0.0, each - 2 * tabClose - 12), tabHeight});
    }
}

std::shared_ptr<ProgressCard> ProgressCard::create(std::function<void()> cancel) {
    std::shared_ptr<ProgressCard> card(new ProgressCard);
    card->glass_ = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    card->glass_->layer()->setCornerRadius(cardRadius);
    card->addSubview(card->glass_);
    const auto content = card->glass_->contentView();
    const auto label = [&](double size, FontWeight weight, const Color &color) {
        const auto made = std::make_shared<Label>();
        made->setFont(Font::systemFont(size, weight));
        made->setTextColor(color);
        content->addSubview(made);
        return made;
    };
    card->title_ = label(12, FontWeight::Semibold, Color::label());
    card->detail_ = label(11, FontWeight::Regular, Color::secondaryLabel());
    card->bar_ = std::make_shared<ProgressView>();
    card->bar_->setProgressTintColor(accentColor());
    content->addSubview(card->bar_);
    card->cancel_ = std::make_shared<Control>();
    card->cancel_->setAccessibilityLabel("Stop");
    card->cancel_->addSubview(makeSymbol("xmark.circle.fill", 15, Color::secondaryLabel()));
    card->cancel_->addAction([cancel](const auto &) { cancel(); }, ControlEvent::TouchUpInside);
    content->addSubview(card->cancel_);
    return card;
}

void ProgressCard::show(const std::string &title, uint64_t done, uint64_t total) {
    title_->setText(title);
    detail_->setText(total ? fileSizeText(std::min(done, total)) + " of " + fileSizeText(total) : "Preparing…");
    bar_->setProgress(total ? static_cast<float>(static_cast<double>(done) / static_cast<double>(total)) : 0);
    setNeedsLayout();
}

void ProgressCard::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    glass_->setFrame(bounds());
    const double end = size.width - cardMargin - cancelSide - 8;
    const double detail = std::ceil(detail_->sizeThatFits({}).width);
    detail_->setFrame({end - detail, 12, detail, 16});
    title_->setFrame({cardMargin, 12, std::max(0.0, end - detail - 8 - cardMargin), 16});
    bar_->setFrame({cardMargin, 40, std::max(0.0, end - cardMargin), 4});
    cancel_->setFrame({size.width - cardMargin - cancelSide + 4, (size.height - cancelSide) / 2, cancelSide, cancelSide});
    cancel_->subviews().front()->setFrame(cancel_->bounds());
}

namespace {

// The places, with the button that closes the window over them.
class Side final : public ViewController {
    public:
    Side(std::shared_ptr<View> places, std::shared_ptr<ScrollView> scroll, std::function<void()> close)
        : places_(std::move(places)), scroll_(std::move(scroll)), close_(std::move(close)) {}

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        navigationItem()->setLeftBarButtonItem(BarButtonItem::systemItem(BarButtonSystemItem::Close, close_));
        view()->addSubview(places_);
        setContentScrollView(scroll_, ScreenEdge::Top);
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        places_->setFrame(view()->bounds());
    }

    private:
    const std::shared_ptr<View> places_;
    const std::shared_ptr<ScrollView> scroll_;
    const std::function<void()> close_;
};

// The title of a bar, and what is under it.
class BarTitle final : public View {
    public:
    static std::shared_ptr<BarTitle> create() {
        const auto view = std::make_shared<BarTitle>();
        view->title_ = std::make_shared<Label>();
        view->title_->setTextColor(Color::label());
        view->subtitle_ = std::make_shared<Label>();
        view->subtitle_->setFont(Font::systemFont(11));
        view->subtitle_->setTextColor(Color::secondaryLabel());
        view->addSubview(view->title_);
        view->addSubview(view->subtitle_);
        return view;
    }

    void show(const std::string &title, const std::string &subtitle) {
        title_->setFont(Font::systemFont(subtitle.empty() ? 15 : 13, FontWeight::Bold));
        title_->setText(title);
        subtitle_->setText(subtitle);
        // shortcut: cut at this width, whatever room the bar has; ask the kit for a title at the side of its bar.
        const auto above = title_->sizeThatFits({});
        const auto below = subtitle.empty() ? lightmorph::Size{} : subtitle_->sizeThatFits({});
        const double width = std::min(mostTitle, std::ceil(std::max(above.width, below.width)));
        title_->setFrame({0, 0, width, std::ceil(above.height)});
        subtitle_->setFrame({0, std::ceil(above.height), width, std::ceil(below.height)});
        setFrame({0, 0, width, std::ceil(above.height) + std::ceil(below.height)});
    }

    private:
    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> subtitle_;
};

using Column = SplitViewController::Column;

} // namespace

void setColumns(
    SplitViewController &window,
    const std::shared_ptr<View> &places,
    const std::shared_ptr<ScrollView> &scroll,
    const std::shared_ptr<ViewController> &content,
    std::function<void()> close
) {
    window.setViewController(std::make_shared<Side>(places, scroll, std::move(close)), Column::Primary);
    window.setViewController(content, Column::Secondary);
    window.setPreferredSplitBehavior(SplitViewController::SplitBehavior::Tile);
    window.setPreferredDisplayMode(SplitViewController::DisplayMode::OneBesideSecondary);
    window.setColumnWidth({.minimum = 150, .preferred = 190, .maximum = 280}, Column::Primary);
    window.setDisplayModeButtonVisibility(SplitViewController::ButtonVisibility::Never);
    for (const auto column : {Column::Primary, Column::Secondary}) {
        window.navigationController(column)->setAdditionalSafeAreaInsets({barMargin, 0, 0, 0});
    }
}

bool isGripOfColumns(SplitViewController &window, lightmorph::Point point) {
    for (const auto column : {Column::Primary, Column::Secondary}) {
        const auto navigation = window.navigationController(column);
        const auto inside = navigation && navigation->isViewLoaded()
                                ? window.view()->convertPointToView(point, navigation->view())
                                : std::nullopt;
        if (inside && inside->x >= 0 && inside->x < navigation->view()->bounds().size.width) {
            return isGripOfBar(*navigation, *inside);
        }
    }
    return false;
}

std::shared_ptr<BarButtonItem> makeBarTitle() {
    auto item = std::make_shared<BarButtonItem>("", std::function<void()>());
    item->setCustomView(BarTitle::create());
    item->setHidesSharedBackground(true);
    return item;
}

void setBarTitle(
    ViewController &content, BarButtonItem &item, const std::string &title, const std::string &subtitle
) {
    std::static_pointer_cast<BarTitle>(item.customView())->show(title, subtitle);
    content.navigationItem()->setLeadingItemGroups(content.navigationItem()->leadingItemGroups());
}

} // namespace dewmorph
