//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "ControlCenter/ControlCenterController.h"
#include "Appearance/Accent.h"
#include "ControlCenter/SliderRow.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/ContextMenuConfiguration/ContextMenuConfiguration.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ControlTile/ControlTile.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassContainerEffect.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include "Notifications/NotificationCard.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>
#include <tuple>
#include <utility>

namespace dewmorph {
namespace {
using namespace morphglass;

// Measured on the Control Center of macOS 26, as the kit's tiles.
constexpr double tileSide = 64;
constexpr double tileCornerRadius = 32;
constexpr double usualPitch = tileSide + ControlTile::spacing;
constexpr double usualWidth = gridColumns * usualPitch - ControlTile::spacing;
constexpr double usualMargin = 8;
// Around the tiles and between them while they are edited, for what comes out of them: the corner of the
// panel would cut it.
constexpr double editingRoom = 16;
constexpr lightmorph::Point sliderTitle{16, 11};
// Out of the way of what the editing puts at its corner.
constexpr double sliderTitleAside = 8;
constexpr double titleSize = 12;
constexpr double sliderMiddle = 42;
// The button at the end of the sound's, and the room that it leaves.
constexpr double outputsSide = 26;
constexpr double outputsRight = 14;
constexpr double outputsSymbol = 14;
constexpr double outputsRoom = 34;
// It comes between these widths, from that of two places on.
constexpr double outputsStart = 2 * usualPitch;
constexpr double outputsEnd = outputsStart + 50;
// "Edit Controls", as on a Mac, and what is around it.
constexpr lightmorph::Size leastEditSize{94, 24};
constexpr double editMargin = 12;
constexpr lightmorph::Size leastResetSize{64, 24};
constexpr double resetGap = 8;
// Measured on the Control Center of iOS 26 while it is edited, whose tiles are a little larger.
constexpr double badgeSide = 22;
constexpr double badgeSymbol = 10;
// From the corner of its tile to its middle.
constexpr double badgeInset = 7;
constexpr double ringWidth = 3.5;
constexpr float ringAlpha = 0.3F;
constexpr double ringLeast = 0.25;
constexpr double ringDuration = 0.69;
// An arc around the corner of its tile.
constexpr double gripSide = 36;
constexpr double gripThickness = 11;
constexpr double gripRadius = tileCornerRadius + 2;
constexpr double gripStart = 25 * std::numbers::pi / 180;
constexpr double gripEnd = 65 * std::numbers::pi / 180;
// Of what is not there, which cannot be nothing.
constexpr double goneScale = 0.05;
// How far a tile goes with the pointer past the last of its sizes, and how much it resists.
constexpr double mostPast = 12;
constexpr double pastResistance = 40;
// What a size is nearer for being the one it has, so that a pointer between two does not make it tremble.
constexpr double sizeHold = 8;
// From these on a control has its name beside its symbol, and under it.
constexpr double mediumWidth = 90;
constexpr double largeHeight = 104;
// The name is seen between these widths. In less room it would be cut.
constexpr double nameStart = 132;
constexpr double nameEnd = 140;
// Around the height where it changes its place, which is not seen.
constexpr double nameTurn = 24;
// Of the name of a tile that grows by itself, which waits until there is room for it.
constexpr double nameDelay = 0.25;
constexpr double nameFade = 0.2;
constexpr double nameLeave = 0.12;
// Of those that are not in the grid: they come once "Done" is under them, and leave before it goes up.
constexpr double othersDelay = 0.16;
constexpr double othersFade = 0.2;
constexpr double othersLeave = 0.1;
constexpr double othersTitleHeight = 26;
constexpr double captionSize = 11;
constexpr double captionGap = 4;
constexpr double captionHeight = 16;
constexpr double othersSpacing = 8;
// Of the screen, over the panel with the header, and under it.
constexpr double aroundPanel = 48;
constexpr double liftedScale = 1.06;
constexpr double ringsFade = 0.2;
// Who uses the camera or the microphone.
constexpr double captureHeight = 24;
constexpr double captureDisc = 18;
constexpr double captureSymbol = 9;
constexpr double captureGap = 5;
constexpr double capturesGap = 14;

// Of power-profiles-daemon.
constexpr const char *lowPowerMode = "power-saver";

double marginOf(bool isEditing) {
    return isEditing ? editingRoom : usualMargin;
}

double spacingOf(bool isEditing) {
    return isEditing ? editingRoom : ControlTile::spacing;
}

// What a tile has over its glass, which is lighter than that of the panel by itself only in the light style,
// or what it has instead of glass.
Color tileFill(bool isGlass, bool isHighlighted) {
    if (!isGlass) {
        return (isHighlighted ? Color::secondarySystemGroupedBackground() : Color::systemGroupedBackground())
            .withAlphaComponent(MenuController::cardAlpha);
    }
    return Color::dynamic([isHighlighted](const TraitCollection &traits) {
        const bool isDark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
        return Color::white().withAlphaComponent(
            isDark ? (isHighlighted ? 0.17F : 0.1F) : (isHighlighted ? 0.3F : 0)
        );
    });
}

// What is behind what the kit has no tile for, which goes in its content. As the kit's tiles, it takes what
// is behind by itself: in a backdrop group they break while the panel fades.
class Card : public VisualEffectView {
    public:
    explicit Card(bool isGlass)
        : VisualEffectView(isGlass ? GlassEffect::effectWithStyle(GlassEffectStyle::Regular) : nullptr),
          isGlass_(isGlass) {}

    void install(lightmorph::Size size, double cornerRadius = tileCornerRadius) {
        setBounds({0, 0, size.width, size.height});
        setContinuousCornerRadius(cornerRadius);
        surface_->layer()->setCornerRadius(cornerRadius);
        surface_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        surface_->setBackgroundColor(tileFill(isGlass_, false));
        contentView()->addSubview(surface_);
        const auto hover = std::make_shared<HoverGestureRecognizer>();
        hover->addTarget(std::static_pointer_cast<Card>(shared_from_this()), &Card::hover);
        addGestureRecognizer(hover);
    }

    protected:
    void layoutSubviews() override {
        VisualEffectView::layoutSubviews();
        surface_->setFrame({0, 0, bounds().size.width, bounds().size.height});
    }

    private:
    void hover(HoverGestureRecognizer &gesture) {
        const bool isOver =
            gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
        View::animate(0.15, [&] { surface_->setBackgroundColor(tileFill(isGlass_, isOver)); });
    }

    const bool isGlass_;
    const std::shared_ptr<View> surface_ = std::make_shared<View>();
};

// Of the other button of the mouse only: a long press is the beginning of a drag.
class SecondaryMenu final : public ContextMenuInteraction {
    public:
    using ContextMenuInteraction::ContextMenuInteraction;

    protected:
    std::vector<detail::contextMenu::ClickInteractionDriverKind> interactionDrivers() const override {
        return {detail::contextMenu::ClickInteractionDriverKind::SecondaryClick};
    }
};

std::shared_ptr<ImageView> makeSymbol(const char *name, double size, double side, Color color) {
    const auto symbol =
        std::make_shared<ImageView>(Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size)));
    symbol->setTintColor(std::move(color));
    symbol->setContentGravity(lightmorph::ContentGravity::Center);
    symbol->setFrame({0, 0, side, side});
    return symbol;
}

