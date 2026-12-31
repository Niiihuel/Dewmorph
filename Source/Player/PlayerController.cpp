//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Player/PlayerController.h"
#include "Files/FilesParts.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;
using lightmorph::Size;

constexpr double topHeight = 52;
constexpr double buttonSide = 32;
constexpr double margin = 10;
constexpr double screenShare = 0.8;

} // namespace

Size PlayerController::windowSize(Size video, Size screen) {
    const double scale =
        std::min({1.0, screen.width * screenShare / video.width, screen.height * screenShare / video.height});
    const double least = std::max(leastSize.width / video.width, leastSize.height / video.height);
    const double used = std::max(scale, least);
    return {std::round(video.width * used), std::round(video.height * used)};
}

void PlayerController::viewDidLoad() {
    ViewController::viewDidLoad();
    view()->setBackgroundColor(Color::black());
    player_ = PlayerView::create(media_);
    player_->setControlsStyle(PlayerControlsStyle::Floating);
    player_->setFullScreenHandler(actions_.fillScreen);
    view()->addSubview(player_);

    top_ = std::make_shared<View>();
    glass_ = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    glass_->setContinuousCornerRadius(buttonSide / 2);
    top_->addSubview(glass_);
    close_ = std::make_shared<Control>();
    close_->setAccessibilityLabel(tr("Close"));
    close_->addSubview(makeSymbol("xmark", 12, Color::label()));
    close_->addAction([this](const auto &) { actions_.close(); }, ControlEvent::TouchUpInside);
    glass_->contentView()->addSubview(close_);
    title_ = std::make_shared<Label>();
    title_->setFont(Font::systemFont(13, FontWeight::Semibold));
    title_->setTextColor(Color::white());
    title_->setTextAlignment(TextAlignment::Center);
    title_->setText(name_);
    title_->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
    title_->layer()->setShadowOpacity(0.6F);
    title_->layer()->setShadowRadius(4);
    title_->layer()->setShadowOffset({0, 0});
    top_->addSubview(title_);
    view()->addSubview(top_);
    player_->setControlsVisibilityHandler([this](bool isVisible) { top_->setAlpha(isVisible ? 1 : 0); });

    for (const char *input : {"w", "q"}) {
        addKeyCommand({.input = input, .handler = actions_.close});
    }
    addKeyCommand({.input = "o", .handler = actions_.choose});
    // `top_` lives as long as this.
    media_->addObserver(top_, [this] { update(); });
    media_->play();
}

void PlayerController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    // It is all over a video, whatever the appearance is.
    view()->window()->setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
    player_->becomeFirstResponder();
}

void PlayerController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto size = view()->bounds().size;
    player_->setFrame(view()->bounds());
    top_->setFrame({0, 0, size.width, topHeight});
    glass_->setFrame({margin, margin, buttonSide, buttonSide});
    close_->setFrame({0, 0, buttonSide, buttonSide});
    close_->subviews().front()->setFrame(close_->bounds());
    const double side = 2 * margin + buttonSide;
    title_->setFrame({side, margin, std::max(0.0, size.width - 2 * side), buttonSide});
}

bool PlayerController::isGrip(Point point) const {
    return top_ && point.y < topHeight && !player_->isFullScreen() &&
           !(point.x < 2 * margin + buttonSide && top_->alpha() > 0) && !presentedViewController();
}

void PlayerController::update() {
    if (const bool plays = media_->isPlaying(); plays != isPlaying_) {
        isPlaying_ = plays;
        actions_.play(plays);
    }
    if (const auto frame = media_->frame(); frame && !hasSize_ && frame->pixelSize().width > 0) {
        hasSize_ = true;
        actions_.resize(frame->pixelSize());
    }
    if (!media_->error().empty() && !hasFailed_) {
        hasFailed_ = true;
        const auto alert = AlertController::create("“" + name_ + tr("” cannot be opened"), media_->error());
        const auto okay = AlertAction::create("OK", AlertAction::Style::Cancel, [this](AlertAction &) {
            actions_.close();
        });
        alert->addAction(okay);
        alert->setPreferredAction(okay);
        present(alert);
    }
}

} // namespace dewmorph
