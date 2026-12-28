//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Island/IslandView.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Notifications/BannersView.h"
#include "Status/StatusBar.h"

namespace dewmorph {

// The header of the desktop: the island in its middle, the icons at its right, and under them the
// notifications that come.
class BarController final : public morphglass::ViewController {
    public:
    // As tall as the menu bar of a Mac with a notch.
    static constexpr int height = 38;

    // Of its view, where the island has room to open over the windows.
    static constexpr int panelHeight = 320;

    // `moved` gets the frames where the island and the notifications are going to be, for the panel to take
    // the pointer there.
    BarController(
        IslandView::VolumeHandler setVolume,
        MediaActions media,
        StatusActions status,
        std::function<void(const std::vector<lightmorph::Rect> &)> moved,
        StatusBar::Room room
    )
        : setVolume_(std::move(setVolume)), media_(std::move(media)), statusActions_(std::move(status)),
          moved_(std::move(moved)), room_(std::move(room)) {}

    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    // Once its view is loaded. The menus ask for it too.
    void setDoNotDisturb(const Quiet &quiet);

    const std::shared_ptr<IslandView> &island() const {
        return island_;
    }

    const std::shared_ptr<StatusBar> &status() const {
        return status_;
    }

    const std::shared_ptr<BannersView> &banners() const {
        return banners_;
    }

    private:
    void layoutIsland();

    void tellMoved() const;

    IslandView::VolumeHandler setVolume_;
    MediaActions media_;
    StatusActions statusActions_;
    std::function<void(const std::vector<lightmorph::Rect> &)> moved_;
    StatusBar::Room room_;
    std::shared_ptr<IslandView> island_;
    std::shared_ptr<StatusBar> status_;
    std::shared_ptr<BannersView> banners_;
    lightmorph::Rect islandFrame_{};
};

} // namespace dewmorph
