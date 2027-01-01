//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/SettingsViews.h"
#include "Appearance/Accent.h"
#include "Language/Language.h"
#include "Morphglass/Views/ControlTile/ControlTile.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ProgressView/ProgressView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/TimelineView/TimelineView.h"
#include "Status/Clock.h"
#include "Status/StatusIcons.h"
#include <algorithm>
#include <cmath>
#include <ranges>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Rect;
using lightmorph::Size;

// Of the kit's tile.
constexpr double tileRadius = 32;
constexpr double ringWidth = 2.5;
constexpr double nameHeight = 22;
constexpr double nameSize = 11;
constexpr Size buttonSize{62, 28};
constexpr double buttonText = 13;
constexpr double gridMargin = 8;
// Of the small screen, which is a tenth of a usual one.
constexpr Size screenSize{288, 180};
constexpr double screenRadius = 12;
constexpr double screenMargin = 10;
constexpr double barHeight = 12;
constexpr double barMargin = 6;
constexpr double barText = 6.5;
constexpr double barSymbol = 7.5;
constexpr double barGap = 5;
constexpr double batteryScale = 0.5;
constexpr Size bannerSize{96, 26};
constexpr double bannerRadius = 8;
constexpr double lockTimeSize = 34;
constexpr double lockDateSize = 8;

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

} // namespace

std::shared_ptr<PaneTile> PaneTile::create(const PaneLook &look, std::function<void()> open) {
    std::shared_ptr<PaneTile> view(new PaneTile(look));
    if (look.pane == Pane::Wallpaper) {
        view->picture_ = makePicture();
        view->picture_->layer()->setCornerRadius(tileRadius);
        view->addSubview(view->picture_);
        // For the words to be read over any picture.
        view->shade_ = GradientView::create(
            Gradient::linear(
                {{Color::black().withAlphaComponent(0.6), 0}, {Color::clear(), 0.8}}, {0, 0.5}, {1, 0.5}
            )
        );
        view->shade_->setClipsToBounds(true);
        view->shade_->layer()->setCornerRadius(tileRadius);
        view->shade_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        view->addSubview(view->shade_);
    }
    const auto tile = ControlTile::create(look.symbol, look.title, ControlTileSize::Large);
    tile->setShowsGlass(false);
    if (look.pane == Pane::Wallpaper) {
        tile->setFillColor(Color::clear(), Color::white().withAlphaComponent(0.08));
    } else {
        tile->setFillColor(MenuController::formCardColor(false), MenuController::formCardColor(true));
        tile->setOverrideUserInterfaceStyle(UserInterfaceStyle::Unspecified);
    }
    tile->setOnTintColor(look.color);
    tile->setOn(true);
    // It is colored as one that is on, and a press only opens it.
    tile->addAction(
        [weak = std::weak_ptr(tile), open = std::move(open)](const auto &) {
            if (const auto tile = weak.lock()) {
                tile->setOn(!tile->isOn());
            }
            open();
        },
        ControlEvent::ValueChanged
    );
    tile->setAccessibilityTraits(AccessibilityTraits::Button);
    view->tile_ = tile;
    view->addSubview(tile);
    return view;
}

void PaneTile::update(const SettingsState &state) {
    const std::string text = stateText(look_.pane, state);
    if (tile_->subtitle() != text) {
        tile_->setSubtitle(text);
        tile_->setAccessibilityValue(text);
    }
    tile_->setOn(
        look_.pane == Pane::WiFi        ? state.network.isOn
        : look_.pane == Pane::Bluetooth ? state.bluetooth.isOn
                                        : true,
        true
    );
    if (picture_) {
        const auto *wallpaper = state.wallpaper();
        picture_->setImage(wallpaper ? wallpaper->small : nullptr);
    }
}

