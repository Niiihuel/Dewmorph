//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FilesParts.h"
#include "Activity/ActivityRows.h"
#include "Appearance/Accent.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Interactions/DropInteraction/DropInteraction.h"
#include "Morphglass/Menus/ContextMenuConfiguration/ContextMenuConfiguration.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ProgressView/ProgressView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include "Notifications/NotificationCard.h"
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

constexpr double waySide = barItemHeight - 8;
constexpr double wayWidth = 34;

// Of the width of the window.
constexpr double mostTitle = 0.22;

// Of the room beside the places, with the field of the search in it.
constexpr double leastWithTitle = 600;

constexpr double tabHeight = 28;
constexpr double tabMargin = 10;
constexpr double tabClose = 20;

constexpr double chooserControl = 28;
constexpr double chooserInset = 12;
constexpr double chooserGap = 8;

class NameField final : public TextField {
    public:
    using TextField::setContentInsets;
};

constexpr double pathMargin = 14;
constexpr double stepIcon = 16;
constexpr double stepGap = 5;
constexpr double stepArrow = 16;
constexpr double copySide = 24;
constexpr double copiedTime = 0.9;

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
    return size == 1     ? "1 byte"
           : size < 1024 ? std::to_string(size) + " bytes"
                         : sizeText(static_cast<double>(size));
}

std::string fileCountText(size_t count) {
    return count == 1 ? tr("1 item") : std::to_string(count) + tr(" items");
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
            eject_->setAccessibilityLabel(tr("Eject ") + row.title);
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
            rows_[index], [this, index] { handlers_.open(index); }, [this, index] { handlers_.eject(index); }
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
            headers_[index]->setFrame(
                {headerStart, top, std::max(0.0, size.width - headerStart), headerHeight}
            );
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
        way->setAccessibilityLabel(tr(ways[index].name));
        way->addSubview(makeSymbol(ways[index].symbol, barSymbolSize, Color::label()));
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
            isChosen ? AccessibilityTraits::Button | AccessibilityTraits::Selected
                     : AccessibilityTraits::Button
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
    strip->add_->setAccessibilityLabel(tr("New Tab"));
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
            isChosen ? AccessibilityTraits::Button | AccessibilityTraits::Selected
                     : AccessibilityTraits::Button
        );
        tab.close->setAccessibilityLabel(tr("Close ") + titles[index]);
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

std::shared_ptr<PathBar> PathBar::create(Handlers handlers) {
    std::shared_ptr<PathBar> bar(new PathBar);
    auto *self = bar.get();
    self->handlers_ = std::move(handlers);
    self->setBackgroundColor(MenuController::formBackground());
    self->room_ = std::make_shared<Control>();
    self->room_->setAccessibilityLabel(tr("Edit Path"));
    self->room_->addAction([self](const auto &) { self->beginEditing(); }, ControlEvent::TouchUpInside);
    self->addSubview(self->room_);
    self->copy_ = std::make_shared<Control>();
    self->copy_->setAccessibilityLabel(tr("Copy Path"));
    self->copy_->addSubview(makeSymbol("doc.on.doc", 12, Color::secondaryLabel()));
    self->copy_->addAction(
        [self](const auto &) {
            self->handlers_.copy();
            // Nothing else tells that it was.
            const auto icon = std::static_pointer_cast<ImageView>(self->copy_->subviews().front());
            const auto image = [](const char *name) {
                return Image::systemNamed(
                    name, ImageSymbolConfiguration::withPointSize(12, ImageSymbolWeight::Medium)
                );
            };
            icon->setImage(image("checkmark"));
            View::animate(
                0.3,
                copiedTime,
                {},
                [icon] { icon->setAlpha(0); },
                [icon, image](bool) {
                    icon->setImage(image("doc.on.doc"));
                    icon->setAlpha(1);
                }
            );
        },
        ControlEvent::TouchUpInside
    );
    self->addSubview(self->copy_);
    self->line_ = std::make_shared<View>();
    self->line_->setBackgroundColor(Color::separator());
    self->addSubview(self->line_);
    self->interaction_ = std::make_shared<ContextMenuInteraction>(bar);
    self->addInteraction(self->interaction_);
    return bar;
}

