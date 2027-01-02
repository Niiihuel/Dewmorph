//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/SettingsViews.h"
#include "Appearance/Accent.h"
#include "ControlCenter/SliderRow.h"
#include "Language/Language.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ProgressView/ProgressView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SearchTextField/SearchTextField.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ranges>
#include <utility>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Rect;
using lightmorph::Size;

// Of the list of panes of a Mac.
constexpr double listTop = 98;
constexpr double rowInset = 10;
constexpr double fieldHeight = 28;
constexpr double rowHeight = 32;
constexpr double rowRadius = 8;
constexpr double rowTile = 20;
constexpr double rowText = 36;
constexpr double groupGap = 13;
constexpr double badgeSide = 18;
constexpr double headerTile = 48;
constexpr double headerText = 112;
constexpr double headerInset = 10;
constexpr double tallInset = 10;
// Measured on the settings of macOS 27.
constexpr Size glassPicture{285, 180};
constexpr double glassPictureRadius = 16;
constexpr double glassSlider = 201;
constexpr double glassButton = 36;
constexpr size_t mostGlassPictures = 8;
constexpr double ringWidth = 2.5;
constexpr double nameHeight = 16;
constexpr double nameSize = 11;
constexpr Size buttonSize{62, 28};
constexpr double buttonText = 13;
// Of two sliders in a row.
constexpr double pairHeight = 75;
constexpr double pairGap = 20;
constexpr double pairSlider = 42;
constexpr double pairNames = 51;
constexpr double lowPair = 6;
constexpr double lowPairGap = 28;
constexpr double lowPairPart = 0.476;
constexpr double pairThumb = 20;
constexpr double endNameSize = 11;
constexpr double pickHeight = 24;
constexpr Size computerSize{120, 76};
// The same, in Displays.
constexpr Size screenSize{174, 110.2};
constexpr double screenTop = 34;
constexpr double drawingWidth = 188;

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, const Color &color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    return label;
}

std::shared_ptr<ImageView> makePicture() {
    const auto picture = std::make_shared<ImageView>();
    picture->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    picture->setClipsToBounds(true);
    picture->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    picture->setBackgroundColor(Color::systemGray3());
    return picture;
}

std::shared_ptr<Button> makePushButton(const std::string &title, std::function<void()> act) {
    const auto button = std::make_shared<Button>();
    button->setConfiguration(MenuController::pushConfiguration(title));
    button->addAction([act = std::move(act)](const auto &) { act(); }, ControlEvent::TouchUpInside);
    return button;
}

// The one that is chosen is a little darker than what is on, as in a Mac.
Color chosenColor() {
    return Color::dynamic([](const TraitCollection &traits) {
        const auto own = accentColor().components(traits);
        const float less = traits.userInterfaceStyle == UserInterfaceStyle::Dark ? 0.94F : 0.86F;
        return Color(own.red * less, own.green * less, std::min(1.0F, own.blue * 0.96F));
    });
}

} // namespace

std::shared_ptr<PaneList>
PaneList::create(std::function<void(const Row &row)> open, std::function<void()> search) {
    std::shared_ptr<PaneList> list(new PaneList);
    list->open_ = std::move(open);
    list->panes_ = SidebarList::create(
        {.selected = chosenColor(), .selectedText = Color::white(), .gap = groupGap},
        [self = list.get()](size_t index) {
            const Row row = self->rows_[index];
            self->open_(row);
        }
    );
    list->panes_->list()->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    list->addSubview(list->panes_);
    list->capsule_ = std::make_shared<View>();
    list->capsule_->setBackgroundColor(Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark
                   ? Color::white().withAlphaComponent(0.22F)
                   : Color::white().withAlphaComponent(0.25F);
    }));
    list->capsule_->layer()->setCornerRadius(fieldHeight / 2);
    list->addSubview(list->capsule_);
    for (const auto &[edge, isInside] :
         {std::pair(Color::black().withAlphaComponent(0.09F), false),
          std::pair(Color::white().withAlphaComponent(0.8F), true)}) {
        const double radius = fieldHeight / 2 - (isInside ? 0.5 : 0);
        const auto line = ShapeView::create(Shape::roundedRectangle(radius), std::nullopt);
        StrokeStyle style;
        style.lineWidth = 0.5;
        style.isInside = true;
        line->setStrokeStyle(style);
        // The light one is fainter in the dark.
        line->setStroke(Color::dynamic([edge, isInside](const TraitCollection &traits) {
            return traits.userInterfaceStyle == UserInterfaceStyle::Dark && isInside
                       ? edge.withAlphaComponent(0.16F)
                       : edge;
        }));
        line->setUserInteractionEnabled(false);
        list->capsule_->addSubview(line);
    }
    const auto field = std::make_shared<SearchTextField>();
    field->setBorderStyle(TextFieldBorderStyle::None);
    field->setFont(Font::systemFont(13));
    field->setSymbolPointSize(12.5);
    field->setPlaceholder(tr("Search"));
    list->field_ = field;
    list->field_->addAction(
        [search = std::move(search)](const auto &) { search(); }, ControlEvent::EditingChanged
    );
    list->addSubview(list->field_);
    return list;
}

std::shared_ptr<View> PaneList::row(Pane pane) const {
    const auto found =
        std::ranges::find_if(rows_, [&](const Row &row) { return row.pane == pane && !row.count; });
    return found == rows_.end() ? nullptr : panes_->row(static_cast<size_t>(found - rows_.begin()));
}

std::shared_ptr<ScrollView> PaneList::scroll() const {
    return panes_->list();
}

