//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Wallpaper/WallpaperView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include <algorithm>

namespace dewmorph {
namespace {
using namespace morphglass;

// In seconds: as it is, and then until it rests.
constexpr double wholeTime = 2.5;
constexpr double slowingTime = 2.5;

} // namespace

std::shared_ptr<WallpaperView>
WallpaperView::create(const std::shared_ptr<const Image> &picture, Opener open) {
    std::shared_ptr<WallpaperView> view(new WallpaperView());
    view->open_ = std::move(open);
    view->picture_ = std::make_shared<ImageView>(picture);
    view->picture_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    view->picture_->setClipsToBounds(true);
    view->addSubview(view->picture_);
    view->setUserInteractionEnabled(false);
    return view;
}

void WallpaperView::layoutSubviews() {
    View::layoutSubviews();
    picture_->setFrame(bounds());
}

void WallpaperView::play() {
    if (!player_ && open_) {
        player_ = open_();
        player_->setMuted(true);
        player_->setRepeating(true);
    }
    if (!player_ || traitCollection().accessibilityReduceMotion) {
        return;
    }
    isPlaying_ = true;
    rests_ = false;
    start_.reset();
    due_ = 0;
    player_->play();
    setNeedsAnimationUpdate();
}

void WallpaperView::playAndRest() {
    play();
    rests_ = true;
}

void WallpaperView::pause() {
    isPlaying_ = false;
    if (player_) {
        player_->pause();
    }
}

bool WallpaperView::advanceAnimations(double timestamp) {
    const bool pending = View::advanceAnimations(timestamp);
    if (!isPlaying_) {
        return pending;
    }
    player_->setDisplayTime(timestamp);
    player_->update();
    if (const auto frame = player_->frame()) {
        picture_->setImage(frame);
    }
    if (!player_->error().empty()) {
        isPlaying_ = false;
        return pending;
    }
    // Its time begins with its first frame.
    if (!start_ && !player_->isWaiting()) {
        start_ = timestamp;
        last_ = timestamp;
    }
    const double passed = start_ ? timestamp - *start_ : 0;
    if (rests_ && passed >= wholeTime + slowingTime) {
        pause();
        return pending;
    }
    // Another speed has the player look for its place again, which is seen: it stops for a part of the
    // frames.
    if (rests_ && passed > wholeTime) {
        const double step = timestamp - last_;
        due_ += step * (1 - (passed - wholeTime) / slowingTime);
        const bool goes = due_ >= step;
        due_ -= goes ? step : 0;
        if (goes != player_->isPlaying()) {
            goes ? player_->play() : player_->pause();
        }
    }
    last_ = timestamp;
    return true;
}

WallpaperView::Opener playerOf(const std::filesystem::path &video) {
    return video.empty() ? WallpaperView::Opener() : [video] { return MediaPlayer::open(video); };
}

} // namespace dewmorph
