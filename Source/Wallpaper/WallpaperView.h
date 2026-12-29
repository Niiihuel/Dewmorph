//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include "Morphglass/Views/View/View.h"
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>

namespace morphglass {
class ImageView;
} // namespace morphglass

namespace dewmorph {

// A wallpaper, which covers the view. One that moves is its picture until it is played.
class WallpaperView final : public morphglass::View {
    public:
    // What plays it, which is asked for the first time that it is needed.
    using Opener = std::function<std::shared_ptr<morphglass::MediaPlayer>()>;

    static std::shared_ptr<WallpaperView>
    create(const std::shared_ptr<const morphglass::Image> &picture, Opener open);

    // From where it is, over and over.
    void play();

    // As play(), and in a few seconds it slows down until it rests, as those of a Mac on the desktop: what
    // moves there all the time is work for the computer that nobody looks at.
    void playAndRest();

    void pause();

    bool isPlaying() const {
        return isPlaying_;
    }

    protected:
    void layoutSubviews() override;

    bool advanceAnimations(double timestamp) override;

    private:
    WallpaperView() = default;

    Opener open_;
    std::shared_ptr<morphglass::ImageView> picture_;
    std::shared_ptr<morphglass::MediaPlayer> player_;
    bool isPlaying_ = false;
    bool rests_ = false;
    // Since it was asked to play, on the clock of the frames.
    std::optional<double> start_;
    double last_ = 0;
    // How much of the video is due, in seconds, while it slows down.
    double due_ = 0;
};

// For the video in a file, or for nothing without one.
WallpaperView::Opener playerOf(const std::filesystem::path &video);

} // namespace dewmorph
