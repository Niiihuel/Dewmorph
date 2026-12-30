//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include "Morphglass/Views/PlayerView/PlayerView.h"
#include <functional>
#include <memory>
#include <string>

namespace morphglass {
class Control;
class ImageView;
class Label;
class VisualEffectView;
} // namespace morphglass

namespace dewmorph {

struct PlayerActions {
    // Once the size of the video is known.
    std::function<void(lightmorph::Size)> resize;
    // Whether it moves now, for the screen to stay on.
    std::function<void(bool)> play;
    std::function<void(bool)> fillScreen;
    // For another video.
    std::function<void()> choose;
    std::function<void()> close;
};

// A video and nothing else, as in the QuickTime Player: what closes it and its name are over it, and come and
// leave with the controls.
class PlayerController final : public morphglass::ViewController {
    public:
    static constexpr lightmorph::Size usualSize{960, 540};
    // The panel of the controls fits in it.
    static constexpr lightmorph::Size leastSize{500, 282};

    // As large as the video, within this part of the screen.
    static lightmorph::Size windowSize(lightmorph::Size video, lightmorph::Size screen);

    PlayerController(std::string name, std::shared_ptr<morphglass::MediaPlayer> player, PlayerActions actions)
        : name_(std::move(name)), media_(std::move(player)), actions_(std::move(actions)) {}

    // Whether a press there moves the window.
    bool isGrip(lightmorph::Point point) const;

    const std::shared_ptr<morphglass::PlayerView> &player() const {
        return player_;
    }

    const std::shared_ptr<morphglass::Control> &closeButton() const {
        return close_;
    }

    protected:
    void viewDidLoad() override;

    void viewDidAppear(bool animated) override;

    void viewDidLayoutSubviews() override;

    private:
    void update();

    const std::string name_;
    const std::shared_ptr<morphglass::MediaPlayer> media_;
    const PlayerActions actions_;
    std::shared_ptr<morphglass::PlayerView> player_;
    // What is over the video beside the controls.
    std::shared_ptr<morphglass::View> top_;
    std::shared_ptr<morphglass::VisualEffectView> glass_;
    std::shared_ptr<morphglass::Control> close_;
    std::shared_ptr<morphglass::Label> title_;
    bool isPlaying_ = false;
    bool hasSize_ = false;
    bool hasFailed_ = false;
};

} // namespace dewmorph