// A drop of glass, or of a color where glass has nothing to show.
std::shared_ptr<VisualEffectView> makeBead(bool isGlass, double side) {
    const auto bead = std::make_shared<VisualEffectView>(
        isGlass ? GlassEffect::effectWithStyle(GlassEffectStyle::Regular) : nullptr
    );
    bead->setBounds({0, 0, side, side});
    bead->setContinuousCornerRadius(side / 2);
    if (!isGlass) {
        bead->setBackgroundColor(Color::tertiarySystemBackground());
    }
    bead->setUserInteractionEnabled(false);
    return bead;
}

// Of one shape. Beads of glass that melt together cost more than all the rest of the panel: each one that
// moves has the kit measure the others again.
std::shared_ptr<View> makeGrip() {
    const auto arc = Shape::custom("grip", [](lightmorph::Rect, const std::vector<double> &) {
        // The middle of the arc is that of the view.
        const double corner = gripSide / 2 - gripRadius / std::numbers::sqrt2;
        lightmorph::Path path;
        constexpr int steps = 16;
        for (int step = 0; step <= steps; ++step) {
            const double angle = std::lerp(gripStart, gripEnd, static_cast<double>(step) / steps);
            const lightmorph::path::Vec2 point{
                corner + gripRadius * std::cos(angle), corner + gripRadius * std::sin(angle)
            };
            step ? path.addLineToPoint(point) : path.moveToPoint(point);
        }
        return path;
    });
    const auto grip = std::make_shared<View>();
    grip->setBounds({0, 0, gripSide, gripSide});
    // The first one is seen around the other, as the edge of the glass.
    for (const auto &[color, width] :
         {std::pair(Color::black().withAlphaComponent(0.1F), gripThickness + 1),
          std::pair(Color::white().withAlphaComponent(0.7F), gripThickness)}) {
        const auto line = ShapeView::create(arc, std::nullopt);
        line->setStroke(color);
        line->setStrokeStyle({.lineWidth = width, .lineCap = lightmorph::path::LineCap::Round});
        line->setFrame({0, 0, gripSide, gripSide});
        grip->addSubview(line);
    }
    return grip;
}

std::shared_ptr<View> findLayer(const View &view, std::string_view name) {
    for (const auto &each : view.subviews()) {
        const auto found = each->layer()->name() == name ? each : findLayer(*each, name);
        if (found) {
            return found;
        }
    }
    return nullptr;
}

// With its own time, also within the animation of all of them, which a spring takes long to end.
AnimationOptions ownTime(AnimationCurve curve) {
    return {curve, 1, false, true, true, true};
}

void comeLater(const std::function<void()> &changes) {
    View::animate(othersFade, othersDelay, ownTime(AnimationCurve::EaseOut), changes);
}

// What is written on the panel cannot stay longer than the panel.
void leaveSoon(const std::function<void()> &changes) {
    View::animate(othersLeave, 0, ownTime(AnimationCurve::EaseIn), changes);
}

lightmorph::Transform3D gone() {
    return lightmorph::Transform3D::scale(goneScale, goneScale);
}

// Under the pointer, between the least and the most that it can be, and a little more.
double held(double length, double least, double most) {
    const double inside = std::clamp(length, least, most);
    const double past = length - inside;
    return inside + mostPast * past / (std::abs(past) + pastResistance);
}

bool contains(lightmorph::Rect frame, lightmorph::Point point) {
    return point.x >= frame.origin.x && point.y >= frame.origin.y &&
           point.x < frame.origin.x + frame.size.width && point.y < frame.origin.y + frame.size.height;
}

} // namespace

// Its title opens what it is about, when there is anything.
class ControlCenterController::SliderTile final : public Card {
    public:
    using Card::Card;

    static std::shared_ptr<SliderTile> create(
        const char *title,
        std::shared_ptr<SliderRow> row,
        bool isGlass,
        const std::function<void()> &open = {}
    ) {
        const auto tile = std::make_shared<SliderTile>(isGlass);
        tile->install({usualWidth, tileSide});
        const auto label = std::make_shared<Label>();
        label->setFont(Font::systemFont(titleSize, FontWeight::Semibold));
        label->setTextColor(Color::label());
        label->setText(title);
        const auto size = label->sizeThatFits({usualWidth, tileSide});
        label->setFrame({sliderTitle.x, sliderTitle.y, size.width, size.height});
        tile->contentView()->addSubview(label);
        tile->label_ = label;
        tile->contentView()->addSubview(row);
        tile->row_ = std::move(row);
        if (open) {
            const auto add = [&](std::string name) {
                const auto button = std::make_shared<Button>();
                button->setAccessibilityLabel(std::move(name));
                button->addAction([open](const auto &) { open(); }, ControlEvent::PrimaryActionTriggered);
                tile->contentView()->addSubview(button);
                return button;
            };
            tile->title_ = add(title);
            const auto outputs = tile->outputs_ = add(tr("Output"));
            outputs->setBackgroundColor(Color::label().withAlphaComponent(0.22));
            outputs->layer()->setCornerRadius(outputsSide / 2);
            outputs->addSubview(makeSymbol("airplay.audio", outputsSymbol, outputsSide, Color::label()));
        }
        return tile;
    }

    void setValue(double value) {
        row_->setValue(value);
    }

    void setEditing(bool isEditing) {
        label_->setTransform(lightmorph::Transform3D::translation(isEditing ? sliderTitleAside : 0, 0));
    }

    protected:
    void layoutSubviews() override {
        Card::layoutSubviews();
        const double width = bounds().size.width;
        // The title opens them too.
        const double shown =
            outputs_ ? std::clamp((width - outputsStart) / (outputsEnd - outputsStart), 0.0, 1.0) : 0;
        const auto fitting = row_->sizeThatFits({width - shown * outputsRoom, tileSide});
        row_->setFrame({0, sliderMiddle - fitting.height / 2, fitting.width, fitting.height});
        if (outputs_) {
            const double top = sliderMiddle - outputsSide / 2;
            title_->setFrame({0, 0, width, top});
            outputs_->setAlpha(static_cast<float>(shown));
            outputs_->setFrame({width - outputsRight - outputsSide, top, outputsSide, outputsSide});
        }
    }

    private:
    std::shared_ptr<Label> label_;
    std::shared_ptr<SliderRow> row_;
    // What opens what it is about.
    std::shared_ptr<Button> title_;
    std::shared_ptr<Button> outputs_;
};

