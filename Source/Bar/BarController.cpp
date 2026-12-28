//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Bar/BarController.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include <cstdio>

namespace dewmorph {
namespace {

constexpr double tallestScreen = 10000;
// For the menu that asked for it to be gone from the screen too.
constexpr double screenshotDelay = 0.1;

} // namespace

void BarController::viewDidLoad() {
    ViewController::viewDidLoad();
    banners_ =
        BannersView::create(statusActions_.notifications, room_.picture, height, [this] { tellMoved(); });
    view()->addSubview(banners_);
    island_ = IslandView::create([this] { layoutIsland(); }, setVolume_, media_);
    view()->addSubview(island_);
    // A menu asks for the picture before it opens, and the panel is tall until it is gone.
    StatusBar::Room room = room_;
    room.picture = [this](lightmorph::Rect part) {
        const auto picture = banners_->cleared(room_.picture(part), part.origin);
        banners_->setHeld(true);
        return picture;
    };
    room.grow = [this](bool isTall) {
        hasMenu_ = isTall;
        updateHeight();
        if (!isTall) {
            banners_->setHeld(false);
            if (std::exchange(wantsScreenshot_, false)) {
                screenshotTimer_ =
                    morphglass::Timer::create(screenshotDelay, false, [this](auto &) { takeScreenshot(); });
                view()->window()->eventDispatcher()->addTimer(screenshotTimer_);
            }
        }
    };
    room.showsNotifications = [this] { return banners_->takenRect().size.width > 0; };
    room.seen = [this] { banners_->skip(); };
    statusActions_.setDoNotDisturb = [this, keep = statusActions_.setDoNotDisturb](Quiet quiet) {
        setDoNotDisturb(quiet);
        keep(quiet);
    };
    statusActions_.takeScreenshot = [this] {
        wantsScreenshot_ = true;
        status_->open({});
    };
    status_ = StatusBar::create(
        statusActions_, std::move(room), std::static_pointer_cast<ViewController>(shared_from_this())
    );
    view()->addSubview(status_);
    // The popovers have their own.
    addKeyCommand({.key = morphglass::Key::Escape, .modifiers = 0, .handler = [this] { status_->open({}); }});
}

void BarController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    layoutIsland();
    // It does not grow with the panel.
    banners_->setFrame({0, 0, view()->bounds().size.width, panelHeight});
    status_->setFrame({0, 0, view()->bounds().size.width, height});
    if (const auto &center = status_->notificationCenter()) {
        center->setFrame(view()->bounds());
    }
    // It waits for the panel to reach its corner.
    if (thumbnail_ && !isThumbnailLeaving_ && view()->bounds().size.height > panelHeight) {
        thumbnail_->enter(view()->bounds().size);
        tellMoved();
    }
}

void BarController::updateHeight() {
    room_.grow(hasMenu_ || thumbnail_);
}

// shortcut: a menu that opens while the thumbnail is there has it behind its glass, in that corner; clear it
// from the picture as the notifications are if one ever reaches there.
void BarController::takeScreenshot() {
    removeThumbnail(false);
    const auto picture = room_.picture({0, 0, view()->bounds().size.width, tallestScreen});
    if (!picture) {
        std::fprintf(stderr, "Dewmorph: the compositor gives no picture of the screen\n");
        return;
    }
    statusActions_.saveScreenshot(picture, [this](const auto &file, const auto &thumbnail) {
        if (!thumbnail) {
            removeThumbnail(true);
            return;
        }
        removeThumbnail(false);
        thumbnail_ = ThumbnailView::create(
            thumbnail,
            [this, file] { statusActions_.openScreenshot(file); },
            [this] { removeThumbnail(true); }
        );
        view()->addSubview(thumbnail_);
        updateHeight();
        view()->setNeedsLayout();
    });
}

void BarController::removeThumbnail(bool isSlow) {
    if (!thumbnail_) {
        return;
    }
    if (isSlow) {
        isThumbnailLeaving_ = true;
        thumbnail_->leave([this, leaving = std::weak_ptr(thumbnail_)] {
            if (thumbnail_ == leaving.lock()) {
                removeThumbnail(false);
            }
        });
        return;
    }
    isThumbnailLeaving_ = false;
    thumbnail_->removeFromSuperview();
    thumbnail_.reset();
    updateHeight();
    tellMoved();
}

void BarController::setDoNotDisturb(const Quiet &quiet) {
    banners_->setQuiet(quiet.has_value());
    status_->setDoNotDisturb(quiet);
}

void BarController::layoutIsland() {
    // It opens downward, from where it rests in the middle of the bar.
    static constexpr double top = 4;
    static_assert(top + IslandView::largestSize.height <= panelHeight);
    const lightmorph::Size size = island_->size();
    const lightmorph::Rect frame{
        (view()->bounds().size.width - size.width) / 2, top, size.width, size.height
    };
    island_->setFrame(frame);
    islandFrame_ = frame;
    tellMoved();
}

void BarController::tellMoved() const {
    moved_({islandFrame_, banners_->takenRect(), thumbnail_ ? thumbnail_->takenRect() : lightmorph::Rect{}});
}

} // namespace dewmorph
