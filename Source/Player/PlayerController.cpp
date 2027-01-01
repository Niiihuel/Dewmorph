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
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;
using lightmorph::Size;

// That of QuickTime, over the video.
const Color titleGround(0.16F, 0.155F, 0.15F, 0.88F);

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

    top_ = TitleBar::create();
    top_->setBackgroundColor(titleGround);
    top_->setTitle(name_);
    top_->setMenu(
        Menu::create(
            {Action::create(tr("Open"), [this](Action &) { actions_.choose(); }),
             Action::create(tr("Full Screen"), [this](Action &) { actions_.fillScreen(true); })}
        )
    );
    // Inside it, for the pointer over them to be over the video still: beside it, they would leave and come
    // back.
    player_->addSubview(top_);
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
    top_->setFrame({0, 0, size.width, TitleBar::height});
}

bool PlayerController::isGrip(Point point) const {
    return top_ && !player_->isFullScreen() && !presentedViewController() &&
           isGripOver(*player_, point, TitleBar::height);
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