void PaneList::setRows(std::vector<Row> rows) {
    rows_ = std::move(rows);
    std::vector<SidebarList::Row> all;
    for (const Row &row : rows_) {
        const PaneLook &look = lookOf(row.pane);
        SidebarList::Row one{
            .id = (row.count ? "updates/" : "") + std::to_string(static_cast<int>(row.pane)) + "/" + row.id,
            .title = row.title,
            .height = row.count ? 40 : row.isHit ? 26 : rowHeight,
            .isSelected = row.isSelected
        };
        if (row.startsGroup) {
            one.header = "";
        }
        if (row.count) {
            one.textStart = 6;
            one.lines = 2;
            one.endWidth = 36;
            one.makeEnd = [count = row.count] {
                const auto label = makeLabel(11, FontWeight::Semibold, Color::white());
                label->setText(std::to_string(count));
                label->setTextAlignment(TextAlignment::Center);
                const double width = std::max(badgeSide, std::ceil(label->sizeThatFits({}).width) + 10);
                label->setFrame({0, 0, width, badgeSide});
                const auto badge = std::make_shared<View>();
                badge->setFrame(label->frame());
                badge->setBackgroundColor(Color::systemRed());
                badge->layer()->setCornerRadius(badgeSide / 2);
                badge->addSubview(label);
                return badge;
            };
        } else if (!row.isHit) {
            one.makeIcon = [look] { return makeTile(look.symbol, look.color, rowTile); };
        }
        all.push_back(std::move(one));
    }
    panes_->setRows(std::move(all));
}

void PaneList::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double width = std::max(0.0, size.width - 2 * rowInset);
    const Rect capsule{rowInset, 61, width, fieldHeight};
    capsule_->setFrame(capsule);
    capsule_->subviews()[0]->setFrame(capsule_->bounds());
    capsule_->subviews()[1]->setFrame({0.5, 0.5, std::max(0.0, width - 1), fieldHeight - 1});
    field_->setFrame(capsule);
    panes_->setFrame({0, listTop, size.width, std::max(0.0, size.height - listTop)});
}

std::shared_ptr<PaneHeader> PaneHeader::create(const PaneLook &look, const std::string &text) {
    std::shared_ptr<PaneHeader> view(new PaneHeader);
    view->icon_ = makeTile(look.symbol, look.color, headerTile);
    view->title_ = makeLabel(22, FontWeight::Bold, Color::label());
    view->title_->setText(look.title);
    view->title_->setTextAlignment(TextAlignment::Center);
    view->text_ = makeLabel(13, FontWeight::Regular, Color::secondaryLabel());
    view->text_->setText(text);
    view->text_->setNumberOfLines(0);
    view->text_->setTextAlignment(TextAlignment::Center);
    for (const auto &each :
         {view->icon_,
          std::static_pointer_cast<View>(view->title_),
          std::static_pointer_cast<View>(view->text_)}) {
        view->addSubview(each);
    }
    return view;
}

Size PaneHeader::sizeThatFits(Size available) const {
    const double text = text_->sizeThatFits({std::max(0.0, available.width - 2 * headerInset), 0}).height;
    return {available.width, headerText + std::ceil(text) + 20};
}

void PaneHeader::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    icon_->setFrame({(size.width - headerTile) / 2, 26, headerTile, headerTile});
    title_->setFrame({0, 85, size.width, 28});
    text_->setFrame(
        {headerInset,
         headerText,
         std::max(0.0, size.width - 2 * headerInset),
         std::max(0.0, size.height - headerText - 20)}
    );
}

std::shared_ptr<TallRow> TallRow::create(const std::string &title, const std::shared_ptr<View> &view) {
    std::shared_ptr<TallRow> row(new TallRow);
    row->title_ = makeLabel(13, FontWeight::Regular, Color::label());
    row->title_->setText(title);
    row->view_ = view;
    row->addSubview(row->title_);
    row->addSubview(view);
    return row;
}

Size TallRow::sizeThatFits(Size available) const {
    return {
        available.width, view_->sizeThatFits({available.width - 2 * tallInset, 0}).height + 2 * tallInset
    };
}

void TallRow::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double name = std::ceil(title_->sizeThatFits({}).width);
    title_->setFrame({tallInset, tallInset, name, 16});
    const double room = std::max(0.0, size.width - 2 * tallInset - name - tallInset);
    const double width = std::min(room, view_->sizeThatFits({room, 0}).width);
    view_->setFrame(
        {size.width - tallInset - width, tallInset, width, std::max(0.0, size.height - 2 * tallInset)}
    );
}

std::shared_ptr<GlassChoice> GlassChoice::create(std::function<void(double tint)> changed) {
    std::shared_ptr<GlassChoice> view(new GlassChoice);
    const auto card = std::make_shared<View>();
    card->setClipsToBounds(true);
    card->layer()->setCornerRadius(glassPictureRadius);
    card->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    card->setBackgroundColor(Color::systemGray3());
    card->setAccessibilityElementsHidden(true);
    card->setFrame({0, 0, glassPicture.width, glassPicture.height});
    view->addSubview(card);
    view->pictures_ = std::make_shared<ScrollView>();
    view->pictures_->setShowsVerticalScrollIndicator(false);
    view->pictures_->setFrame(card->bounds());
    card->addSubview(view->pictures_);
    // Nothing of it does anything: it is there to be seen.
    const auto glass = [&](double start, double width, const std::vector<std::pair<const char *, double>> &symbols) {
        const auto platter =
            std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
        platter->setUserInteractionEnabled(false);
        platter->setContinuousCornerRadius(glassButton / 2);
        platter->setFrame({start, 8, width, glassButton});
        card->addSubview(platter);
        for (const auto &[name, middle] : symbols) {
            const auto symbol = std::make_shared<ImageView>(
                Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(16))
            );
            symbol->setTintColor(Color::label());
            const auto size = symbol->sizeThatFits({});
            symbol->setBounds({0, 0, size.width, size.height});
            symbol->setCenter({middle, glassButton / 2});
            platter->contentView()->addSubview(symbol);
        }
        return platter;
    };
    glass(7.5, 74, {{"square.and.arrow.up", 19.5}, {"ellipsis", 54.5}});
    glass(88.5, 37, {{"square.on.square", 18.5}});
    const auto search = glass(132.5, 144, {{"magnifyingglass", 16}});
    const auto label = makeLabel(13, FontWeight::Medium, Color::label());
    label->setText(tr("Search"));
    label->setFrame({32, 0, 104, glassButton});
    search->contentView()->addSubview(label);
    view->slider_ = SliderRow::glass(std::move(changed));
    // The usual one is in the middle.
    view->slider_->setForForm({0, usualGlassTint / 100.0, 1});
    view->addSubview(view->slider_);
    return view;
}