void PathBar::show(std::vector<FolderPlace> path, const std::string &text) {
    const auto isSame = [](const FolderPlace &one, const FolderPlace &other) {
        return one.uri == other.uri && one.symbol == other.symbol && one.title == other.title;
    };
    copy_->setHidden(text.empty());
    text_ = text;
    if (std::ranges::equal(path, path_, isSame)) {
        return;
    }
    path_ = std::move(path);
    for (const auto &step : steps_) {
        step->removeFromSuperview();
    }
    for (const auto &arrow : arrows_) {
        arrow->removeFromSuperview();
    }
    steps_.clear();
    arrows_.clear();
    for (const FolderPlace &place : path_) {
        const auto step = std::make_shared<Control>();
        step->setAccessibilityLabel(place.title);
        step->addSubview(makeSymbol(
            place.symbol, 11, place.symbol == "folder.fill" ? accentColor() : Color::secondaryLabel()
        ));
        const auto name = std::make_shared<Label>();
        name->setFont(Font::systemFont(12));
        name->setTextColor(Color::secondaryLabel());
        name->setLineBreakMode(LineBreakMode::TruncatingMiddle);
        name->setText(place.title);
        step->addSubview(name);
        step->addAction(
            [this, uri = place.uri](const auto &) {
                // It takes away the one that was pressed.
                const auto open = handlers_.open;
                open(uri);
            },
            ControlEvent::TouchUpInside
        );
        if (!steps_.empty()) {
            arrows_.push_back(makeSymbol("chevron.right", 7, Color::tertiaryLabel()));
            addSubview(arrows_.back());
        }
        addSubview(step);
        steps_.push_back(step);
    }
    setNeedsLayout();
}

void PathBar::beginEditing() {
    if (text_.empty() || field_) {
        return;
    }
    field_ = std::make_shared<TextField>();
    field_->setBorderStyle(TextFieldBorderStyle::None);
    field_->setFont(Font::systemFont(12));
    field_->setAccessibilityLabel(tr("Path"));
    field_->setText(text_);
    field_->addAction(
        [this](const auto &) {
            const std::string text = field_ ? field_->text() : "";
            endEditing();
            handlers_.go(text);
        },
        ControlEvent::EditingDidEndOnExit
    );
    field_->addAction([this](const auto &) { endEditing(); }, ControlEvent::EditingDidEnd);
    addSubview(field_);
    setNeedsLayout();
    layoutIfNeeded();
    field_->becomeFirstResponder();
    field_->setSelectedTextRange({0, text_.size()});
}

bool PathBar::endEditing() {
    const auto field = std::exchange(field_, nullptr);
    if (!field) {
        return false;
    }
    field->resignFirstResponder();
    field->removeFromSuperview();
    setNeedsLayout();
    return true;
}

std::shared_ptr<ContextMenuConfiguration>
PathBar::configurationForMenuAtLocation(ContextMenuInteraction &, lightmorph::Point location) {
    for (size_t index = 0; index < steps_.size() && !field_; ++index) {
        const auto &frame = steps_[index]->frame();
        if (location.x >= frame.origin.x && location.x < frame.origin.x + frame.size.width) {
            return ContextMenuConfiguration::create("path", [this, uri = path_[index].uri](const auto &) {
                return handlers_.menu(uri);
            });
        }
    }
    return nullptr;
}