ControlCenterController::ControlCenterController(
    const StatusActions &actions,
    std::function<void()> openWiFi,
    std::function<void()> openBluetooth,
    const std::function<void()> &openSound,
    std::function<void()> openFocus,
    bool isGlass,
    Editing editing
)
    : editing_(std::move(editing)) {
    // With what it opens, or a small one.
    const auto tile = [&](const char *symbol, const char *title, auto set, std::function<void()> open) {
        const auto tile =
            ControlTile::create(symbol, title, open ? ControlTileSize::Medium : ControlTileSize::Small);
        tile->setShowsGlass(isGlass);
        tile->setFillColor(tileFill(isGlass, false), tileFill(isGlass, true));
        // The kit has them dark, as a Mac does. Here they are as the other menus.
        tile->setOverrideUserInterfaceStyle(UserInterfaceStyle::Unspecified);
        tile->addAction(
            [set = std::move(set)](const auto &control) {
                set(static_cast<const ControlTile &>(*control).isOn());
            },
            ControlEvent::ValueChanged
        );
        if (open) {
            tile->setDetailHandler(std::move(open));
        }
        return tile;
    };
    wifi_ = tile("wifi", tr("Wi-Fi"), actions.setWiFi, std::move(openWiFi));
    bluetooth_ = tile("bluetooth", tr("Bluetooth"), actions.setBluetooth, std::move(openBluetooth));

    // A small one would be white, or black, while it is on.
    wifi_->setOnTintColor(accentColor());
    bluetooth_->setOnTintColor(accentColor());

    focus_ = tile(
        "moon.fill",
        tr("Focus"),
        [set = actions.setDoNotDisturb](bool isOn) { set(isOn ? Quiet(untilTurnedOff) : Quiet()); },
        std::move(openFocus)
    );
    focus_->setOnTintColor(Color::systemIndigo());
    dark_ = tile("circle.righthalf.filled", tr("Dark Mode"), actions.setDark, {});
    night_ = tile("sun.horizon.fill", tr("Night Shift"), actions.setNightShift, {});
    night_->setOnTintColor(Color::systemOrange());
    screenshot_ = tile("camera.fill", tr("Screenshot"), [](bool) {}, {});
    screenshot_->setToggle(false);
    screenshot_->addAction(
        [take = actions.takeScreenshot](const auto &) { take(); }, ControlEvent::TouchUpInside
    );
    captures_ = std::make_shared<View>();
    lowPower_ = tile(
        "battery.25percent",
        tr("Low Power"),
        [this, set = actions.setPowerMode](bool isOn) { set(isOn ? lowPowerMode : usualMode_); },
        {}
    );
    lowPower_->setOnTintColor(Color::systemYellow());
    muteMicrophone_ = tile(
        "mic.fill", tr("Mute Mic"), [this, set = actions.setMuted](bool isOn) { set(inputNodes_, isOn); }, {}
    );
    muteMicrophone_->setOnTintColor(Color::systemRed());
    // What the header does at a word.
    const auto command = [&](const char *symbol, const char *title, const char *word) {
        const auto button = tile(symbol, title, [](bool) {}, {});
        button->setToggle(false);
        button->addAction(
            [hear = actions.hear, word = std::string(word)](const auto &) { hear(word); },
            ControlEvent::TouchUpInside
        );
        return button;
    };

    const auto media = std::make_shared<Card>(isGlass);
    static_assert(MediaTile::side == 2 * usualPitch - ControlTile::spacing);
    media->install({MediaTile::side, MediaTile::side});
    nowPlaying_ = MediaTile::create(std::make_shared<MediaActions>(actions.media));
    nowPlaying_->setFrame({0, 0, MediaTile::side, MediaTile::side});
    media->contentView()->addSubview(nowPlaying_);
    media_ = media;

    display_ = SliderTile::create(tr("Display"), SliderRow::brightness(actions.setBrightness), isGlass);
    sound_ = SliderTile::create(
        tr("Sound"),
        SliderRow::volume([this, set = actions.setVolume](double volume) { set(outputNodes_, volume); }),
        isGlass,
        openSound
    );

    const std::vector<Size> any{{1, 1}, {2, 1}, {2, 2}};
    const std::vector<Size> slider{{2, 1}, {3, 1}, {4, 1}};
    tiles_ = {
        {Control::WiFi, {tr("Wi-Fi"), wifi_, any}},
        {Control::Media, {tr("Now Playing"), media_, {{2, 2}}}},
        {Control::Bluetooth, {tr("Bluetooth"), bluetooth_, any}},
        {Control::Focus, {tr("Focus"), focus_, any}},
        {Control::Dark, {tr("Dark Mode"), dark_, any}},
        {Control::NightShift, {tr("Night Shift"), night_, any}},
        {Control::Display, {tr("Display"), display_, slider}},
        {Control::Sound, {tr("Sound"), sound_, slider}},
        {Control::Screenshot, {tr("Screenshot"), screenshot_, any, isGlass}},
        {Control::LowPower, {tr("Low Power"), lowPower_, any, false}},
        {Control::MuteMicrophone, {tr("Mute Mic"), muteMicrophone_, any, false}},
        {Control::Lock, {tr("Lock"), command("lock.fill", tr("Lock"), "lock"), any}},
        {Control::Timer, {tr("Timer"), command("clock.fill", tr("Timer"), "timer"), any}},
        {Control::Clipboard,
         {tr("Clipboard"), command("doc.on.clipboard.fill", tr("Clipboard"), "clipboard"), any}},
        {Control::Wallpapers, {tr("Wallpapers"), command("photo.fill", tr("Wallpapers"), "wallpapers"), any}},
        {Control::Activity, {tr("Activity"), command("chart.bar.fill", tr("Activity"), "activity"), any}},
        {Control::Settings, {tr("Settings"), command("gearshape.fill", tr("Settings"), "settings"), any}}
    };
    firstPlaces_ = {
        {Control::WiFi, {.width = 2}},
        {Control::Media, {.width = 2, .height = 2}},
        {Control::Bluetooth, {.width = 2}},
        {Control::Focus, {.width = 2}},
        {Control::Dark, {}},
        {Control::NightShift, {}},
        {Control::Display, {.width = 3}},
        {Control::Sound, {.width = 4}},
        {Control::Screenshot, {}}
    };
    for (const Control control : allControls) {
        firstPlaces_.try_emplace(control, ControlPlace{.isRemoved = true});
    }
    places_ = firstPlaces_;

    rings_ = std::make_shared<View>();
    rings_->setUserInteractionEnabled(false);
    marks_ = std::make_shared<VisualEffectView>(GlassContainerEffect::effectWithSpacing(0));
    marks_->setUserInteractionEnabled(false);
    for (auto &[control, tile] : tiles_) {
        const auto ring =
            ShapeView::create(Shape::roundedRectangle(tileCornerRadius + ringWidth), std::nullopt);
        ring->setStroke(Color::white().withAlphaComponent(ringAlpha));
        ring->setStrokeStyle({.lineWidth = ringWidth, .isInside = true});
        ring->setAlpha(0);
        rings_->addSubview(tile.ring = ring);

        tile.badge = std::make_shared<Button>();
        tile.badge->setBounds({0, 0, badgeSide, badgeSide});
        tile.badge->setAlpha(0);
        const auto bead = makeBead(isGlass, badgeSide);
        bead->setCenter({badgeSide / 2, badgeSide / 2});
        tile.badge->addSubview(bead);
        if (tile.sizes.size() > 1) {
            tile.grip = makeGrip();
            tile.grip->setAlpha(0);
        }

        tile.adder = std::make_shared<Button>();
        tile.adder->setAccessibilityLabel(tr("Add ") + std::string(tile.name));
        tile.adder->setHidden(true);
        tile.caption = std::make_shared<Label>();
        tile.caption->setFont(Font::systemFont(captionSize));
        tile.caption->setTextColor(Color::secondaryLabel());
        tile.caption->setTextAlignment(TextAlignment::Center);
        // The large ones say it themselves.
        tile.caption->setText(tile.sizes.front().width == 1 ? tile.name : "");
        tile.caption->setAlpha(0);
    }

    slots_ = std::make_shared<View>();
    target_ = std::make_shared<View>();
    target_->setBackgroundColor(Color::white().withAlphaComponent(0.22));
    target_->layer()->setCornerRadius(tileCornerRadius);
    target_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    target_->setAlpha(0);
    slots_->addSubview(target_);
    const auto label = [](const char *text, FontWeight weight, Color color) {
        const auto label = std::make_shared<Label>();
        label->setFont(Font::systemFont(titleSize, weight));
        label->setTextColor(std::move(color));
        label->setText(text);
        return label;
    };
    othersTitle_ = label(tr("Add Controls"), FontWeight::Semibold, Color::secondaryLabel());
    othersTitle_->setAlpha(0);
    const auto button = [&](lightmorph::Size size, const char *text, auto press) {
        const auto capsule = std::make_shared<Card>(isGlass);
        capsule->install(size, size.height / 2);
        const auto title = label(text, FontWeight::Medium, Color::label());
        title->setTextAlignment(TextAlignment::Center);
        title->setFrame({0, 0, size.width, size.height});
        capsule->contentView()->addSubview(title);
        const auto button = std::make_shared<Button>();
        button->setFrame({0, 0, size.width, size.height});
        button->setAccessibilityLabel(text);
        button->addAction([press](const auto &) { press(); }, ControlEvent::TouchUpInside);
        capsule->contentView()->addSubview(button);
        return std::tuple(capsule, title, button);
    };
    // For all that each one says, in any language.
    const auto wide = [&](lightmorph::Size least, std::initializer_list<const char *> texts) {
        for (const char *text : texts) {
            const auto title = label(text, FontWeight::Medium, Color::label());
            least.width = std::max(least.width, std::ceil(title->sizeThatFits({400, 100}).width) + 24);
        }
        return least;
    };
    editSize_ = wide(leastEditSize, {tr("Edit Controls"), tr("Done")});
    resetSize_ = wide(leastResetSize, {tr("Reset"), tr("Sure?")});
    std::tie(editCapsule_, editTitle_, edit_) =
        button(editSize_, tr("Edit Controls"), [this] { editing_.edit(!isEditing_); });
    std::shared_ptr<Button> reset;
    std::tie(resetCapsule_, resetTitle_, reset) = button(resetSize_, tr("Reset"), [this] {
        // There is no way back from it.
        if (!isResetting_) {
            setResetting(true);
            return;
        }
        setResetting(false);
        editing_.reset();
    });
    resetCapsule_->setAlpha(0);
}