void GlassChoice::update(const SettingsState &state) {
    slider_->setValue(state.shell.glassTint / 100.0);
    std::vector<std::shared_ptr<const Image>> wanted;
    const auto *own = state.wallpaper();
    if (own && own->small) {
        wanted.push_back(own->small);
    }
    for (const Wallpaper &each : state.wallpapers) {
        if (each.small && &each != own && wanted.size() < mostGlassPictures) {
            wanted.push_back(each.small);
        }
    }
    if (wanted == shown_) {
        return;
    }
    shown_ = std::move(wanted);
    for (const auto &each : std::vector(pictures_->subviews())) {
        each->removeFromSuperview();
    }
    double top = 0;
    for (const auto &image : shown_) {
        const auto picture = makePicture();
        picture->setImage(image);
        picture->setFrame({0, top, glassPicture.width, glassPicture.height});
        pictures_->addSubview(picture);
        top += glassPicture.height;
    }
    pictures_->setContentSize({glassPicture.width, top});
}

Size GlassChoice::sizeThatFits(Size) const {
    return {glassPicture.width, glassSlider + tallInset};
}

void GlassChoice::layoutSubviews() {
    View::layoutSubviews();
    slider_->setFrame({0, glassSlider - 12, bounds().size.width, 24});
}

ProgressBar::ProgressBar() : bar_(std::make_shared<ProgressView>()) {}

void ProgressBar::setProgress(double progress) {
    bar_->setProgress(static_cast<float>(progress), window() != nullptr);
}

lightmorph::Size ProgressBar::sizeThatFits(lightmorph::Size) const {
    return {240, 28};
}

void ProgressBar::layoutSubviews() {
    View::layoutSubviews();
    if (!bar_->superview()) {
        addSubview(bar_);
    }
    const double height = bar_->sizeThatFits(bounds().size).height;
    // It ends where the lines between the rows do.
    bar_->setFrame({0, (bounds().size.height - height) / 2, bounds().size.width - 16, height});
}

std::shared_ptr<ChoiceView> ChoiceView::create(const std::string &name, double radius, bool showsName) {
    std::shared_ptr<ChoiceView> view(new ChoiceView());
    view->radius_ = radius;
    view->picture_ = makePicture();
    view->picture_->layer()->setCornerRadius(radius);
    view->addSubview(view->picture_);
    view->ring_ = ShapeView::create(Shape::roundedRectangle(radius + ringWidth), std::nullopt);
    StrokeStyle line;
    line.lineWidth = ringWidth;
    line.isInside = true;
    view->ring_->setStrokeStyle(line);
    view->ring_->setHidden(true);
    view->addSubview(view->ring_);
    if (showsName) {
        view->name_ = makeLabel(nameSize, FontWeight::Medium, Color::secondaryLabel());
        view->name_->setText(name);
        view->name_->setTextAlignment(TextAlignment::Center);
        view->addSubview(view->name_);
    }
    for (const auto &each : view->subviews()) {
        each->setUserInteractionEnabled(false);
    }
    view->setIsAccessibilityElement(true);
    view->setAccessibilityLabel(name);
    view->setAccessibilityTraits(AccessibilityTraits::Button);
    return view;
}

void ChoiceView::setPicture(const std::shared_ptr<const Image> &picture) {
    picture_->setImage(picture);
}

void ChoiceView::setNamesOnlyChosen() {
    namesOnlyChosen_ = true;
    stateDidChange();
}

void ChoiceView::setColor(const Color &color) {
    picture_->setBackgroundColor(color);
}

namespace {

// What is on a desktop: a menu with a row chosen, and a window with its three buttons. It is as large as it
// has room.
class Desk final : public View {
    public:
    explicit Desk(UserInterfaceStyle style) {
        const bool isDark = style == UserInterfaceStyle::Dark;
        put({1.5, 7.5, 38, 12.5}, 2.5, isDark ? Color(0.05F, 0.05F, 0.3F, 0.8F) : Color(1, 1, 1, 0.6F));
        put({3.5, 9.5, 34, 5}, 1.5, accentColor());
        put({16, 23.5, 80, 40}, 6, isDark ? Color(0.03F, 0.03F, 0.06F) : Color(0.96F, 0.96F, 0.97F));
        put({25, 32.5, 6, 6}, 3, Color(0.97F, 0.46F, 0.43F));
        put({35, 32.5, 6, 6}, 3, Color(0.98F, 0.8F, 0.08F));
        put({45, 32.5, 6, 6}, 3, Color(0.15F, 0.81F, 0.25F));
    }