void PathBar::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    line_->setFrame({0, 0, size.width, 1 / std::max(1.0, traitCollection().displayScale)});
    const double end = size.width - pathMargin - copySide;
    copy_->setFrame(
        {size.width - pathMargin / 2 - copySide, (size.height - copySide) / 2, copySide, copySide}
    );
    copy_->subviews().front()->setFrame(copy_->bounds());
    room_->setFrame({0, 0, end, size.height});
    if (field_) {
        field_->setFrame({pathMargin, 4, std::max(0.0, end - pathMargin), size.height - 8});
    }
    // The first ones are only icons where they do not all fit.
    std::vector<double> names;
    double width = pathMargin;
    for (const auto &step : steps_) {
        names.push_back(std::ceil(step->subviews().back()->sizeThatFits({}).width) + stepGap);
        width += stepIcon + names.back() + stepArrow;
    }
    for (size_t index = 0; index + 1 < names.size() && width > end; ++index) {
        width -= std::exchange(names[index], 0);
    }
    if (!names.empty() && width > end) {
        names.back() = std::max(0.0, names.back() - (width - end));
    }
    double start = pathMargin;
    for (size_t index = 0; index < steps_.size(); ++index) {
        if (index > 0) {
            arrows_[index - 1]->setFrame({start, 0, stepArrow, size.height});
            arrows_[index - 1]->setHidden(field_ != nullptr);
            start += stepArrow;
        }
        const auto &step = steps_[index];
        step->setHidden(field_ != nullptr);
        step->setFrame({start, 0, stepIcon + names[index], size.height});
        step->subviews().front()->setFrame({0, 0, stepIcon, size.height});
        step->subviews().back()->setFrame(
            {stepIcon + stepGap, 0, std::max(0.0, names[index] - stepGap), size.height}
        );
        step->subviews().back()->setHidden(names[index] == 0);
        start += stepIcon + names[index];
    }
}

std::shared_ptr<ChooserBar> ChooserBar::create(Content content, Handlers handlers) {
    std::shared_ptr<ChooserBar> bar(new ChooserBar);
    auto *self = bar.get();
    self->content_ = std::move(content);
    self->handlers_ = std::move(handlers);
    self->setBackgroundColor(MenuController::formBackground());
    self->line_ = std::make_shared<View>();
    self->line_->setBackgroundColor(Color::separator());
    self->addSubview(self->line_);
    if (self->content_.name) {
        self->label_ = std::make_shared<Label>();
        self->label_->setFont(Font::systemFont(13));
        self->label_->setTextColor(Color::secondaryLabel());
        self->label_->setText(tr("Name"));
        self->addSubview(self->label_);
        const auto field = std::make_shared<NameField>();
        field->setContentInsets(chooserInset, chooserControl);
        field->setBorderStyle(TextFieldBorderStyle::None);
        field->setFont(Font::systemFont(13));
        field->setAccessibilityLabel(tr("Name"));
        field->setBackgroundColor(Color::tertiarySystemFill());
        field->layer()->setCornerRadius(chooserControl / 2);
        field->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        field->setText(*self->content_.name);
        field->addAction([self](const auto &) { self->handlers_.change(); }, ControlEvent::EditingChanged);
        field->addAction(
            [self](const auto &) { self->handlers_.choose(); }, ControlEvent::EditingDidEndOnExit
        );
        self->field_ = field;
        self->addSubview(field);
    }
    const auto add = [&](const std::string &title, const Color &color, auto act) {
        const auto button = makeCapsule(title, chooserControl / 2, color);
        button->addAction([self, act](const auto &) { act(self->handlers_); }, ControlEvent::TouchUpInside);
        self->addSubview(button);
        return button;
    };
    if (self->content_.filters.size() > 1) {
        self->filter_ = std::make_shared<Button>();
        self->filter_->setShowsMenuAsPrimaryAction(true);
        self->filter_->setAccessibilityLabel(tr("Kind of File"));
        self->addSubview(self->filter_);
        self->showFilter();
    }
    if (self->content_.makesFolders) {
        self->folder_ =
            add(tr("New Folder"), Color::tertiarySystemFill(), [](const Handlers &all) { all.makeFolder(); });
    }
    self->cancel_ = add(tr("Cancel"), Color::tertiarySystemFill(), [](const Handlers &all) { all.cancel(); });
    self->choose_ = add(self->content_.button, accentColor(), [](const Handlers &all) { all.choose(); });
    auto look = *self->choose_->configuration();
    look.foregroundColor = Color::white();
    self->choose_->setConfiguration(look);
    return bar;
}

