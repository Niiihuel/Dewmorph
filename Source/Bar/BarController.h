//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Island/IslandView.h"
#include "Morphglass/Controllers/ViewController.h"

namespace dewmorph {

// The header of the desktop. For now, only the island in its middle.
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
        std::function<void(lightmorph::Rect)> islandMoved
    )
        : setVolume_(std::move(setVolume)), media_(std::move(media)), islandMoved_(std::move(islandMoved)) {}

    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    const std::shared_ptr<IslandView> &island() const {
        return island_;
    }

    private:
    void layoutIsland();

    IslandView::VolumeHandler setVolume_;
    MediaActions media_;
    std::function<void(lightmorph::Rect)> islandMoved_;
    std::shared_ptr<IslandView> island_;
};

} // namespace dewmorph