    void build() {
        for (const Part &part : parts_) {
            addSubview(part.view);
        }
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double one = bounds().size.height / usualHeight;
        for (const auto &[view, frame, radius] : parts_) {
            view->setFrame(
                {frame.origin.x * one, frame.origin.y * one, frame.size.width * one, frame.size.height * one}
            );
            view->layer()->setCornerRadius(radius * one);
        }
    }

    private:
    struct Part {
        std::shared_ptr<View> view;
        Rect frame;
        double radius;
    };

    static constexpr double usualHeight = 44;

    void put(const Rect &frame, double radius, const Color &color) {
        const auto view = std::make_shared<View>();
        view->setBackgroundColor(color);
        parts_.push_back({view, frame, radius});
    }

    std::vector<Part> parts_;
};

std::shared_ptr<View> makeDesk(UserInterfaceStyle style) {
    const auto desk = std::make_shared<Desk>(style);
    desk->setUserInteractionEnabled(false);
    desk->setClipsToBounds(true);
    desk->setBackgroundColor(
        Color::black().withAlphaComponent(style == UserInterfaceStyle::Dark ? 0.35F : 0)
    );
    desk->build();
    return desk;
}

} // namespace

void ChoiceView::setWindow(UserInterfaceStyle style) {
    window_ = makeDesk(style);
    picture_->addSubview(window_);
}

void ChoiceView::setBothWindows() {
    setWindow(UserInterfaceStyle::Light);
    night_ = makeDesk(UserInterfaceStyle::Dark);
    picture_->addSubview(night_);
}

void ChoiceView::setButton(double scale) {
    if (!button_) {
        button_ = makeLabel(buttonText, FontWeight::Medium, Color::white());
        button_->setText(tr("Open"));
        button_->setTextAlignment(TextAlignment::Center);
        button_->setClipsToBounds(true);
        picture_->setBackgroundColor(Color::tertiarySystemFill());
        picture_->addSubview(button_);
    }
    buttonScale_ = scale;
    button_->setFont(Font::systemFont(buttonText * scale, FontWeight::Medium));
    button_->setBackgroundColor(accentColor());
    button_->layer()->setCornerRadius(buttonSize.height * scale / 2);
    setNeedsLayout();
}

void ChoiceView::setQuiet() {
    isQuiet_ = true;
    stateDidChange();
}

void ChoiceView::stateDidChange() {
    Control::stateDidChange();
    if (ring_) {
        ring_->setHidden(!isSelected());
        ring_->setStroke(isQuiet_ ? Color::label().withAlphaComponent(0.2F) : accentColor());
        picture_->setAlpha(isHighlighted() ? 0.7F : 1);
        if (name_) {
            const bool isBold = isSelected() && !namesOnlyChosen_ && !isQuiet_;
            name_->setHidden(namesOnlyChosen_ && !isSelected());
            name_->setFont(Font::systemFont(nameSize, isBold ? FontWeight::Semibold : FontWeight::Regular));
            name_->setTextColor(isBold || isQuiet_ ? Color::label() : Color::secondaryLabel());
        }
        setAccessibilityValue(isSelected() ? std::optional<std::string>(tr("Selected")) : std::nullopt);
    }
}

void ChoiceView::layoutSubviews() {
    Control::layoutSubviews();
    const auto size = bounds().size;
    const double height = size.height - (name_ ? nameHeight : 0);
    // The ring has its room around the picture.
    ring_->setFrame({0, 0, size.width, height});
    // A dot has a little room before it.
    const double inset = ringWidth + (namesOnlyChosen_ ? 1.5 : 0.5);
    const Rect inside{inset, inset, size.width - 2 * inset, std::max(0.0, height - 2 * inset)};
    picture_->setFrame(inside);
    if (window_) {
        const double half = inside.size.width / 2;
        window_->setFrame({0, 0, inside.size.width, inside.size.height});
        if (night_) {
            night_->setFrame({half, 0, half, inside.size.height});
        }
    }
    if (button_) {
        const Size own{buttonSize.width * buttonScale_, buttonSize.height * buttonScale_};
        button_->setFrame(
            {(inside.size.width - own.width) / 2,
             (inside.size.height - own.height) / 2,
             own.width,
             own.height}
        );
    }
    if (name_) {
        const double beyond = namesOnlyChosen_ ? size.width : 0;
        name_->setFrame({-beyond, height, size.width + 2 * beyond, nameHeight});
    }
}

std::shared_ptr<ChoiceGrid>
ChoiceGrid::create(const Layout &layout, std::function<void(size_t index)> choose) {
    std::shared_ptr<ChoiceGrid> grid(new ChoiceGrid());
    grid->layout_ = layout;
    grid->choose_ = std::move(choose);
    return grid;
}

void ChoiceGrid::setChoices(const std::vector<std::shared_ptr<ChoiceView>> &choices) {
    for (const auto &old : choices_) {
        old->removeFromSuperview();
    }
    choices_ = choices;
    for (size_t index = 0; index < choices.size(); ++index) {
        choices[index]->addAction(
            [this, index](const auto &) { choose_(index); }, ControlEvent::TouchUpInside
        );
        addSubview(choices[index]);
    }
    setNeedsLayout();
}

void ChoiceGrid::setChosen(std::optional<size_t> index) {
    for (size_t each = 0; each < choices_.size(); ++each) {
        choices_[each]->setSelected(each == index);
    }
}

ChoiceGrid::Cells ChoiceGrid::cells(double width) const {
    const auto &[least, gap, grows, isTight, margin] = layout_;
    const double room = std::max(1.0, width - (isTight ? 0 : 2 * margin));
    const auto fitting = static_cast<size_t>(std::max(1.0, std::floor((room + gap) / (least.width + gap))));
    const size_t columns = grows ? fitting : std::min(fitting, std::max<size_t>(choices_.size(), 1));
    const double wide =
        grows ? (room - gap * static_cast<double>(columns - 1)) / static_cast<double>(columns) : least.width;
    return {columns, {wide, grows ? least.height * wide / least.width : least.height}};
}

