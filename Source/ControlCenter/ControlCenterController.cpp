//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "ControlCenter/ControlCenterController.h"
#include "Applications/ApplicationIcon.h"
#include "ControlCenter/SliderRow.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ControlTile/ControlTile.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NowPlayingView/NowPlayingView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>

namespace dewmorph {
namespace {
using namespace morphglass;

// Measured on the Control Center of macOS 26, as the kit's tiles.
constexpr double tileSide = 64;
constexpr double pitch = tileSide + ControlTile::spacing;
constexpr double contentWidth = 4 * pitch - ControlTile::spacing;
constexpr double margin = 8;
constexpr double tileCornerRadius = 32;
constexpr lightmorph::Point sliderTitle{16, 11};
constexpr double titleSize = 12;
constexpr double sliderMiddle = 42;
// The button at the end of the sound's, and the room that it leaves.
constexpr double outputsSide = 26;
constexpr double outputsLeft = 252;
constexpr double outputsSymbol = 14;
constexpr double rowBesideOutputs = 258;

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

    void install(lightmorph::Size size) {
        setBounds({0, 0, size.width, size.height});
        setContinuousCornerRadius(tileCornerRadius);
        surface_->setFrame(bounds());
        surface_->layer()->setCornerRadius(tileCornerRadius);
        surface_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        surface_->setBackgroundColor(tileFill(isGlass_, false));
        contentView()->addSubview(surface_);
        const auto hover = std::make_shared<HoverGestureRecognizer>();
        hover->addTarget(std::static_pointer_cast<Card>(shared_from_this()), &Card::hover);
        addGestureRecognizer(hover);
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
        tile->install({contentWidth, tileSide});
        const auto label = std::make_shared<Label>();
        label->setFont(Font::systemFont(titleSize, FontWeight::Semibold));
        label->setTextColor(Color::label());
        label->setText(title);
        const auto size = label->sizeThatFits({contentWidth, tileSide});
        label->setFrame({sliderTitle.x, sliderTitle.y, size.width, size.height});
        tile->contentView()->addSubview(label);
        const auto fitting = row->sizeThatFits({open ? rowBesideOutputs : contentWidth, tileSide});
        row->setFrame({0, sliderMiddle - fitting.height / 2, fitting.width, fitting.height});
        tile->contentView()->addSubview(row);
        tile->row_ = std::move(row);
        if (open) {
            const auto add = [&](lightmorph::Rect frame, std::string name) {
                const auto button = std::make_shared<Button>();
                button->setFrame(frame);
                button->setAccessibilityLabel(std::move(name));
                button->addAction([open](const auto &) { open(); }, ControlEvent::PrimaryActionTriggered);
                tile->contentView()->addSubview(button);
                return button;
            };
            add({0, 0, contentWidth, sliderMiddle - outputsSide / 2}, title);
            const auto outputs =
                add({outputsLeft, sliderMiddle - outputsSide / 2, outputsSide, outputsSide}, "Output");
            outputs->setBackgroundColor(Color::label().withAlphaComponent(0.22));
            outputs->layer()->setCornerRadius(outputsSide / 2);
            const auto symbol = std::make_shared<ImageView>(
                Image::systemNamed("airplay.audio", ImageSymbolConfiguration::withPointSize(outputsSymbol))
            );
            symbol->setTintColor(Color::label());
            symbol->setContentGravity(lightmorph::ContentGravity::Center);
            symbol->setFrame({0, 0, outputsSide, outputsSide});
            outputs->addSubview(symbol);
        }
        return tile;
    }

    void setValue(double value) {
        row_->setValue(value);
    }