void ChooserBar::showFilter() {
    ButtonConfiguration look;
    look.title = content_.filters[content_.filter];
    look.titleFont = Font::systemFont(13);
    look.foregroundColor = Color::label();
    look.contentInsets = {3, 8, 3, 6};
    look.indicator = ButtonConfiguration::Indicator::Popup;
    filter_->setConfiguration(look);
    filter_->setAccessibilityValue(look.title.value_or(""));
    std::vector<std::shared_ptr<MenuElement>> all;
    for (size_t index = 0; index < content_.filters.size(); ++index) {
        const auto each = Action::create(content_.filters[index], [this, index](Action &) {
            content_.filter = index;
            showFilter();
            handlers_.filter(index);
        });
        each->setState(index == content_.filter ? MenuElementState::On : MenuElementState::Off);
        all.push_back(each);
    }
    filter_->setMenu(Menu::create(std::move(all)));
    setNeedsLayout();
}

std::string ChooserBar::name() const {
    return field_ ? field_->text() : "";
}

void ChooserBar::setName(const std::string &name) {
    if (field_ && name != field_->text()) {
        field_->setText(name);
        handlers_.change();
    }
}

void ChooserBar::beginEditing() {
    if (!field_) {
        return;
    }
    field_->becomeFirstResponder();
    const std::string text = field_->text();
    const size_t dot = text.rfind('.');
    field_->setSelectedTextRange({0, dot == std::string::npos || dot == 0 ? text.size() : dot});
}

void ChooserBar::setEnabled(bool canChoose, bool canMakeFolder) {
    choose_->setEnabled(canChoose);
    if (folder_) {
        folder_->setEnabled(canMakeFolder);
    }
}

bool ChooserBar::isEnabled() const {
    return choose_->isEnabled();
}

void ChooserBar::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    line_->setFrame({0, 0, size.width, 1 / std::max(1.0, traitCollection().displayScale)});
    const double top = (size.height - chooserControl) / 2;
    double end = size.width - pathMargin;
    const auto place = [&](const std::shared_ptr<Button> &button, double least, double most) {
        if (button) {
            const double width = std::clamp(std::ceil(button->sizeThatFits({}).width), least, most);
            end -= width;
            button->setFrame({end, top, width, chooserControl});
            end -= chooserGap;
        }
    };
    place(choose_, 76, 150);
    place(cancel_, 76, 100);
    place(folder_, 76, 120);
    place(filter_, 60, field_ ? 130 : 260);
    if (field_) {
        const double label = std::ceil(label_->sizeThatFits({}).width);
        label_->setFrame({pathMargin, top, label, chooserControl});
        const double start = pathMargin + label + chooserGap;
        field_->setFrame({start, top, std::max(0.0, end - start), chooserControl});
    }
}

std::shared_ptr<ProgressCard> ProgressCard::create(std::function<void()> cancel) {
    std::shared_ptr<ProgressCard> card(new ProgressCard);
    card->glass_ =
        std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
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
    card->cancel_->setAccessibilityLabel(tr("Stop"));
    card->cancel_->addSubview(makeSymbol("xmark.circle.fill", 15, Color::secondaryLabel()));
    card->cancel_->addAction([cancel](const auto &) { cancel(); }, ControlEvent::TouchUpInside);
    content->addSubview(card->cancel_);
    return card;
}