Size ChoiceGrid::sizeThatFits(Size available) const {
    const auto [columns, size] = cells(available.width);
    const auto rows = static_cast<double>((choices_.size() + columns - 1) / columns);
    const double height = std::max(0.0, rows * (size.height + layout_.gap) - layout_.gap);
    if (layout_.isTight) {
        return {static_cast<double>(columns) * (size.width + layout_.gap) - layout_.gap, height};
    }
    return {available.width, 2 * layout_.margin + height};
}

void ChoiceGrid::layoutSubviews() {
    View::layoutSubviews();
    const auto [columns, size] = cells(bounds().size.width);
    const auto count = static_cast<double>(columns);
    const double left = (bounds().size.width - count * size.width - (count - 1) * layout_.gap) / 2;
    for (size_t index = 0; index < choices_.size(); ++index) {
        choices_[index]->setFrame(
            {left + static_cast<double>(index % columns) * (size.width + layout_.gap),
             (layout_.isTight ? 0 : layout_.margin) +
                 static_cast<double>(index / columns) * (size.height + layout_.gap),
             size.width,
             size.height}
        );
    }
}

std::shared_ptr<SliderPair> SliderPair::create(Half first, Half second, bool isLow) {
    std::shared_ptr<SliderPair> pair(new SliderPair);
    pair->isLow_ = isLow;
    for (Half *half : {&first, &second}) {
        Column column{makeLabel(13, FontWeight::Regular, Color::label())};
        column.title->setText(half->title);
        column.slider = SliderRow::plain(half->title, std::move(half->changed));
        column.slider->setForForm(half->marks, half->stopsAtMarks);
        pair->addSubview(column.title);
        pair->addSubview(column.slider);
        for (const auto &[name, part] : half->names) {
            const auto label = makeLabel(endNameSize, FontWeight::Regular, Color::label());
            label->setText(name);
            pair->addSubview(label);
            column.names.emplace_back(label, part);
        }
        pair->columns_.push_back(std::move(column));
    }
    return pair;
}

void SliderPair::setValues(double first, double second) {
    columns_[0].slider->setValue(first);
    columns_[1].slider->setValue(second);
}

Size SliderPair::sizeThatFits(Size available) const {
    return {available.width, pairHeight - (isLow_ ? lowPair : 0)};
}

void SliderPair::layoutSubviews() {
    View::layoutSubviews();
    const double gap = isLow_ ? lowPairGap : pairGap;
    const double up = isLow_ ? lowPair : 0;
    const double room = std::max(0.0, bounds().size.width - 2 * tallInset - gap);
    double width = room * (isLow_ ? lowPairPart : 0.5);
    double left = tallInset;
    for (const Column &column : columns_) {
        column.title->setFrame({left, tallInset, width, 16});
        column.slider->setFrame({left, pairSlider - 12 - up, width, 24});
        // A name that is long in another language moves the next one.
        double taken = 0;
        for (const auto &[label, part] : column.names) {
            const double wide = std::ceil(label->sizeThatFits({}).width);
            // Under the thumb, and no further than the track.
            const double middle = pairThumb / 2 + part * (width - pairThumb);
            const double start =
                std::max(taken, std::clamp(middle - wide / 2, 0.0, std::max(0.0, width - wide)));
            label->setFrame({left + (part > 0 ? start : 0), pairNames - up, wide, 13});
            taken = start + wide + 8;
        }
        left += width + gap;
        width = room - width;
    }
}

class PickList::RowView final : public morphglass::Control {
    public:
    explicit RowView(const Row &row, double size) : hasKind_(!row.kind.empty()) {
        title_->setFont(Font::systemFont(size));
        kind_->setFont(Font::systemFont(size));
        title_->setText(row.title);
        kind_->setText(row.kind);
        setIsAccessibilityElement(true);
        setAccessibilityLabel(row.kind.empty() ? row.title : row.title + ", " + row.kind);
    }

    void build() {
        line_->setBackgroundColor(Color::label().withAlphaComponent(0.06F));
        for (const auto &view :
             {std::static_pointer_cast<View>(title_), std::static_pointer_cast<View>(kind_), line_}) {
            view->setUserInteractionEnabled(false);
            addSubview(view);
        }
    }

    void show(const Color &ground, bool isChosen, bool hasLine) {
        setBackgroundColor(ground);
        // In a table it goes from edge to edge.
        layer()->setCornerRadius(hasKind_ ? 0 : 6);
        line_->setHidden(!hasLine);
        setAccessibilityTraits(
            isChosen ? AccessibilityTraits::Button | AccessibilityTraits::Selected
                     : AccessibilityTraits::Button
        );
    }

    protected:
    void layoutSubviews() override {
        morphglass::Control::layoutSubviews();
        const auto size = bounds().size;
        const double second = hasKind_ ? size.width * 0.655 : size.width;
        title_->setFrame({tallInset, 0, std::max(0.0, second - 2 * tallInset), size.height});
        kind_->setFrame({second, 0, std::max(0.0, size.width - second - tallInset), size.height});
        line_->setFrame({tallInset, size.height - 0.5, std::max(0.0, size.width - 2 * tallInset), 0.5});
    }

    private:
    const bool hasKind_;
    const std::shared_ptr<Label> title_ = makeLabel(13, FontWeight::Regular, Color::label());
    const std::shared_ptr<Label> kind_ = makeLabel(13, FontWeight::Regular, Color::label());
    const std::shared_ptr<View> line_ = std::make_shared<View>();
};

