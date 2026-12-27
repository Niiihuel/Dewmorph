//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Bar/BarController.h"

namespace dewmorph {

void BarController::viewDidLoad() {
    ViewController::viewDidLoad();
    island_ = IslandView::create([this] { layoutIsland(); }, setVolume_, media_);
    view()->addSubview(island_);
    status_ = StatusBar::create(height, statusActions_, room_);
    view()->addSubview(status_);
}

void BarController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    layoutIsland();
    status_->setFrame(view()->bounds());
}

bool BarController::handleKeyEvent(const morphglass::KeyEvent &event) {
    if (event.pressed && event.key == morphglass::Key::Escape && status_->menu()) {
        status_->close();
        return true;
    }
    return ViewController::handleKeyEvent(event);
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
    islandMoved_(frame);
}

} // namespace dewmorph
