//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "ControlCenter/ControlCenterController.h"
#include "Appearance/Accent.h"
#include "ControlCenter/SliderRow.h"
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
// "Edit Controls", as on a Mac, and what is around it.
constexpr lightmorph::Size editSize{94, 24};
constexpr double editMargin = 12;
constexpr lightmorph::Size resetSize{64, 24};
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
// How much a tile goes with the pointer from the size that it has to the next one, where it jumps. With more
// its name would not fit.
constexpr double stretchFollowing = 0.2;
// Of the name of a tile that grows, which waits until there is room for it.
constexpr double nameDelay = 0.3;
constexpr double nameFade = 0.2;
constexpr double othersTitleHeight = 26;
constexpr double liftedScale = 1.06;
constexpr double ringsFade = 0.2;
// Who uses the camera or the microphone.
constexpr double captureHeight = 24;
constexpr double captureDisc = 18;
constexpr double captureSymbol = 9;
constexpr double captureGap = 5;
constexpr double capturesGap = 14;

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

// Of a control with a name, which only the wide one shows.
void setColumns(View &view, int columns) {
    const auto tile = dynamic_cast<ControlTile *>(&view);
    if (!tile) {
        return;
    }
    if (columns > 1) {
        // The kit writes the name in the room that there is at each moment, in two lines or cut.
        const auto text = tile->window() && tile->tileSize() == ControlTileSize::Small
                              ? findLayer(*tile, "ControlTileText")
                              : nullptr;
        tile->setTileSize(ControlTileSize::Medium);
        if (text) {
            View::performWithoutAnimation([&] { text->setAlpha(0); });
            View::animate(nameFade, nameDelay, AnimationOptions(AnimationCurve::EaseOut), [&] {
                text->setAlpha(1);
            });
        }
    } else {
        // The name would be cut as it goes, and the shade of the disc would cover the tile.
        View::performWithoutAnimation([&] { tile->setTileSize(ControlTileSize::Small); });
    }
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
            const auto outputs = tile->outputs_ = add("Output");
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
        const bool hasOutputs = outputs_ && width > 2 * usualPitch;
        const auto fitting = row_->sizeThatFits({hasOutputs ? width - outputsRoom : width, tileSide});
        row_->setFrame({0, sliderMiddle - fitting.height / 2, fitting.width, fitting.height});
        if (outputs_) {
            const double top = sliderMiddle - outputsSide / 2;
            title_->setFrame({0, 0, width, top});
            outputs_->setAlpha(hasOutputs ? 1 : 0);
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
    wifi_ = tile("wifi", "Wi-Fi", actions.setWiFi, std::move(openWiFi));
    bluetooth_ = tile("bluetooth", "Bluetooth", actions.setBluetooth, std::move(openBluetooth));

    // A small one would be white, or black, while it is on.
    wifi_->setOnTintColor(accentColor());
    bluetooth_->setOnTintColor(accentColor());

    focus_ = tile(
        "moon.fill",
        "Focus",
        [set = actions.setDoNotDisturb](bool isOn) { set(isOn ? Quiet(untilTurnedOff) : Quiet()); },
        std::move(openFocus)
    );
    focus_->setOnTintColor(Color::systemIndigo());
    dark_ = tile("circle.righthalf.filled", "Dark Mode", actions.setDark, {});
    night_ = tile("sun.horizon.fill", "Night Shift", actions.setNightShift, {});
    night_->setOnTintColor(Color::systemOrange());
    screenshot_ = tile("camera.fill", "Screenshot", [](bool) {}, {});
    screenshot_->setToggle(false);
    screenshot_->addAction(
        [take = actions.takeScreenshot](const auto &) { take(); }, ControlEvent::TouchUpInside
    );
    captures_ = std::make_shared<View>();

    const auto media = std::make_shared<Card>(isGlass);
    static_assert(MediaTile::side == 2 * usualPitch - ControlTile::spacing);
    media->install({MediaTile::side, MediaTile::side});
    nowPlaying_ = MediaTile::create(std::make_shared<MediaActions>(actions.media));
    nowPlaying_->setFrame({0, 0, MediaTile::side, MediaTile::side});
    media->contentView()->addSubview(nowPlaying_);
    media_ = media;

    display_ = SliderTile::create("Display", SliderRow::brightness(actions.setBrightness), isGlass);
    sound_ = SliderTile::create(
        "Sound",
        SliderRow::volume([this, set = actions.setVolume](double volume) { set(outputNodes_, volume); }),
        isGlass,
        openSound
    );

    const std::vector<int> smallOrMedium{1, 2};
    const std::vector<int> slider{2, 3, 4};
    tiles_ = {
        {Control::WiFi, {"Wi-Fi", wifi_, smallOrMedium}},
        {Control::Media, {"Now Playing", media_, {2}}},
        {Control::Bluetooth, {"Bluetooth", bluetooth_, smallOrMedium}},
        {Control::Focus, {"Focus", focus_, smallOrMedium}},
        {Control::Dark, {"Dark Mode", dark_, smallOrMedium}},
        {Control::NightShift, {"Night Shift", night_, smallOrMedium}},
        {Control::Display, {"Display", display_, slider}},
        {Control::Sound, {"Sound", sound_, slider}},
        {Control::Screenshot, {"Screenshot", screenshot_, smallOrMedium, isGlass}}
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
        if (tile.widths.size() > 1) {
            tile.grip = makeGrip();
            tile.grip->setAlpha(0);
        }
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
    othersTitle_ = label("More Controls", FontWeight::Semibold, Color::secondaryLabel());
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
    std::tie(editCapsule_, editTitle_, edit_) =
        button(editSize, "Edit Controls", [this] { editing_.edit(!isEditing_); });
    std::shared_ptr<Button> reset;
    std::tie(resetCapsule_, resetTitle_, reset) = button(resetSize, "Reset", [this] {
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
        tiles_.at(control).badge->addAction(
            [this, control](const auto &) { places_.at(control).isRemoved ? add(control) : remove(control); },
            ControlEvent::TouchUpInside
        );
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
        if (std::ranges::find(tile.widths, place.width) == tile.widths.end()) {
            place.width = own.width;
            place.column = std::min(place.column, gridColumns - place.width);
        }
        place.height = own.height;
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
    // One more to move them to, and the panel does not shrink under the pointer.
    rows_ = drag_ ? std::max(rows_, used) : used + (isEditing_ ? 1 : 0);
    const double top = margin + captures_->bounds().size.height;
    captures_->setFrame(
        {margin + (contentWidth - usualWidth) / 2, margin, usualWidth, captures_->bounds().size.height}
    );
    double bottom = top + rows_ * pitch - spacing;

    ControlPlaces others;
    for (auto [control, place] : present) {
        if (isEditing_ && place.isRemoved) {
            place.isRemoved = false;
            place.column = ControlPlace::none;
            others[control] = place;
        }
    }
    others = arrangeControls(others);
    othersTitle_->setAlpha(others.empty() ? 0 : 1);
    othersTitle_->setFrame({margin + sliderTitle.x, bottom + spacing, contentWidth, othersTitleHeight});
    const double othersTop = bottom + spacing + othersTitleHeight;
    for (const auto &[control, place] : others) {
        bottom = std::max(bottom, othersTop + (place.row + place.height) * pitch - spacing);
    }

    for (const auto &[control, tile] : tiles_) {
        if (drag_ && drag_->control == control) {
            tile.view->setAlpha(drag_->isInHeader ? 0 : 1);
            layoutMarks(control, tile.view->frame(), false);
            continue;
        }
        const bool isOther = others.contains(control);
        if (!isOther && !arranged_.contains(control)) {
            tile.view->setHidden(true);
            layoutMarks(control, tile.view->frame(), false, false);
            continue;
        }
        const ControlPlace &place = isOther ? others.at(control) : arranged_.at(control);
        const lightmorph::Rect frame{
            margin + place.column * pitch,
            (isOther ? othersTop : top) + place.row * pitch,
            place.width * pitch - spacing,
            place.height * pitch - spacing
        };
        if (tile.view->isHidden()) {
            // It comes where it is.
            View::performWithoutAnimation([&] {
                tile.view->setHidden(false);
                tile.view->setFrame(frame);
                tile.view->setAlpha(0);
            });
        }
        setColumns(*tile.view, place.width);
        // It may still be as it was under the pointer, which a frame cannot be set to.
        tile.view->setBounds({0, 0, frame.size.width, frame.size.height});
        tile.view->setCenter({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
        tile.view->setAlpha(1);
        layoutMarks(control, frame, isOther);
    }
    // What plays has one size.
    nowPlaying_->setCenter({media_->bounds().size.width / 2, media_->bounds().size.height / 2});
    // Not over the buttons at the end.
    marks_->setFrame({0, 0, contentWidth + 2 * margin, bottom});
    layoutSlots(top);
    const double width = contentWidth + 2 * margin;
    const double left = (width - editSize.width - (isEditing_ ? resetSize.width + resetGap : 0)) / 2;
    editCapsule_->setFrame({left, bottom + editMargin, editSize.width, editSize.height});
    // From under the other one.
    resetCapsule_->setFrame(
        {left + editSize.width + (isEditing_ ? resetGap : -resetSize.width),
         bottom + editMargin,
         resetSize.width,
         resetSize.height}
    );
    resetCapsule_->setAlpha(isEditing_ ? 1 : 0);
    setPreferredContentSize({width, bottom + editSize.height + 2 * editMargin});
}

void ControlCenterController::layoutMarks(
    Control control, lightmorph::Rect frame, bool isOther, bool isShown
) {
    const Tile &tile = tiles_.at(control);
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
    const auto show = [this](const std::shared_ptr<View> &mark, lightmorph::Point middle, bool isShown) {
        const auto gone = lightmorph::Transform3D::scale(goneScale, goneScale);
        if (isShown) {
            if (!mark->superview()) {
                View::performWithoutAnimation([&] {
                    marks_->contentView()->addSubview(mark);
                    mark->setCenter(middle);
                    mark->setTransform(gone);
                });
            }
            mark->setCenter(middle);
            mark->setAlpha(1);
            mark->setTransform(lightmorph::Transform3D::identity);
        } else if (mark->superview()) {
            // Glass that melts with other glass is seen for as long as it is there: it does not fade, nor
            // hides, with what it is in.
            View::animate(
                ringsFade,
                [&] {
                    mark->setCenter(middle);
                    mark->setAlpha(0);
                    mark->setTransform(gone);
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
        show(
            tile.grip,
            {frame.origin.x + frame.size.width - inset, frame.origin.y + frame.size.height - inset},
            isEdited && !isOther && (!drag_ || (isUnderPointer && drag_->stretched))
        );
    }
    const std::string label = (isOther ? "Add " : "Remove ") + std::string(tile.name);
    if (tile.badge->accessibilityLabel() != label) {
        View::performWithoutAnimation([&] {
            const auto parts = tile.badge->subviews();
            if (parts.size() > 1) {
                parts.back()->removeFromSuperview();
            }
            const auto symbol = makeSymbol(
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
    show(tile.badge, {frame.origin.x + badgeInset, frame.origin.y + badgeInset}, isEdited && !drag_);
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
        slots[index + 1]->setAlpha(index < count && !isTaken ? 1 : 0);
    }
    const bool hasTarget = drag_ && drag_->to && !drag_->stretched;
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
    resetTitle_->setText(isResetting ? "Sure?" : "Reset");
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
    const char *title = isEditing ? "Done" : "Edit Controls";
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
        if (place.isRemoved || place.column != ControlPlace::none) {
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

void ControlCenterController::resize(Control control, int width) {
    auto to = arranged_.at(control);
    to.width = width;
    to.column = std::min(to.column, gridColumns - width);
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
        const auto &widths = tiles_.at(*control).widths;
        std::vector<std::shared_ptr<MenuElement>> sizes;
        for (size_t index = 0; widths.size() > 1 && index < widths.size(); ++index) {
            const auto size =
                action(names.at(index), [control = *control, width = widths[index]](auto &self) {
                    if (self.arranged_.contains(control)) {
                        self.resize(control, width);
                    }
                });
            size->setState(
                widths[index] == place->second.width ? MenuElementState::On : MenuElementState::Off
            );
            sizes.push_back(size);
        }
        if (!sizes.empty()) {
            elements.push_back(Menu::create({}, nullptr, {}, MenuOptions::DisplayInline, std::move(sizes)));
        }
        elements.push_back(action("Remove", [control = *control](auto &self) {
            if (self.arranged_.contains(control)) {
                self.remove(control);
            }
        }));
    } else {
        elements.push_back(action("Add", [control = *control](auto &self) {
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
                stretch(gesture.translation().x);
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
            stretch(gesture.translation().x);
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

void ControlCenterController::stretch(double by) {
    const Tile &tile = tiles_.at(drag_->control);
    const double spacing = spacingOf(true);
    const double pitch = tileSide + spacing;
    const auto lengthOf = [&](int width) { return width * pitch - spacing; };
    auto frame = *drag_->stretched;
    const double wanted = frame.size.width + by;
    auto to = drag_->places.at(drag_->control);
    to.width =
        std::ranges::min(tile.widths, {}, [&](int width) { return std::abs(lengthOf(width) - wanted); });
    to.column = std::min(to.column, gridColumns - to.width);
    frame.size.width = std::lerp(lengthOf(to.width), wanted, stretchFollowing);
    const auto show = [&] {
        tile.view->setFrame(frame);
        layoutMarks(drag_->control, frame, false);
    };
    if (to != drag_->to) {
        drag_->to = to;
        arranged_ = moveControl(drag_->places, drag_->control, to);
        animateCards(*view(), [&] {
            setColumns(*tile.view, to.width);
            show();
            layoutTiles();
        });
    } else {
        // What is still on its way to a size goes on from there.
        View::performWithoutAnimation(show);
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
    wifi_->setSubtitle(!state.isOn ? "Off" : joined != state.networks.end() ? joined->name : "On");
    wifi_->setOn(state.isOn, true);
    setPresent(Control::WiFi, state.isPresent);
}

void ControlCenterController::setBluetooth(const BluetoothState &state) {
    bluetooth_->setSubtitle(state.isOn ? "On" : "Off");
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
    focus_->setSubtitle(quiet ? quietText(*quiet, currentCalendarDate()) : "Off");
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

void ControlCenterController::setMedia(const std::optional<MediaItem> &item) {
    nowPlaying_->setItem(item);
}

} // namespace dewmorph