std::shared_ptr<PickList>
PickList::create(std::optional<Row> head, std::function<void(size_t index)> choose) {
    std::shared_ptr<PickList> list(new PickList);
    list->choose_ = std::move(choose);
    if (head) {
        list->head_ = std::make_shared<RowView>(*head, 11);
        list->head_->build();
        list->head_->show(Color::label().withAlphaComponent(0.05F), false, false);
        list->head_->setUserInteractionEnabled(false);
        list->addSubview(list->head_);
    }
    return list;
}

namespace {
Color chosenRowColor() {
    return Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark
                   ? Color::white().withAlphaComponent(0.25F)
                   : Color::black().withAlphaComponent(0.1F);
    });
}
} // namespace

void PickList::setRows(std::vector<Row> rows, std::optional<size_t> chosen) {
    if (rows != rows_) {
        rows_ = std::move(rows);
        for (const auto &view : std::exchange(views_, {})) {
            view->removeFromSuperview();
        }
        for (size_t index = 0; index < rows_.size(); ++index) {
            const auto view = std::make_shared<RowView>(rows_[index], 13);
            view->build();
            view->addAction([this, index](const auto &) { choose_(index); }, ControlEvent::TouchUpInside);
            addSubview(view);
            views_.push_back(view);
        }
        invalidateIntrinsicContentSize();
        setNeedsLayout();
    }
    chosen_ = chosen;
    for (size_t index = 0; index < views_.size(); ++index) {
        const bool isStripe = head_ && index % 2 == 0;
        views_[index]->show(
            index == chosen_ ? chosenRowColor()
            : isStripe       ? Color::label().withAlphaComponent(0.03F)
                             : Color::clear(),
            index == chosen_,
            // Not beside the one that is filled.
            !head_ && index + 1 < views_.size() && index != chosen_ && index + 1 != chosen_
        );
    }
}

Size PickList::sizeThatFits(Size available) const {
    const double rows = static_cast<double>(rows_.size() + (head_ ? 1 : 0)) * pickHeight;
    return {available.width, rows + (head_ ? 0 : 2 * tallInset)};
}

void PickList::layoutSubviews() {
    View::layoutSubviews();
    const double inset = head_ ? 0 : tallInset;
    const double width = std::max(0.0, bounds().size.width - 2 * inset);
    double top = inset;
    if (head_) {
        head_->setFrame({0, 0, width, pickHeight});
        top += pickHeight;
    }
    for (const auto &view : views_) {
        view->setFrame({inset, top, width, pickHeight});
        top += pickHeight;
    }
}

std::shared_ptr<ComputerView> ComputerView::create() {
    std::shared_ptr<ComputerView> view(new ComputerView);
    view->setUserInteractionEnabled(false);
    view->shadow_ = ShapeView::create(
        Shape::ellipse(),
        Gradient::elliptical({{Color::black().withAlphaComponent(0.45F), 0}, {Color::black().withAlphaComponent(0), 1}})
    );
    view->foot_ = ShapeView::create(Shape::ellipse(), Color(0.86F, 0.86F, 0.87F));
    view->foot_->setStroke(Color(0.35F, 0.35F, 0.36F));
    // Of metal, which is darker where it turns away at its sides.
    view->base_ = ShapeView::create(
        Shape::rectangle(),
        Gradient::linear(
            {{Color(0.46F, 0.47F, 0.49F), 0},
             {Color(0.86F, 0.87F, 0.89F), 0.05},
             {Color(0.77F, 0.78F, 0.8F), 0.5},
             {Color(0.86F, 0.87F, 0.89F), 0.95},
             {Color(0.46F, 0.47F, 0.49F), 1}},
            {0, 0.5},
            {1, 0.5}
        )
    );
    view->turn_ = ShapeView::create(
        Shape::rectangle(),
        Gradient::linear(
            {{Color::white().withAlphaComponent(0.55F), 0},
             {Color::white().withAlphaComponent(0), 0.3},
             {Color::black().withAlphaComponent(0), 0.45},
             {Color::black().withAlphaComponent(0.4F), 1}}
        )
    );
    view->notch_ = ShapeView::create(
        Shape::rectangle(),
        Gradient::linear({{Color(0.42F, 0.43F, 0.45F), 0}, {Color(0.66F, 0.67F, 0.69F), 1}})
    );
    view->frame_ = ShapeView::create(Shape::rectangle(), Color(0.03F, 0.03F, 0.035F));
    view->frame_->setStroke(
        Gradient::linear({{Color(0.74F, 0.75F, 0.77F), 0}, {Color(0.4F, 0.41F, 0.43F), 1}})
    );
    view->picture_ = makePicture();
    view->picture_->setBackgroundColor(Color::black());
    view->picture_->setClipsToBounds(true);
    view->shine_ = GradientView::create(
        Gradient::linear(
            {{Color::white().withAlphaComponent(0.16F), 0},
             {Color::white().withAlphaComponent(0.03F), 0.42},
             {Color::white().withAlphaComponent(0), 0.43}},
            {0, 0},
            {1, 1}
        )
    );
    for (const auto &each :
         {std::static_pointer_cast<View>(view->shadow_),
          std::static_pointer_cast<View>(view->foot_),
          std::static_pointer_cast<View>(view->frame_),
          std::static_pointer_cast<View>(view->base_),
          std::static_pointer_cast<View>(view->turn_),
          std::static_pointer_cast<View>(view->notch_)}) {
        view->addSubview(each);
    }
    view->frame_->addSubview(view->picture_);
    view->picture_->addSubview(view->shine_);
    return view;
}

