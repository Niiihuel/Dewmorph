//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "ControlCenter/ControlCenterController.h"
#include "Applications/ApplicationIcon.h"
#include "ControlCenter/SliderRow.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ControlTile/ControlTile.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NowPlayingView/NowPlayingView.h"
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

// What is behind what the kit has no tile for: a card that lets the glass of the panel through.
class Card : public View {
    public:
    void install(lightmorph::Size size) {
        setBounds({0, 0, size.width, size.height});
        setHighlighted(false);
        layer()->setCornerRadius(tileCornerRadius);
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        const auto hover = std::make_shared<HoverGestureRecognizer>();
        hover->addTarget(std::static_pointer_cast<Card>(shared_from_this()), &Card::hover);
        addGestureRecognizer(hover);
    }

    private:
    void hover(HoverGestureRecognizer &gesture) {
        const bool isOver =
            gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
        View::animate(0.15, [&] { setHighlighted(isOver); });
    }

    void setHighlighted(bool highlighted) {
        setBackgroundColor((highlighted ? Color::secondarySystemGroupedBackground()
                                        : Color::systemGroupedBackground())
                               .withAlphaComponent(MenuController::cardAlpha));
    }
};

} // namespace

// Its title opens what it is about, when there is anything.
class ControlCenterController::SliderTile final : public Card {
    public:
    static std::shared_ptr<SliderTile>
    create(const char *title, std::shared_ptr<SliderRow> row, const std::function<void()> &open = {}) {
        const auto tile = std::make_shared<SliderTile>();
        tile->install({contentWidth, tileSide});
        const auto label = std::make_shared<Label>();
        label->setFont(Font::systemFont(titleSize, FontWeight::Semibold));
        label->setTextColor(Color::label());
        label->setText(title);
        const auto size = label->sizeThatFits({contentWidth, tileSide});
        label->setFrame({sliderTitle.x, sliderTitle.y, size.width, size.height});
        tile->addSubview(label);
        const auto fitting = row->sizeThatFits({open ? rowBesideOutputs : contentWidth, tileSide});
        row->setFrame({0, sliderMiddle - fitting.height / 2, fitting.width, fitting.height});
        tile->addSubview(row);
        tile->row_ = std::move(row);
        if (open) {
            const auto add = [&](lightmorph::Rect frame, std::string name) {
                const auto button = std::make_shared<Button>();
                button->setFrame(frame);
                button->setAccessibilityLabel(std::move(name));
                button->addAction([open](const auto &) { open(); }, ControlEvent::PrimaryActionTriggered);
                tile->addSubview(button);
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
    const std::function<void()> &openSound
)
    : mediaActions_(std::make_shared<MediaActions>(actions.media)) {
    const auto tile = [](const char *symbol, const char *title, auto set, std::function<void()> open) {
        const auto tile = ControlTile::create(symbol, title, ControlTileSize::Medium);
        // The panel is of glass already.
        tile->setShowsGlass(false);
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

    // shortcut: as wide as the sliders, since there is nothing to put beside it; give it two columns when
    // there is.
    quiet_ = tile("moon.fill", "Do Not Disturb", actions.setDoNotDisturb, {});
    quiet_->setOnTintColor(Color::systemIndigo());
    quiet_->setBounds({0, 0, contentWidth, tileSide});

    const auto media = std::make_shared<Card>();
    const double side = 2 * pitch - ControlTile::spacing;
    media->install({side, side});
    nowPlaying_ = NowPlayingView::create(nullptr, NowPlayingStyle::Tile);
    nowPlaying_->setOverrideUserInterfaceStyle(UserInterfaceStyle::Unspecified);
    nowPlaying_->setFrame({0, 0, side, side});
    media->addSubview(nowPlaying_);
    media_ = media;

    display_ = SliderTile::create("Display", SliderRow::brightness(actions.setBrightness));
    sound_ = SliderTile::create(
        "Sound",
        SliderRow::volume([this, set = actions.setVolume](double volume) { set(outputNodes_, volume); }),
        openSound
    );
}

void ControlCenterController::viewDidLoad() {
    ViewController::viewDidLoad();
    for (const std::shared_ptr<View> &tile :
         std::initializer_list<std::shared_ptr<View>>{wifi_, bluetooth_, media_, quiet_, display_, sound_}) {
        view()->addSubview(tile);
    }
    layoutTiles();
}

void ControlCenterController::layoutTiles() {
    const auto place = [](const std::shared_ptr<View> &tile, int column, int row) {
        const auto size = tile->bounds().size;
        tile->setFrame({margin + column * pitch, margin + row * pitch, size.width, size.height});
    };
    for (const auto &tile : {wifi_, bluetooth_}) {
        const auto size = tile->sizeThatFits({});
        tile->setBounds({0, 0, size.width, size.height});
    }
    place(wifi_, 0, 0);
    place(bluetooth_, 0, wifi_->isHidden() ? 0 : 1);
    place(media_, 2, 0);
    place(quiet_, 0, 2);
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

void ControlCenterController::setDoNotDisturb(bool isOn) {
    quiet_->setSubtitle(isOn ? "On" : "Off");
    quiet_->setOn(isOn, true);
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