void PaneTile::layoutSubviews() {
    View::layoutSubviews();
    tile_->setFrame(bounds());
    if (picture_) {
        picture_->setFrame(bounds());
        shade_->setFrame(bounds());
    }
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

std::vector<TilePlace> placeTiles(const std::vector<bool> &areWide, size_t columns) {
    std::vector<bool> taken;
    const auto isFree = [&](size_t cell) { return cell >= taken.size() || !taken[cell]; };
    std::vector<TilePlace> places;
    for (const bool isWide : areWide) {
        const size_t width = isWide && columns > 1 ? 2 : 1;
        size_t cell = 0;
        while (!isFree(cell) || (width == 2 && (cell % columns == columns - 1 || !isFree(cell + 1)))) {
            ++cell;
        }
        taken.resize(std::max(taken.size(), cell + width));
        std::fill_n(taken.begin() + static_cast<std::ptrdiff_t>(cell), width, true);
        places.push_back({.column = cell % columns, .row = cell / columns, .width = width});
    }
    return places;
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

void ChoiceView::setColor(const Color &color) {
    picture_->setBackgroundColor(color);
}

namespace {

std::shared_ptr<View> makeWindow(UserInterfaceStyle style, double radius) {
    const auto window = std::make_shared<View>();
    window->setUserInteractionEnabled(false);
    window->setOverrideUserInterfaceStyle(style);
    window->setBackgroundColor(Color::systemBackground().withAlphaComponent(0.85));
    window->layer()->setCornerRadius(radius);
    const auto card = std::make_shared<View>();
    card->setBackgroundColor(Color::label().withAlphaComponent(0.18));
    card->layer()->setCornerRadius(2);
    card->setFrame({8, 8, 30, 5});
    window->addSubview(card);
    return window;
}

} // namespace

void ChoiceView::setWindow(UserInterfaceStyle style) {
    window_ = makeWindow(style, radius_ / 2);
    picture_->addSubview(window_);
}

void ChoiceView::setBothWindows() {
    setWindow(UserInterfaceStyle::Light);
    night_ = std::make_shared<View>();
    night_->setUserInteractionEnabled(false);
    night_->setClipsToBounds(true);
    night_->setBackgroundColor(Color::black().withAlphaComponent(0.35));
    nightWindow_ = makeWindow(UserInterfaceStyle::Dark, radius_ / 2);
    night_->addSubview(nightWindow_);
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

void ChoiceView::stateDidChange() {
    Control::stateDidChange();
    if (ring_) {
        ring_->setHidden(!isSelected());
        ring_->setStroke(accentColor());
        picture_->setAlpha(isHighlighted() ? 0.7F : 1);
        setAccessibilityValue(isSelected() ? std::optional<std::string>(tr("Selected")) : std::nullopt);
    }
}

void ChoiceView::layoutSubviews() {
    Control::layoutSubviews();
    const auto size = bounds().size;
    const double height = size.height - (name_ ? nameHeight : 0);
    // The ring has its room around the picture.
    ring_->setFrame({0, 0, size.width, height});
    const Rect inside{
        2 * ringWidth, 2 * ringWidth, size.width - 4 * ringWidth, std::max(0.0, height - 4 * ringWidth)
    };
    picture_->setFrame(inside);
    if (window_) {
        Rect frame{
            inside.size.width * 0.22,
            inside.size.height * 0.3,
            inside.size.width * 0.78,
            inside.size.height * 0.8
        };
        window_->setFrame(frame);
        if (night_) {
            const double half = inside.size.width * 0.61;
            night_->setFrame({half, 0, inside.size.width - half, inside.size.height});
            frame.origin.x -= half;
            nightWindow_->setFrame(frame);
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
        name_->setFrame({0, height, size.width, nameHeight});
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
    const double room = std::max(1.0, width - 2 * gridMargin);
    const auto &[least, gap, grows] = layout_;
    const auto fitting = static_cast<size_t>(std::max(1.0, std::floor((room + gap) / (least.width + gap))));
    const size_t columns = grows ? fitting : std::min(fitting, std::max<size_t>(choices_.size(), 1));
    const double wide =
        grows ? (room - gap * static_cast<double>(columns - 1)) / static_cast<double>(columns) : least.width;
    return {columns, {wide, grows ? least.height * wide / least.width : least.height}};
}

Size ChoiceGrid::sizeThatFits(Size available) const {
    const auto [columns, size] = cells(available.width);
    const auto rows = static_cast<double>((choices_.size() + columns - 1) / columns);
    return {
        available.width, 2 * gridMargin + std::max(0.0, rows * (size.height + layout_.gap) - layout_.gap)
    };
}

void ChoiceGrid::layoutSubviews() {
    View::layoutSubviews();
    const auto [columns, size] = cells(bounds().size.width);
    const auto count = static_cast<double>(columns);
    const double left = (bounds().size.width - count * size.width - (count - 1) * layout_.gap) / 2;
    for (size_t index = 0; index < choices_.size(); ++index) {
        choices_[index]->setFrame(
            {left + static_cast<double>(index % columns) * (size.width + layout_.gap),
             gridMargin + static_cast<double>(index / columns) * (size.height + layout_.gap),
             size.width,
             size.height}
        );
    }
}

std::shared_ptr<ScreenPreview> ScreenPreview::create(Shows shows) {
    std::shared_ptr<ScreenPreview> view(new ScreenPreview(shows));
    view->setUserInteractionEnabled(false);
    view->setAccessibilityElementsHidden(true);
    view->screen_ = std::make_shared<View>();
    view->screen_->setClipsToBounds(true);
    view->screen_->layer()->setCornerRadius(screenRadius);
    view->screen_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    view->addSubview(view->screen_);
    view->picture_ = makePicture();
    view->screen_->addSubview(view->picture_);
    const bool isLock = shows == Shows::Lock;
    view->time_ = isLock
                      ? makeLabel(lockTimeSize, FontWeight::Semibold, Color::white().withAlphaComponent(0.85))
                      : makeLabel(barText, FontWeight::Medium, Color::white());
    view->time_->setTextAlignment(isLock ? TextAlignment::Center : TextAlignment::Right);
    view->clock_ = TimelineView::create(
        TimelineSchedule::everyMinute(), view->time_, [self = view.get(), isLock](TimelineView::Date) {
            const auto now = currentCalendarDate();
            const Appearance &looks = self->appearance_;
            self->time_->setText(
                isLock ? faceText(now, self->dates_)
                       : clockText(now, self->dates_, looks.showsDate, looks.showsSeconds)
            );
            if (self->date_) {
                self->date_->setText(dateText(now, self->dates_));
            }
            self->setNeedsLayout();
        }
    );
    if (isLock) {
        view->date_ = makeLabel(lockDateSize, FontWeight::Medium, Color::white());
        view->date_->setTextAlignment(TextAlignment::Center);
        view->screen_->addSubview(view->date_);
    }
    view->screen_->addSubview(view->clock_);
    if (!isLock) {
        view->battery_ = BatteryIcon::create();
        view->battery_->setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
        view->battery_->setTransform(lightmorph::Transform3D::scale(batteryScale, batteryScale));
        view->screen_->addSubview(view->battery_);
        view->application_ = makeLabel(barText, FontWeight::Bold, Color::white());
        view->application_->setText(tr("Settings"));
        view->screen_->addSubview(view->application_);
    }
    if (shows == Shows::Notification) {
        view->banner_ = std::make_shared<View>();
        view->banner_->setBackgroundColor(Color::systemBackground().withAlphaComponent(0.8));
        view->banner_->layer()->setCornerRadius(bannerRadius);
        view->banner_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        const auto icon = std::make_shared<View>();
        icon->setBackgroundColor(accentColor());
        icon->layer()->setCornerRadius(4);
        icon->setFrame({6, 6, 14, 14});
        view->banner_->addSubview(icon);
        const auto title = makeLabel(6.5, FontWeight::Semibold, Color::label());
        title->setText(tr("Messages"));
        title->setFrame({25, 4, 66, 9});
        view->banner_->addSubview(title);
        const auto text = makeLabel(6.5, FontWeight::Regular, Color::secondaryLabel());
        text->setText(tr("See you at eight"));
        text->setFrame({25, 13, 66, 9});
        view->banner_->addSubview(text);
        view->screen_->addSubview(view->banner_);
    }
    for (auto *shade : {&view->warmth_, &view->darkness_}) {
        *shade = std::make_shared<View>();
        view->screen_->addSubview(*shade);
    }
    view->warmth_->setBackgroundColor(Color::systemOrange().withAlphaComponent(0.3));
    view->darkness_->setBackgroundColor(Color::black());
    return view;
}

void ScreenPreview::update(const SettingsState &state) {
    const auto *wallpaper = state.wallpaper();
    picture_->setImage(wallpaper ? wallpaper->small : nullptr);
    warmth_->setHidden(!state.shell.isNightShift);
    // Dimmer, and never black.
    darkness_->setAlpha(static_cast<float>(0.5 * (1 - state.brightness.value_or(1))));
    if (appearance_ != state.appearance || dates_.uses24HourClock != state.appearance.uses24HourClock) {
        appearance_ = state.appearance;
        dates_ = regionalDates();
        clock_->setSchedule(
            appearance_.showsSeconds && shows_ != Shows::Lock
                ? TimelineSchedule::periodic(
                      std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()), 1
                  )
                : TimelineSchedule::everyMinute()
        );
    }
    if (banner_) {
        banner_->setAlpha(state.shell.quiet ? 0 : 1);
    }
    if (shows_ != Shows::Lock) {
        const BatteryState &battery = state.battery;
        battery_->setHidden(!battery.isPresent);
        battery_->setState(battery);
        battery_->setShowsLevel(state.appearance.showsBatteryLevel);
        for (const auto &icon : std::exchange(icons_, {})) {
            icon->removeFromSuperview();
        }
        static const std::map<std::string, const char *> symbols{
            {"media", "music.note"},
            {"screenshot", "camera.fill"},
            {"display", "sun.max.fill"},
            {"sound", "speaker.wave.3.fill"},
            {"focus", "moon.fill"},
            {"night-shift", "sun.horizon.fill"},
            {"dark-mode", "circle.righthalf.filled"},
            {"bluetooth", "bluetooth"},
            {"wifi", "wifi"}
        };
        for (const HeaderPlace &place : wholeHeader(state.shell.layout.header)) {
            const auto symbol = symbols.find(place.name);
            if (!place.isIn || symbol == symbols.end()) {
                continue;
            }
            const auto icon = std::make_shared<ImageView>(
                Image::systemNamed(symbol->second, ImageSymbolConfiguration::withPointSize(barSymbol))
            );
            icon->setTintColor(Color::white());
            // Under the shades.
            screen_->insertSubview(icon, 1);
            icons_.push_back(icon);
        }
    }
    setNeedsLayout();
}

Size ScreenPreview::sizeThatFits(Size available) const {
    return {available.width, screenSize.height + 2 * screenMargin};
}

void ScreenPreview::layoutSubviews() {
    View::layoutSubviews();
    screen_->setFrame(
        {(bounds().size.width - screenSize.width) / 2, screenMargin, screenSize.width, screenSize.height}
    );
    for (const auto &whole : {std::static_pointer_cast<View>(picture_), warmth_, darkness_}) {
        whole->setFrame({0, 0, screenSize.width, screenSize.height});
    }
    if (shows_ == Shows::Lock) {
        date_->setFrame({0, 24, screenSize.width, 12});
        clock_->setFrame({0, 34, screenSize.width, 42});
        return;
    }
    double right = screenSize.width - barMargin;
    const auto place = [&](View &view) {
        const auto fitting = view.sizeThatFits(screenSize);
        right -= fitting.width;
        view.setFrame({right, (barHeight - fitting.height) / 2, fitting.width, fitting.height});
        right -= barGap;
    };
    place(*clock_);
    // As in the header, it is before the Wi-Fi, and here after all of them for the others to move less.
    if (!battery_->isHidden()) {
        const auto whole = battery_->sizeThatFits(screenSize);
        const double width = whole.width * batteryScale;
        battery_->setBounds({0, 0, whole.width, whole.height});
        battery_->setCenter({right - width / 2, barHeight / 2});
        right -= width + barGap;
    }
    const auto name = application_->sizeThatFits(screenSize);
    application_->setFrame({barMargin, (barHeight - name.height) / 2, name.width, name.height});
    for (const auto &icon : icons_ | std::views::reverse) {
        place(*icon);
    }
    if (banner_) {
        banner_->setFrame(
            {screenSize.width - bannerSize.width - barMargin,
             barHeight + 4,
             bannerSize.width,
             bannerSize.height}
        );
    }
}

} // namespace dewmorph