void ComputerView::update(const SettingsState &state) {
    const auto *wallpaper = state.wallpaper();
    picture_->setImage(wallpaper ? wallpaper->small : nullptr);
    // shortcut: a computer with a battery is a laptop; ask the system for its kind when one is not.
    isLaptop_ = state.battery.isPresent;
    foot_->setHidden(isLaptop_);
    for (const auto &part : {base_, turn_, notch_}) {
        part->setHidden(!isLaptop_);
    }
    setNeedsLayout();
}

Size ComputerView::sizeThatFits(Size) const {
    return computerSize;
}

void ComputerView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    // All of it grows with the room that it has.
    const double one = size.width / computerSize.width;
    const double side = isLaptop_ ? 10 * one : 4 * one;
    const double bottom = size.height - (isLaptop_ ? 9 : 7) * one;
    const double width = size.width - 2 * side;
    frame_->setFrame({side, 0, width, bottom});
    const double round = (isLaptop_ ? 4.5 : 3) * one;
    const double low = isLaptop_ ? one : round;
    frame_->setShape(Shape::unevenRoundedRectangle({round, low, low, round}));
    frame_->setStrokeStyle({.lineWidth = 0.6 * one, .isInside = true});
    const double edge = 2.2 * one;
    picture_->setFrame({edge, edge, width - 2 * edge, bottom - edge - (isLaptop_ ? 3 : 2.2) * one});
    picture_->layer()->setCornerRadius(round - 0.6 * edge);
    shine_->setFrame(picture_->bounds());
    foot_->setFrame({size.width / 2 - 20 * one, bottom - 3 * one, 40 * one, 7 * one});
    const Rect base{0, bottom, size.width, 4.6 * one};
    const auto bottomOf = [one](double top, double under) {
        return Shape::unevenRoundedRectangle({top * one, under * one, under * one, top * one});
    };
    for (const auto &part : {base_, turn_}) {
        part->setFrame(base);
        part->setShape(bottomOf(0.6, 3.6));
    }
    notch_->setFrame({size.width / 2 - 9 * one, bottom, 18 * one, 1.5 * one});
    notch_->setShape(bottomOf(0, 1.3));
    const double under = isLaptop_ ? 104 * one : 52 * one;
    shadow_->setFrame({(size.width - under) / 2, size.height - 7.5 * one, under, 7.5 * one});
}

std::shared_ptr<ScreenTop> ScreenTop::create() {
    std::shared_ptr<ScreenTop> view(new ScreenTop);
    view->computer_ = ComputerView::create();
    view->name_ = makeLabel(13, FontWeight::Bold, Color::label());
    view->name_->setTextAlignment(TextAlignment::Center);
    view->addSubview(view->computer_);
    view->addSubview(view->name_);
    return view;
}

void ScreenTop::update(const SettingsState &state) {
    computer_->update(state);
    // "eDP-1" is the one that is a part of the computer.
    const std::string name = state.screen ? state.screen->name : "";
    name_->setText(name.empty() || name.starts_with("eDP") ? tr("Built-in Display") : name);
}

Size ScreenTop::sizeThatFits(Size available) const {
    return {available.width, screenTop + screenSize.height + 32};
}

void ScreenTop::layoutSubviews() {
    View::layoutSubviews();
    const double width = bounds().size.width;
    computer_->setFrame({(width - screenSize.width) / 2, screenTop, screenSize.width, screenSize.height});
    name_->setFrame({0, screenTop + screenSize.height + 6, width, 17});
}

std::shared_ptr<WallpaperTop> WallpaperTop::create(std::function<void()> openFolder) {
    std::shared_ptr<WallpaperTop> view(new WallpaperTop);
    view->picture_ = makePicture();
    view->picture_->layer()->setCornerRadius(5);
    view->card_ = std::make_shared<View>();
    view->card_->setBackgroundColor(MenuController::formCardColor(false));
    view->card_->layer()->setCornerRadius(10);
    view->cardLine_ = std::make_shared<View>();
    view->line_ = std::make_shared<View>();
    for (const auto &line : {view->cardLine_, view->line_}) {
        line->setBackgroundColor(Color::label().withAlphaComponent(0.1F));
    }
    view->name_ = makeLabel(13, FontWeight::Regular, Color::label());
    view->folder_ = makeLabel(13, FontWeight::Regular, Color::label());
    view->folder_->setText(tr("Folder"));
    view->kind_ = makeLabel(13, FontWeight::Regular, Color::secondaryLabel());
    view->path_ = makeLabel(13, FontWeight::Regular, Color::secondaryLabel());
    view->path_->setLineBreakMode(LineBreakMode::TruncatingMiddle);
    for (const auto &label : {view->kind_, view->path_}) {
        label->setTextAlignment(TextAlignment::Right);
    }
    view->button_ = makePushButton(tr("Open Folder…"), std::move(openFolder));
    view->addSubview(view->picture_);
    view->addSubview(view->card_);
    for (const auto &each : {view->name_, view->kind_, view->folder_, view->path_}) {
        view->card_->addSubview(each);
    }
    view->card_->addSubview(view->cardLine_);
    view->addSubview(view->button_);
    view->addSubview(view->line_);
    return view;
}

void WallpaperTop::update(const SettingsState &state) {
    const auto *wallpaper = state.wallpaper();
    picture_->setImage(wallpaper ? wallpaper->small : nullptr);
    name_->setText(wallpaper ? wallpaper->name : tr("None"));
    kind_->setText(!wallpaper ? "" : wallpaper->video.empty() ? tr("Fill Screen") : tr("Dynamic"));
    std::string path = wallpaperFolder().string();
    if (const char *home = std::getenv("HOME"); home && *home && path.starts_with(home)) {
        path.replace(0, std::string_view(home).size(), "~");
    }
    path_->setText(path);
    setNeedsLayout();
}