void ControlCenterController::viewDidLoad() {
    ViewController::viewDidLoad();
    for (const std::shared_ptr<View> &each : std::initializer_list<std::shared_ptr<View>>{
             slots_, captures_, othersTitle_, resetCapsule_, editCapsule_, rings_
         }) {
        view()->addSubview(each);
    }
    for (const Control control : allControls) {
        view()->addSubview(tiles_.at(control).view);
    }
    for (const Control control : allControls) {
        const Tile &tile = tiles_.at(control);
        view()->addSubview(tile.caption);
        view()->addSubview(tile.adder);
        tile.badge->addAction(
            [this, control](const auto &) { remove(control); }, ControlEvent::TouchUpInside
        );
        tile.adder->addAction([this, control](const auto &) { add(control); }, ControlEvent::TouchUpInside);
    }
    view()->addSubview(marks_);
    const auto self = std::static_pointer_cast<ControlCenterController>(shared_from_this());
    pan_ = std::make_shared<PanGestureRecognizer>();
    pan_->addTarget(self, &ControlCenterController::drag);
    pan_->setEnabled(false);
    view()->addGestureRecognizer(pan_);
    view()->addInteraction(std::make_shared<SecondaryMenu>(self));
    layoutTiles();
}

void ControlCenterController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    // The screen is known now.
    layoutTiles();
    pulse();
}

double ControlCenterController::cornerRadius() const {
    return tileCornerRadius + marginOf(isEditing_);
}

void ControlCenterController::pulse() {
    if (!isEditing_) {
        // It would go on for ever.
        View::animate(ringsFade, [this] { rings_->setAlpha(0); });
        return;
    }
    const bool isStill = view()->traitCollection().accessibilityReduceMotion;
    View::performWithoutAnimation([&] { rings_->setAlpha(isStill ? 1 : ringLeast); });
    if (!isStill) {
        constexpr unsigned forEver = 0;
        View::animate(ringDuration, 0, AnimationOptions(AnimationCurve::EaseInOut, forEver, true), [this] {
            rings_->setAlpha(1);
        });
    }
}

std::vector<KeyCommand> ControlCenterController::keyCommands() const {
    auto commands = ViewController::keyCommands();
    if (isEditing_) {
        commands.push_back({.key = Key::Escape, .modifiers = 0, .handler = [edit = editing_.edit] {
                                edit(false);
                            }});
    }
    return commands;
}

void ControlCenterController::setPlaces(const ControlPlaces &places) {
    places_ = firstPlaces_;
    for (auto [control, place] : places) {
        const Tile &tile = tiles_.at(control);
        auto &own = places_.at(control);
        const auto size = std::ranges::find_if(tile.sizes, [&](Size size) {
            return size.width == place.width && size.height == place.height;
        });
        if (size == tile.sizes.end()) {
            place.width = own.width;
            place.height = own.height;
            place.column = std::min(place.column, gridColumns - place.width);
        }
        own = place;
    }
    layoutTiles();
}

void ControlCenterController::setPresent(Control control, bool isPresent) {
    tiles_.at(control).isPresent = isPresent;
    layoutTiles();
}

ControlPlaces ControlCenterController::presentPlaces() const {
    ControlPlaces present;
    for (const auto &[control, place] : places_) {
        if (tiles_.at(control).isPresent) {
            present[control] = place;
        }
    }
    // The first slider leaves the end of its row to the screenshot.
    if (const auto sound = present.find(Control::Sound);
        sound != present.end() && sound->second.column == ControlPlace::none && !sound->second.isRemoved &&
        present.contains(Control::Screenshot) && !present.contains(Control::Display)) {
        sound->second.width = gridColumns - 1;
    }
    return present;
}

// Of a control with a name, by the room that it has at this moment: its symbol stays where it is, and the
// name is only seen where it fits. Without `isHeld` it goes there by itself.
void ControlCenterController::dress(Control control, lightmorph::Size size, bool isHeld) {
    Tile &own = tiles_.at(control);
    const auto tile = std::dynamic_pointer_cast<ControlTile>(own.view);
    if (!tile) {
        return;
    }
    const auto look = own.look = size.width < mediumWidth    ? ControlTileSize::Small
                                 : size.height > largeHeight ? ControlTileSize::Large
                                                             : ControlTileSize::Medium;
    const auto text = findLayer(*tile, "ControlTileText");
    const auto alpha = static_cast<float>(std::clamp(
        std::min(
            (size.width - nameStart) / (nameEnd - nameStart), std::abs(size.height - largeHeight) / nameTurn
        ),
        0.0,
        1.0
    ));
    if (isHeld || !tile->window()) {
        if (tile->tileSize() != look) {
            animateCards(*tile, [&] { tile->setTileSize(look); });
        }
        text->setAlpha(alpha);
        return;
    }
    if (look == ControlTileSize::Small && tile->tileSize() != look) {
        // A small one has its symbol in the middle, which is far until it is almost there.
        const auto self = std::static_pointer_cast<ControlCenterController>(shared_from_this());
        View::animate(
            nameLeave,
            0,
            AnimationOptions(AnimationCurve::EaseOut),
            [&] { text->setAlpha(alpha); },
            [weak = std::weak_ptr(self), control](bool) {
                const auto self = weak.lock();
                if (self && self->tiles_.at(control).look == ControlTileSize::Small) {
                    const auto tile = std::static_pointer_cast<ControlTile>(self->tiles_.at(control).view);
                    animateCards(*tile, [&] { tile->setTileSize(ControlTileSize::Small); });
                }
            }
        );
        return;
    }
    tile->setTileSize(look);
    if (alpha > text->alpha()) {
        View::animate(nameFade, nameDelay, AnimationOptions(AnimationCurve::EaseOut), [&] {
            text->setAlpha(alpha);
        });
    } else {
        text->setAlpha(alpha);
    }
}