void ProgressCard::show(const std::string &title, uint64_t done, uint64_t total) {
    title_->setText(title);
    detail_->setText(
        total ? fileSizeText(std::min(done, total)) + " of " + fileSizeText(total) : tr("Preparing…")
    );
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
    cancel_->setFrame(
        {size.width - cardMargin - cancelSide + 4, (size.height - cancelSide) / 2, cancelSide, cancelSide}
    );
    cancel_->subviews().front()->setFrame(cancel_->bounds());
}

namespace {

// The places, and over them the buttons that close the window and take them away.
class Side final : public ViewController {
    public:
    Side(
        std::shared_ptr<View> places,
        std::shared_ptr<ScrollView> scroll,
        std::function<void()> close,
        std::shared_ptr<BarButtonItem> button
    )
        : places_(std::move(places)), scroll_(std::move(scroll)), close_(std::move(close)),
          button_(std::move(button)) {}

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        navigationItem()->setLeftBarButtonItem(BarButtonItem::systemItem(BarButtonSystemItem::Close, close_));
        navigationItem()->setRightBarButtonItem(button_);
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
    const std::shared_ptr<BarButtonItem> button_;
};

using Column = SplitViewController::Column;

std::shared_ptr<BarButtonItem> placesButton(const std::weak_ptr<SplitViewController> &window) {
    const auto button = std::make_shared<BarButtonItem>(tr("Sidebar"), [window] {
        if (const auto own = window.lock()) {
            togglePlaces(*own);
        }
    });
    button->setImage(
        Image::systemNamed(
            "sidebar.left", ImageSymbolConfiguration::withPointSize(barSymbolSize, ImageSymbolWeight::Medium)
        )
    );
    return button;
}

} // namespace

void setColumns(
    const std::shared_ptr<SplitViewController> &split,
    const std::shared_ptr<View> &places,
    const std::shared_ptr<ScrollView> &scroll,
    const std::shared_ptr<ViewController> &content,
    std::function<void()> close
) {
    SplitViewController &window = *split;
    window.setViewController(
        std::make_shared<Side>(places, scroll, std::move(close), placesButton(split)), Column::Primary
    );
    window.setViewController(content, Column::Secondary);
    window.setPreferredSplitBehavior(SplitViewController::SplitBehavior::Tile);
    window.setPreferredDisplayMode(SplitViewController::DisplayMode::OneBesideSecondary);
    window.setColumnWidth({.minimum = 150, .preferred = 190, .maximum = 280}, Column::Primary);
    window.setDisplayModeButtonVisibility(SplitViewController::ButtonVisibility::Never);
    for (const auto column : {Column::Primary, Column::Secondary}) {
        setUpBar(*window.navigationController(column));
    }
    // That of the Finder.
    KeyCommand key{.input = "s", .modifiers = KeyCommand::Primary | Option};
    key.handler = [&window] { togglePlaces(window); };
    window.addKeyCommand(std::move(key));
}