Size WallpaperTop::sizeThatFits(Size available) const {
    return {available.width, 165};
}

void WallpaperTop::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    picture_->setFrame({16, 16, 160, 100});
    const double width = std::max(0.0, size.width - 186 - 16);
    card_->setFrame({186, 16, width, 75});
    cardLine_->setFrame({tallInset, 37, std::max(0.0, width - 2 * tallInset), 0.5});
    double top = 10;
    for (const auto &[name, value] : {std::pair(name_, kind_), std::pair(folder_, path_)}) {
        const double wide =
            std::min(std::ceil(name->sizeThatFits({}).width), std::max(0.0, width - 2 * tallInset));
        name->setFrame({tallInset, top, wide, 17});
        value->setFrame({tallInset + wide + 8, top, std::max(0.0, width - 2 * tallInset - wide - 8), 17});
        top += 37.5;
    }
    const double button = std::ceil(button_->sizeThatFits({}).width);
    button_->setFrame({size.width - 16 - button, 124, button, 24});
    line_->setFrame({0, size.height - 0.5, size.width, 0.5});
}

std::shared_ptr<ControlsCard> ControlsCard::create(std::function<void()> edit) {
    std::shared_ptr<ControlsCard> card(new ControlsCard);
    card->setClipsToBounds(true);
    card->layer()->setCornerRadius(13);
    card->drawing_ = std::make_shared<View>();
    card->drawing_->setUserInteractionEnabled(false);
    card->drawing_->setAccessibilityElementsHidden(true);
    const Color solid = Color::label().withAlphaComponent(0.1F);
    const Color light = Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark
                   ? Color::black().withAlphaComponent(0.3F)
                   : Color::white().withAlphaComponent(0.75F);
    });
    const auto put = [&](const Rect &frame, double radius, const Color &color) {
        const auto view = std::make_shared<View>();
        view->setBackgroundColor(color);
        view->layer()->setCornerRadius(radius);
        view->setFrame(frame);
        card->drawing_->addSubview(view);
    };
    // From the left of the drawing: a header that comes out of nothing, and under it the controls.
    const auto header = GradientView::create(
        Gradient::linear(
            {{Color::label().withAlphaComponent(0), 0}, {solid, 0.25}, {solid, 1}}, {0, 0.5}, {1, 0.5}
        )
    );
    header->setFrame({0, 0, drawingWidth, 9.5});
    card->drawing_->addSubview(header);
    for (int dot = 0; dot < 7; ++dot) {
        put({88.5 + dot * 9.5, 2.25, 5, 5}, 2.5, light);
    }
    put({155.5, 3.25, 27, 3}, 1.5, light);
    for (const double top : {12.5, 52.5}) {
        put({107, top, 37.7, 18}, 9, solid);
        put({110.5, top + 3.75, 10.5, 10.5}, 5.25, light);
        put({124, top + 6, 9.5, 2}, 1, light);
        put({124, top + 10, 14.5, 2}, 1, light);
    }
    for (const auto &[left, top] : {std::pair(107.0, 32.5), {127.0, 32.5}, {147.0, 52.5}, {167.0, 52.5}}) {
        put({left, top, 17.7, 18}, 8.85, solid);
    }
    put({147, 12.5, 37.7, 38}, 8, solid);
    put({150.5, 16.5, 13.2, 13.2}, 3.5, light);
    for (const auto &[top, width] : {std::pair(18.5, 10.0), {22.3, 12.5}, {26.1, 10.0}}) {
        put({166.5, top, width, 2}, 1, light);
    }
    put({107, 72.5, 77.7, 18}, 8, solid);
    card->text_ = makeLabel(11, FontWeight::Regular, Color::secondaryLabel());
    card->text_->setNumberOfLines(2);
    card->text_->setText(tr("The controls can be in the Control Center and in the menu bar."));
    card->button_ = makePushButton(tr("Edit Controls…"), std::move(edit));
    card->addSubview(card->drawing_);
    card->addSubview(card->text_);
    card->addSubview(card->button_);
    return card;
}

Size ControlsCard::sizeThatFits(Size available) const {
    return {available.width, 79};
}

void ControlsCard::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    drawing_->setFrame({size.width - drawingWidth, 0, drawingWidth, size.height});
    text_->setFrame({tallInset, 10, std::max(0.0, std::min(255.0, size.width - 110)), 28});
    button_->setFrame({tallInset, 45, std::ceil(button_->sizeThatFits({}).width), 24});
}

std::shared_ptr<ComputerHeader> ComputerHeader::create() {
    std::shared_ptr<ComputerHeader> view(new ComputerHeader);
    view->computer_ = ComputerView::create();
    view->name_ = makeLabel(26, FontWeight::Bold, Color::label());
    view->name_->setTextAlignment(TextAlignment::Center);
    view->addSubview(view->computer_);
    view->addSubview(view->name_);
    return view;
}

void ComputerHeader::update(const SettingsState &state) {
    computer_->update(state);
    name_->setText(state.computer.name);
}

Size ComputerHeader::sizeThatFits(Size available) const {
    return {available.width, 181};
}

void ComputerHeader::layoutSubviews() {
    View::layoutSubviews();
    const double width = bounds().size.width;
    computer_->setFrame({(width - 138) / 2, 42, 138, 138 * computerSize.height / computerSize.width});
    name_->setFrame({0, 140, width, 32});
}

} // namespace dewmorph
