//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Bar/BarController.h"

namespace dewmorph {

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
        room_.grow(isTall);
        if (!isTall) {
            banners_->setHeld(false);
        }
    };
    room.showsNotifications = [this] { return banners_->takenRect().size.width > 0; };
    room.seen = [this] { banners_->skip(); };
    statusActions_.setDoNotDisturb = [this, keep = statusActions_.setDoNotDisturb](Quiet quiet) {
        setDoNotDisturb(quiet);
        keep(quiet);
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
    moved_({islandFrame_, banners_->takenRect()});
}

} // namespace dewmorph