    private:
    std::shared_ptr<SliderRow> row_;
};

ControlCenterController::ControlCenterController(
    const StatusActions &actions,
    std::function<void()> openWiFi,
    std::function<void()> openBluetooth,
    const std::function<void()> &openSound,
    std::function<void()> openFocus,
    bool isGlass
)
    : mediaActions_(std::make_shared<MediaActions>(actions.media)) {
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

    const auto media = std::make_shared<Card>(isGlass);
    const double side = 2 * pitch - ControlTile::spacing;
    media->install({side, side});
    nowPlaying_ = NowPlayingView::create(nullptr, NowPlayingStyle::Tile);
    nowPlaying_->setOverrideUserInterfaceStyle(UserInterfaceStyle::Unspecified);
    nowPlaying_->setFrame({0, 0, side, side});
    media->contentView()->addSubview(nowPlaying_);
    media_ = media;

    display_ = SliderTile::create("Display", SliderRow::brightness(actions.setBrightness), isGlass);
    sound_ = SliderTile::create(
        "Sound",
        SliderRow::volume([this, set = actions.setVolume](double volume) { set(outputNodes_, volume); }),
        isGlass,
        openSound
    );
}

void ControlCenterController::viewDidLoad() {
    ViewController::viewDidLoad();
    for (const std::shared_ptr<View> &tile : std::initializer_list<std::shared_ptr<View>>{
             wifi_, bluetooth_, media_, focus_, dark_, night_, display_, sound_
         }) {
        view()->addSubview(tile);
    }
    layoutTiles();
}

void ControlCenterController::layoutTiles() {
    const auto place = [](const std::shared_ptr<View> &tile, int column, int row) {
        const auto size = tile->bounds().size;
        tile->setFrame({margin + column * pitch, margin + row * pitch, size.width, size.height});
    };
    for (const auto &tile : {wifi_, bluetooth_, focus_, dark_, night_}) {
        const auto size = tile->sizeThatFits({});
        tile->setBounds({0, 0, size.width, size.height});
    }
    place(wifi_, 0, 0);
    place(bluetooth_, 0, wifi_->isHidden() ? 0 : 1);
    place(media_, 2, 0);
    place(focus_, 0, 2);
    place(dark_, 2, 2);
    place(night_, dark_->isHidden() ? 2 : 3, 2);
    int rows = 3;
    for (const auto &tile : {display_, sound_}) {
        if (!tile->isHidden()) {
            place(tile, 0, rows++);
        }
    }
    setPreferredContentSize({contentWidth + 2 * margin, rows * pitch - ControlTile::spacing + 2 * margin});
}

void ControlCenterController::setNetwork(const NetworkState &state) {
    const auto joined = std::ranges::find(state.networks, true, &WiFiNetwork::isJoined);
    wifi_->setSymbol(state.isOn ? "wifi" : "wifi.slash");
    wifi_->setSubtitle(!state.isOn ? "Off" : joined != state.networks.end() ? joined->name : "On");
    wifi_->setOn(state.isOn, true);
    wifi_->setHidden(!state.isPresent);
    layoutTiles();
}

void ControlCenterController::setBluetooth(const BluetoothState &state) {
    bluetooth_->setSubtitle(state.isOn ? "On" : "Off");
    bluetooth_->setOn(state.isOn, true);
    bluetooth_->setHidden(!state.isPresent);
    layoutTiles();
}

void ControlCenterController::setBrightness(std::optional<double> level) {
    display_->setHidden(!level);
    display_->setValue(level.value_or(0));
    layoutTiles();
}

void ControlCenterController::setOutput(const std::optional<AudioStream> &output) {
    outputNodes_ = output ? output->nodes : std::vector<uint32_t>{};
    sound_->setHidden(!output);
    sound_->setValue(heardVolume(output));
    layoutTiles();
}

void ControlCenterController::setDoNotDisturb(const Quiet &quiet) {
    focus_->setSubtitle(quiet ? quietText(*quiet, currentCalendarDate()) : "Off");
    focus_->setOn(quiet.has_value(), true);
}

void ControlCenterController::setDark(std::optional<bool> isDark) {
    dark_->setOn(isDark.value_or(false), true);
    dark_->setHidden(!isDark);
    layoutTiles();
}

void ControlCenterController::setNightShift(std::optional<bool> isOn) {
    night_->setOn(isOn.value_or(false), true);
    night_->setHidden(!isOn);
    layoutTiles();
}

void ControlCenterController::setMedia(const std::optional<MediaItem> &item) {
    if (!item) {
        player_.reset();
        nowPlaying_->setPlayer(nullptr);
        nowPlaying_->setTrackHandler({});
        nowPlaying_->setNowPlaying(nullptr, "Not Playing", "");
        return;
    }
    if (player_ && player_->item().player == item->player) {
        player_->setItem(*item);
    } else {
        player_ = std::make_shared<ItemPlayer>(*item, mediaActions_);
        nowPlaying_->setPlayer(player_);
    }
    nowPlaying_->setNowPlaying(
        item->artwork ? item->artwork->image : applicationIcon(item->iconNames), item->title, item->artist
    );
    nowPlaying_->setTrackHandler(
        item->canGoNext || item->canGoPrevious ? [player = player_](bool forward) { player->skip(forward); }
                                               : std::function<void(bool)>()
    );
}

} // namespace dewmorph