void showBehindPlaces(SplitViewController &window, bool isClear) {
    using Style = SplitViewController::BackgroundStyle;
    window.setPrimaryBackgroundStyle(isClear ? Style::None : Style::Sidebar);
    if (isClear) {
        // What is beside them has its own, so this is only seen there. Less of it over a dark one, or nothing
        // is seen.
        window.view()->setBackgroundColor(Color::dynamic([](const TraitCollection &traits) {
            return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? Color(0.157F, 0.157F, 0.157F, 0.6F)
                                                                         : Color(0.95F, 0.955F, 0.97F, 0.7F);
        }));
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

void togglePlaces(SplitViewController &window) {
    using Mode = SplitViewController::DisplayMode;
    const bool shows = window.isShowing(Column::Primary);
    if (window.isCollapsed()) {
        window.showColumn(shows ? Column::Secondary : Column::Primary);
    } else {
        window.setPreferredDisplayMode(shows ? Mode::SecondaryOnly : Mode::OneBesideSecondary, true);
    }
}

// The title of a bar, and what is under it.
class ContentBar::Title final : public View {
    public:
    static std::shared_ptr<Title> create() {
        const auto view = std::make_shared<Title>();
        view->title_->setTextColor(Color::label());
        view->subtitle_->setFont(Font::systemFont(11));
        view->subtitle_->setTextColor(Color::secondaryLabel());
        for (const auto &label : {view->title_, view->subtitle_}) {
            label->setLineBreakMode(LineBreakMode::TruncatingMiddle);
            view->addSubview(label);
        }
        return view;
    }

    void show(const std::string &title, const std::string &subtitle) {
        title_->setFont(Font::systemFont(subtitle.empty() ? 15 : 13, FontWeight::Bold));
        title_->setText(title);
        subtitle_->setText(subtitle);
        setNeedsLayout();
    }

    // The size is that of the bar, whose buttons need the rest of it.
    Size sizeThatFits(Size size) const override {
        const double width =
            std::ceil(std::max(title_->sizeThatFits({}).width, subtitle_->sizeThatFits({}).width));
        return {size.width > 0 ? std::min(width, size.width * mostTitle) : width, size.height};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double above = std::ceil(title_->sizeThatFits({}).height);
        const double below = subtitle_->text().empty() ? 0 : std::ceil(subtitle_->sizeThatFits({}).height);
        const double top = std::round((bounds().size.height - above - below) / 2);
        title_->setFrame({0, top, bounds().size.width, above});
        subtitle_->setFrame({0, top + above, bounds().size.width, below});
    }

    private:
    const std::shared_ptr<Label> title_ = std::make_shared<Label>();
    const std::shared_ptr<Label> subtitle_ = std::make_shared<Label>();
};

ContentBar::ContentBar(
    ViewController &content,
    const std::shared_ptr<SplitViewController> &window,
    std::function<void()> close,
    const Groups &own
)
    : content_(content), window_(window), title_(Title::create()) {
    const auto alone = [](std::shared_ptr<BarButtonItem> item) {
        return std::make_shared<BarButtonItemGroup>(std::vector{std::move(item)});
    };
    groups_ = {alone(BarButtonItem::systemItem(BarButtonSystemItem::Close, std::move(close)))};
    if (window) {
        groups_.push_back(alone(placesButton(window)));
    }
    groups_.insert(groups_.end(), own.begin(), own.end());
    const auto title = std::make_shared<BarButtonItem>("", std::function<void()>());
    title->setCustomView(title_);
    title->setHidesSharedBackground(true);
    groups_.push_back(alone(title));
    // A bar without a title of its own does not say how tall it is to what scrolls under it.
    content_.navigationItem()->setTitleView(std::make_shared<View>());
    place();
}

void ContentBar::setTitle(const std::string &title, const std::string &subtitle) {
    title_->show(title, subtitle);
    // The items are the same ones, but not as wide.
    if (const auto navigation = content_.navigationController()) {
        navigation->navigationBar()->setNeedsLayout();
    }
}

void ContentBar::update() {
    const auto window = window_.lock();
    const bool isBeside = window && !window->isCollapsed() && window->isShowing(Column::Primary);
    const auto search = content_.navigationItem()->searchController();
    const auto view = content_.view();
    const double room = view->bounds().size.width - view->safeAreaInsets().left;
    const bool hidesTitle = search && search->isActive() && room < leastWithTitle;
    if (isBeside != isBeside_ || hidesTitle != hidesTitle_) {
        isBeside_ = isBeside;
        hidesTitle_ = hidesTitle;
        place();
    }
}

void ContentBar::place() {
    content_.navigationItem()->setLeadingItemGroups(
        {groups_.begin() + (isBeside_ ? 2 : 0), groups_.end() - (hidesTitle_ ? 1 : 0)}
    );
}

} // namespace dewmorph
