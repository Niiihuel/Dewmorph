//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Island/IslandView.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Status/StatusBar.h"

namespace dewmorph {

// The header of the desktop: the island in its middle, and the icons at its right.
class BarController final : public morphglass::ViewController {
    public:
    // As tall as the menu bar of a Mac with a notch.
    static constexpr int height = 38;

    // Of its view, where the island has room to open over the windows.
    static constexpr int panelHeight = 320;

    // `islandMoved` gets the frame where the island is going to be, for the panel to take the pointer there.
    BarController(
        IslandView::VolumeHandler setVolume,
        MediaActions media,
        StatusActions status,
        std::function<void(lightmorph::Rect)> islandMoved,
        StatusBar::Room room
    )
        : setVolume_(std::move(setVolume)), media_(std::move(media)), statusActions_(std::move(status)),
          islandMoved_(std::move(islandMoved)), room_(std::move(room)) {}

    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    // Escape closes the menu that is open.
    bool handleKeyEvent(const morphglass::KeyEvent &event) override;

    const std::shared_ptr<IslandView> &island() const {
        return island_;
    }

    const std::shared_ptr<StatusBar> &status() const {
        return status_;
    }

    private:
    void layoutIsland();

    IslandView::VolumeHandler setVolume_;
    MediaActions media_;
    StatusActions statusActions_;
    std::function<void(lightmorph::Rect)> islandMoved_;
    StatusBar::Room room_;
    std::shared_ptr<IslandView> island_;
    std::shared_ptr<StatusBar> status_;
};

} // namespace dewmorph