void ControlCenterController::layoutTiles() {
    const double margin = marginOf(isEditing_);
    const double spacing = spacingOf(isEditing_);
    const double pitch = tileSide + spacing;
    const double contentWidth = gridColumns * pitch - spacing;
    const auto present = presentPlaces();
    if (!drag_) {
        arranged_ = arrangeControls(present);
    }
    int used = 0;
    for (const auto &[control, place] : arranged_) {
        used = std::max(used, place.row + place.height);
    }
    ControlPlaces others;
    for (const auto &[control, place] : present) {
        if (isEditing_ && place.isRemoved) {
            const Size least = tiles_.at(control).sizes.front();
            others[control] = {.width = least.width, .height = least.height};
        }
    }
    others = arrangeControls(others);
    int othersRows = 0;
    for (const auto &[control, place] : others) {
        othersRows = std::max(othersRows, place.row + place.height);
    }
    const double othersPitch = tileSide + captionGap + captionHeight + othersSpacing;
    const double othersHeight =
        othersRows ? spacing + othersTitleHeight + othersRows * othersPitch - othersSpacing : 0;
    const double top = margin + captures_->bounds().size.height;
    const double foot = editSize_.height + 2 * editMargin;

    // One more to move them to, unless "Done" would be out of the screen for it. The panel does not shrink
    // under the pointer.
    // shortcut: with many large ones in a low screen it still is, and Escape ends the editing; let the grid
    // scroll if anybody gets there.
    const auto window = view()->window();
    const bool hasRoom = !window || top + (used + 1) * pitch - spacing + othersHeight + foot + aroundPanel <=
                                        window->bounds().size.height;
    rows_ = drag_ ? std::max(rows_, used) : used + (isEditing_ && hasRoom ? 1 : 0);
    captures_->setFrame(
        {margin + (contentWidth - usualWidth) / 2, margin, usualWidth, captures_->bounds().size.height}
    );
    double bottom = top + rows_ * pitch - spacing;
    const auto showTitle = [&] { othersTitle_->setAlpha(others.empty() ? 0 : 1); };
    if (others.empty()) {
        leaveSoon(showTitle);
    } else {
        othersTitle_->alpha() == 0 && view()->window() ? comeLater(showTitle) : showTitle();
    }
    othersTitle_->setFrame({margin + sliderTitle.x, bottom + spacing, contentWidth, othersTitleHeight});
    const double othersTop = bottom + spacing + othersTitleHeight;
    bottom += othersHeight;

    for (auto &[control, tile] : tiles_) {
        if (drag_ && drag_->control == control) {
            tile.view->setAlpha(drag_->isInHeader ? 0 : 1);
            layoutMarks(control, tile.view->frame(), false);
            tile.adder->setHidden(true);
            tile.caption->setAlpha(0);
            continue;
        }
        const bool isOther = others.contains(control);
        if (!isOther && !arranged_.contains(control)) {
            tile.adder->setHidden(true);
            if (tile.view->window() && !tile.view->isHidden()) {
                // Its glass does not fade with it.
                View::animate(
                    othersLeave,
                    0,
                    ownTime(AnimationCurve::EaseIn),
                    [&] {
                        tile.view->setTransform(gone());
                        tile.view->setAlpha(0);
                        tile.caption->setAlpha(0);
                    },
                    [weak = std::weak_ptr(tile.view)](bool) {
                        if (const auto view = weak.lock(); view && view->alpha() == 0) {
                            view->setHidden(true);
                        }
                    }
                );
            } else {
                tile.view->setHidden(true);
                tile.caption->setAlpha(0);
            }
            layoutMarks(control, tile.view->frame(), false, false);
            continue;
        }
        const ControlPlace &place = isOther ? others.at(control) : arranged_.at(control);
        const lightmorph::Rect frame{
            margin + place.column * pitch,
            isOther ? othersTop + place.row * othersPitch : top + place.row * pitch,
            place.width * pitch - spacing,
            place.height * pitch - spacing
        };
        const bool comes = tile.view->isHidden();
        if (comes) {
            tile.last = {};
            // It comes where it is.
            View::performWithoutAnimation([&] {
                tile.view->setHidden(false);
                tile.view->setTransform(lightmorph::Transform3D::identity);
                tile.view->setFrame(frame);
                tile.view->setTransform(gone());
                tile.view->setAlpha(0);
            });
        }
        dress(control, frame.size, false);
        // It may still be as it was under the pointer, which a frame cannot be set to.
        tile.view->setBounds({0, 0, frame.size.width, frame.size.height});
        tile.view->setCenter({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
        const bool waits = comes && isOther && tile.view->window();
        layoutMarks(control, frame, isOther, true, waits);
        tile.adder->setHidden(!isOther);
        tile.adder->setFrame(frame);
        const lightmorph::Rect under{
            frame.origin.x - spacing / 2,
            frame.origin.y + frame.size.height + captionGap,
            frame.size.width + spacing,
            captionHeight
        };
        if (tile.caption->alpha() == 0) {
            View::performWithoutAnimation([&] { tile.caption->setFrame(under); });
        }
        tile.caption->setFrame(under);
        const auto come = [&] {
            tile.view->setTransform(lightmorph::Transform3D::identity);
            tile.view->setAlpha(1);
            tile.caption->setAlpha(isOther ? 1 : 0);
        };
        waits ? comeLater(come) : come();
    }
    // What plays has one size.
    nowPlaying_->setCenter({media_->bounds().size.width / 2, media_->bounds().size.height / 2});
    // Not over the buttons at the end.
    marks_->setFrame({0, 0, contentWidth + 2 * margin, bottom});
    layoutSlots(top);
    const double width = contentWidth + 2 * margin;
    const double left = (width - editSize_.width - (isEditing_ ? resetSize_.width + resetGap : 0)) / 2;
    editCapsule_->setFrame({left, bottom + editMargin, editSize_.width, editSize_.height});
    // From under the other one.
    resetCapsule_->setFrame(
        {left + editSize_.width + (isEditing_ ? resetGap : -resetSize_.width),
         bottom + editMargin,
         resetSize_.width,
         resetSize_.height}
    );
    resetCapsule_->setAlpha(isEditing_ ? 1 : 0);
    setPreferredContentSize({width, bottom + foot});
}

void ControlCenterController::layoutMarks(
    Control control, lightmorph::Rect frame, bool isOther, bool isShown, bool waits
) {
    Tile &tile = tiles_.at(control);
    const auto last = std::exchange(tile.last, frame);
    const auto before = last.size.width > 0 ? last : frame;
    const bool isEdited = isEditing_ && isShown;
    const bool isUnderPointer = drag_ && drag_->control == control;
    const bool hasRing = isEdited && !isOther && !(isUnderPointer && !drag_->stretched);
    if (hasRing) {
        const auto resize = [&] {
            tile.ring->setBounds({0, 0, frame.size.width + 2 * ringWidth, frame.size.height + 2 * ringWidth});
        };
        // Each size is drawn anew, so while it is not seen it does not go through those in between.
        tile.ring->alpha() == 0 ? View::performWithoutAnimation(resize) : resize();
    }
    tile.ring->setCenter({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
    tile.ring->setAlpha(hasRing ? 1 : 0);

    // They leave the tiles while one is dragged, but for the grip that is.
    const auto show =
        [this, waits](
            const std::shared_ptr<View> &mark, lightmorph::Point from, lightmorph::Point middle, bool isShown
        ) {
            if (isShown) {
                if (!mark->superview()) {
                    View::performWithoutAnimation([&] {
                        marks_->contentView()->addSubview(mark);
                        mark->setCenter(from);
                        mark->setTransform(gone());
                    });
                }
                mark->setCenter(middle);
                const auto come = [&] {
                    mark->setAlpha(1);
                    mark->setTransform(lightmorph::Transform3D::identity);
                };
                waits ? comeLater(come) : come();
            } else if (mark->superview()) {
                // Glass that melts with other glass is seen for as long as it is there: it does not fade, nor
                // hides, with what it is in.
                View::animate(
                    isEditing_ ? ringsFade : othersLeave,
                    0,
                    ownTime(AnimationCurve::EaseIn),
                    [&] {
                        mark->setCenter(middle);
                        mark->setAlpha(0);
                        mark->setTransform(gone());
                    },
                    [weak = std::weak_ptr(mark)](bool isFinished) {
                        if (const auto mark = weak.lock(); mark && isFinished && mark->alpha() == 0) {
                            mark->removeFromSuperview();
                        }
                    }
                );
            }
        };
    if (tile.grip) {
        const double inset = tileCornerRadius - gripRadius / std::numbers::sqrt2;
        const auto corner = [&](lightmorph::Rect frame) {
            return lightmorph::Point{
                frame.origin.x + frame.size.width - inset, frame.origin.y + frame.size.height - inset
            };
        };
        show(
            tile.grip,
            corner(before),
            corner(frame),
            isEdited && !isOther && (!drag_ || (isUnderPointer && drag_->stretched))
        );
    }
    // Only a picture there: all of the tile is what adds it.
    tile.badge->setUserInteractionEnabled(!isOther);
    tile.badge->setIsAccessibilityElement(!isOther);
    const std::string label = (isOther ? "" : tr("Remove ")) + std::string(tile.name);
    if (isShown && tile.badge->accessibilityLabel() != label) {
        View::performWithoutAnimation([&] {
            const auto parts = tile.badge->subviews();
            // Not the last one, which may be the button's own.
            if (tile.sign) {
                tile.sign->removeFromSuperview();
            }
            const auto symbol = tile.sign = makeSymbol(
                isOther ? "plus" : "minus", badgeSymbol, badgeSide, isOther ? Color::white() : Color::label()
            );
            symbol->setUserInteractionEnabled(false);
            tile.badge->addSubview(symbol);
            const auto bead = std::static_pointer_cast<VisualEffectView>(parts.front());
            if (bead->effect()) {
                const auto glass = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
                glass->setTintColor(isOther ? std::optional(Color::systemGreen()) : std::nullopt);
                bead->setEffect(glass);
            } else {
                bead->setBackgroundColor(isOther ? Color::systemGreen() : Color::tertiarySystemBackground());
            }
            tile.badge->setAccessibilityLabel(label);
        });
    }
    show(
        tile.badge,
        {before.origin.x + badgeInset, before.origin.y + badgeInset},
        {frame.origin.x + badgeInset, frame.origin.y + badgeInset},
        isEdited && !drag_
    );
}

void ControlCenterController::layoutSlots(double top) {
    // They are only seen then.
    const double spacing = spacingOf(true);
    const double pitch = tileSide + spacing;
    slots_->setFrame({marginOf(isEditing_), top, gridColumns * pitch - spacing, rows_ * pitch});
    const int count = isEditing_ ? rows_ * gridColumns : 0;
    // The first one is the target.
    for (int index = static_cast<int>(slots_->subviews().size()) - 1; index < count; ++index) {
        const auto slot = std::make_shared<View>();
        slot->setBackgroundColor(Color::white().withAlphaComponent(0.12));
        slot->layer()->setCornerRadius(tileSide / 2);
        View::performWithoutAnimation([&] {
            slot->setFrame(
                {(index % gridColumns) * pitch, (index / gridColumns) * pitch, tileSide, tileSide}
            );
            slot->setAlpha(0);
        });
        slots_->addSubview(slot);
    }
    const auto slots = slots_->subviews();
    for (int index = 0; index + 1 < static_cast<int>(slots.size()); ++index) {
        const int column = index % gridColumns;
        const int row = index / gridColumns;
        const bool isTaken = std::ranges::any_of(arranged_, [&](const auto &each) {
            const ControlPlace &place = each.second;
            return column >= place.column && column < place.column + place.width && row >= place.row &&
                   row < place.row + place.height;
        });
        const auto show = [&] { slots[index + 1]->setAlpha(index < count && !isTaken ? 1 : 0); };
        isEditing_ ? show() : leaveSoon(show);
    }
    const bool hasTarget = drag_ && drag_->to;
    if (hasTarget) {
        const lightmorph::Rect frame{
            drag_->to->column * pitch,
            drag_->to->row * pitch,
            drag_->to->width * pitch - spacing,
            drag_->to->height * pitch - spacing
        };
        if (target_->alpha() == 0) {
            View::performWithoutAnimation([&] { target_->setFrame(frame); });
        }
        target_->setFrame(frame);
    }
    target_->setAlpha(hasTarget ? 1 : 0);
}

void ControlCenterController::setResetting(bool isResetting) {
    isResetting_ = isResetting;
    resetTitle_->setText(isResetting ? tr("Sure?") : tr("Reset"));
    resetTitle_->setTextColor(isResetting ? Color::systemRed() : Color::label());
}

void ControlCenterController::setEditing(bool isEditing) {
    isEditing_ = isEditing;
    setResetting(false);
    pan_->setEnabled(isEditing);
    marks_->setUserInteractionEnabled(isEditing);
    pulse();
    for (const auto &[control, tile] : tiles_) {
        tile.view->setUserInteractionEnabled(!isEditing);
    }
    const char *title = isEditing ? tr("Done") : tr("Edit Controls");
    editTitle_->setText(title);
    edit_->setAccessibilityLabel(title);
    animateCards(*view(), [this] {
        display_->setEditing(isEditing_);
        sound_->setEditing(isEditing_);
        layoutTiles();
    });
}

void ControlCenterController::place(const ControlPlaces &places) {
    for (const auto &[control, place] : places) {
        places_[control] = place;
    }
    ControlPlaces own;
    for (const auto &[control, place] : places_) {
        if (place != firstPlaces_.at(control)) {
            own[control] = place;
        }
    }
    setResetting(false);
    editing_.placed(own);
    animateCards(*view(), [this] { layoutTiles(); });
}

void ControlCenterController::remove(Control control) {
    auto places = arranged_;
    places.at(control).isRemoved = true;
    place(places);
}

void ControlCenterController::add(Control control) {
    auto places = arranged_;
    auto added = places_.at(control);
    added.isRemoved = false;
    added.column = ControlPlace::none;
    places[control] = added;
    place(arrangeControls(places));
}

void ControlCenterController::put(Control control, lightmorph::Point point) {
    if (view()->pointInside(point) && !arranged_.contains(control) && tiles_.at(control).isPresent) {
        add(control);
    }
}

void ControlCenterController::resize(Control control, Size size) {
    auto to = arranged_.at(control);
    to.width = size.width;
    to.height = size.height;
    to.column = std::min(to.column, gridColumns - size.width);
    place(moveControl(arranged_, control, to));
}

std::optional<Control> ControlCenterController::controlAt(lightmorph::Point point) const {
    for (const auto &[control, tile] : tiles_) {
        if (!tile.view->isHidden() && contains(tile.view->frame(), point)) {
            return control;
        }
    }
    return std::nullopt;
}

std::shared_ptr<ContextMenuConfiguration> ControlCenterController::configurationForMenuAtLocation(
    ContextMenuInteraction &, lightmorph::Point location
) {
    const auto control = controlAt(location);
    if (!control || drag_) {
        return nullptr;
    }
    const auto weak = std::weak_ptr(std::static_pointer_cast<ControlCenterController>(shared_from_this()));
    const auto action = [&](const char *title, auto perform) {
        return Action::create(title, [weak, perform](Action &) {
            // It may be gone from the grid since the menu opened.
            if (const auto self = weak.lock()) {
                perform(*self);
            }
        });
    };
    std::vector<std::shared_ptr<MenuElement>> elements;
    if (const auto place = arranged_.find(*control); place != arranged_.end()) {
        constexpr std::array names{"Small", "Medium", "Large"};
        const auto &all = tiles_.at(*control).sizes;
        std::vector<std::shared_ptr<MenuElement>> sizes;
        for (size_t index = 0; all.size() > 1 && index < all.size(); ++index) {
            const auto size =
                action(tr(names.at(index)), [control = *control, size = all[index]](auto &self) {
                    if (self.arranged_.contains(control)) {
                        self.resize(control, size);
                    }
                });
            size->setState(
                all[index].width == place->second.width && all[index].height == place->second.height
                    ? MenuElementState::On
                    : MenuElementState::Off
            );
            sizes.push_back(size);
        }
        if (!sizes.empty()) {
            elements.push_back(Menu::create({}, nullptr, {}, MenuOptions::DisplayInline, std::move(sizes)));
        }
        elements.push_back(action(tr("Remove"), [control = *control](auto &self) {
            if (self.arranged_.contains(control)) {
                self.remove(control);
            }
        }));
    } else {
        elements.push_back(action(tr("Add"), [control = *control](auto &self) {
            if (!self.arranged_.contains(control)) {
                self.add(control);
            }
        }));
    }
    return ContextMenuConfiguration::create("control", [elements](const auto &) {
        return Menu::create(elements);
    });
}

void ControlCenterController::drag(PanGestureRecognizer &gesture) {
    const auto point = gesture.locationInView(view());
    const auto state = gesture.state();
    if (state == GestureState::Began && point) {
        const lightmorph::Point start{point->x - gesture.translation().x, point->y - gesture.translation().y};
        for (const auto &[control, tile] : tiles_) {
            if (tile.grip && tile.grip->alpha() > 0 && contains(tile.grip->frame(), start)) {
                drag_ = Drag{
                    .control = control,
                    .grip = {},
                    .places = arranged_,
                    .to = arranged_.at(control),
                    .stretched = tile.view->frame()
                };
                // Over the others, which are still leaving when it grows.
                view()->addSubview(tile.view);
                view()->addSubview(marks_);
                animateCards(*view(), [this] { layoutTiles(); });
                stretch({gesture.translation().x, gesture.translation().y});
                return;
            }
        }
        const auto control = controlAt(start);
        if (!control) {
            return;
        }
        const auto &tile = tiles_.at(*control).view;
        const auto middle = tile->center();
        const auto from = arranged_.find(*control);
        drag_ = Drag{
            .control = *control,
            .grip = {start.x - middle.x, start.y - middle.y},
            .places = arranged_,
            .to = from == arranged_.end() ? std::nullopt : std::optional(from->second)
        };
        // Over the others.
        view()->addSubview(tile);
        tile->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
        tile->layer()->setShadowRadius(12);
        tile->layer()->setShadowOffset({0, 6});
        animateCards(*view(), [&] {
            if (!drag_->to) {
                // As it is going to be in the grid.
                const ControlPlace &place = places_.at(*control);
                const double pitch = tileSide + spacingOf(true);
                const lightmorph::Size size{
                    place.width * pitch - spacingOf(true), place.height * pitch - spacingOf(true)
                };
                dress(*control, size, false);
                tile->setBounds({0, 0, size.width, size.height});
            }
            tile->setTransform(lightmorph::Transform3D::scale(liftedScale, liftedScale));
            tile->layer()->setShadowOpacity(0.3F);
            layoutTiles();
        });
        follow(*point);
        return;
    }
    if (!drag_) {
        return;
    }
    if (state == GestureState::Changed) {
        if (drag_->stretched) {
            stretch({gesture.translation().x, gesture.translation().y});
        } else if (point) {
            follow(*point);
        }
        return;
    }
    const auto drag = *std::exchange(drag_, {});
    const auto &tile = tiles_.at(drag.control);
    editing_.dropInHeader(state == GestureState::Ended);
    animateCards(*view(), [&] {
        tile.view->setTransform(lightmorph::Transform3D::identity);
        tile.view->layer()->setShadowOpacity(0);
    });
    view()->addSubview(marks_);
    if (drag.isInHeader) {
        animateCards(*view(), [this] { layoutTiles(); });
    } else if (state == GestureState::Ended && drag.to && arranged_ != drag.places) {
        place(arranged_);
    } else if (state == GestureState::Ended && !drag.to && drag.places.contains(drag.control)) {
        auto places = drag.places;
        places.at(drag.control).isRemoved = true;
        place(places);
    } else {
        animateCards(*view(), [this] { layoutTiles(); });
    }
}

void ControlCenterController::stretch(lightmorph::Point by) {
    const Tile &tile = tiles_.at(drag_->control);
    const double spacing = spacingOf(true);
    const double pitch = tileSide + spacing;
    const auto lengthOf = [&](int places) { return places * pitch - spacing; };
    const auto place = drag_->places.at(drag_->control);
    const Size least = tile.sizes.front();
    const Size most = tile.sizes.back();
    auto frame = *drag_->stretched;
    const double end = marginOf(true) + gridColumns * pitch - spacing;
    if (by.x < 0 && place.width == least.width && place.column + place.width == gridColumns) {
        // At the end of its row it has room only at its other side.
        by.x = -by.x;
    }
    frame.size.width = held(frame.size.width + by.x, lengthOf(least.width), lengthOf(most.width));
    frame.size.height = held(frame.size.height + by.y, lengthOf(least.height), lengthOf(most.height));
    if (most.height > 1 && frame.size.height > lengthOf(1)) {
        // None is taller than it is wide.
        frame.size.width = std::max(frame.size.width, frame.size.height);
    }
    frame.origin.x = std::min(frame.origin.x, std::max(marginOf(true), end - frame.size.width));
    const Size size = std::ranges::min(tile.sizes, {}, [&](Size size) {
        const bool isOwn = drag_->to->width == size.width && drag_->to->height == size.height;
        return std::hypot(
                   lengthOf(size.width) - frame.size.width, lengthOf(size.height) - frame.size.height
               ) -
               (isOwn ? sizeHold : 0);
    });
    auto to = place;
    to.width = size.width;
    to.height = size.height;
    to.column = std::min(to.column, gridColumns - to.width);
    View::performWithoutAnimation([&] {
        tile.view->setFrame(frame);
        layoutMarks(drag_->control, frame, false);
        dress(drag_->control, frame.size, true);
        tile.view->layoutIfNeeded();
    });
    if (to != drag_->to) {
        drag_->to = to;
        arranged_ = moveControl(drag_->places, drag_->control, to);
        animateCards(*view(), [this] { layoutTiles(); });
    }
}

void ControlCenterController::follow(lightmorph::Point point) {
    const double margin = marginOf(true);
    const double spacing = spacingOf(true);
    const double pitch = tileSide + spacing;
    const Control control = drag_->control;
    const auto &tile = tiles_.at(control).view;
    const lightmorph::Point middle{point.x - drag_->grip.x, point.y - drag_->grip.y};
    tile->setCenter(middle);
    const bool wasInHeader = std::exchange(drag_->isInHeader, editing_.dragToHeader(control, point));
    if (drag_->isInHeader) {
        if (!wasInHeader) {
            drag_->to.reset();
            arranged_ = drag_->places;
            animateCards(*view(), [this] { layoutTiles(); });
        }
        return;
    }
    auto to = places_.at(control);
    if (const auto from = drag_->places.find(control); from != drag_->places.end()) {
        to = from->second;
    }
    to.isRemoved = false;
    const double top = slots_->frame().origin.y;
    const auto cell = [&](double middle, int length, int most) {
        const double start = middle - (length * pitch - spacing) / 2;
        return std::clamp(static_cast<int>(std::lround(start / pitch)), 0, std::max(most - length, 0));
    };
    to.column = cell(middle.x - margin, to.width, gridColumns);
    to.row = cell(middle.y - top, to.height, rows_);
    // Out of the panel, or down with those that are not in the grid.
    const auto size = view()->bounds().size;
    const bool isOut = point.x < 0 || point.x > size.width || point.y > size.height ||
                       (othersTitle_->alpha() > 0 && middle.y > top + rows_ * pitch);
    auto wanted = isOut ? std::nullopt : std::optional(to);
    if (point.y < 0 && !isOut) {
        // The header has no room for it, so it goes back.
        const auto from = drag_->places.find(control);
        wanted = from == drag_->places.end() ? std::nullopt : std::optional(from->second);
    }
    if (wanted == drag_->to && !wasInHeader) {
        return;
    }
    drag_->to = wanted;
    arranged_ = drag_->places;
    if (wanted) {
        arranged_ = moveControl(arranged_, control, *wanted);
    } else {
        arranged_.erase(control);
    }
    animateCards(*view(), [this] { layoutTiles(); });
}

void ControlCenterController::setCaptures(const std::vector<Capture> &captures) {
    for (const auto &old : captures_->subviews()) {
        old->removeFromSuperview();
    }
    // The ones of a line, which is in the middle, as on a Mac.
    std::vector<std::shared_ptr<View>> line;
    double lineWidth = 0;
    double top = 0;
    const auto endLine = [&] {
        double left = std::round((usualWidth - lineWidth) / 2);
        for (const auto &each : std::exchange(line, {})) {
            const auto size = each->bounds().size;
            each->setFrame({left, top, size.width, size.height});
            captures_->addSubview(each);
            left += size.width + capturesGap;
        }
        top += captureHeight;
        lineWidth = 0;
    };
    for (const Capture &capture : captures) {
        const auto one = std::make_shared<View>();
        double width = 0;
        const auto add = [&](const char *name, Color color) {
            const auto symbol = makeSymbol(name, captureSymbol, captureDisc, Color::white());
            symbol->setBackgroundColor(std::move(color));
            symbol->layer()->setCornerRadius(captureDisc / 2);
            symbol->setFrame({width, 0, captureDisc, captureDisc});
            one->addSubview(symbol);
            width += captureDisc + captureGap;
        };
        if (capture.hasCamera) {
            add("video.fill", Color::systemGreen());
        }
        if (capture.hasMicrophone) {
            add("mic.fill", Color::systemOrange());
        }
        const auto label = std::make_shared<Label>();
        label->setFont(Font::systemFont(titleSize, FontWeight::Semibold));
        label->setTextColor(Color::label());
        label->setText(capture.program);
        label->setAccessibilityLabel(captureText(capture));
        const double room = usualWidth - width;
        const auto fitting = label->sizeThatFits({room, captureHeight});
        label->setFrame({width, 0, std::min(std::ceil(fitting.width), room), captureDisc});
        one->addSubview(label);
        width += label->bounds().size.width;
        one->setBounds({0, 0, width, captureHeight});
        if (!line.empty() && lineWidth + capturesGap + width > usualWidth) {
            endLine();
        }
        lineWidth += (line.empty() ? 0 : capturesGap) + width;
        line.push_back(one);
    }
    if (!line.empty()) {
        endLine();
    }
    captures_->setBounds({0, 0, usualWidth, top});
    layoutTiles();
}

void ControlCenterController::setNetwork(const NetworkState &state) {
    const auto joined = std::ranges::find(state.networks, true, &WiFiNetwork::isJoined);
    wifi_->setSymbol(state.isOn ? "wifi" : "wifi.slash");
    wifi_->setSubtitle(!state.isOn ? tr("Off") : joined != state.networks.end() ? joined->name : tr("On"));
    wifi_->setOn(state.isOn, true);
    setPresent(Control::WiFi, state.isPresent);
}

void ControlCenterController::setBluetooth(const BluetoothState &state) {
    bluetooth_->setSubtitle(state.isOn ? tr("On") : tr("Off"));
    bluetooth_->setOn(state.isOn, true);
    setPresent(Control::Bluetooth, state.isPresent);
}

void ControlCenterController::setBrightness(std::optional<double> level) {
    display_->setValue(level.value_or(0));
    setPresent(Control::Display, level.has_value());
}

void ControlCenterController::setOutput(const std::optional<AudioStream> &output) {
    outputNodes_ = output ? output->nodes : std::vector<uint32_t>{};
    sound_->setValue(heardVolume(output));
    setPresent(Control::Sound, output.has_value());
}

void ControlCenterController::setDoNotDisturb(const Quiet &quiet) {
    focus_->setSubtitle(quiet ? quietText(*quiet, currentCalendarDate()) : tr("Off"));
    focus_->setOn(quiet.has_value(), true);
}

void ControlCenterController::setDark(std::optional<bool> isDark) {
    dark_->setOn(isDark.value_or(false), true);
    setPresent(Control::Dark, isDark.has_value());
}

void ControlCenterController::setNightShift(std::optional<bool> isOn) {
    night_->setOn(isOn.value_or(false), true);
    setPresent(Control::NightShift, isOn.has_value());
}

void ControlCenterController::setInput(const std::optional<AudioStream> &input) {
    inputNodes_ = input ? input->nodes : std::vector<uint32_t>{};
    muteMicrophone_->setOn(input && input->muted, true);
    setPresent(Control::MuteMicrophone, input.has_value());
}

void ControlCenterController::setBattery(const BatteryState &state) {
    const bool isLow = state.mode == lowPowerMode;
    if (!isLow && !state.mode.empty()) {
        usualMode_ = state.mode;
    }
    lowPower_->setOn(isLow, true);
    setPresent(Control::LowPower, std::ranges::find(state.modes, lowPowerMode) != state.modes.end());
}

void ControlCenterController::setMedia(const std::optional<MediaItem> &item) {
    nowPlaying_->setItem(item);
}

} // namespace dewmorph
