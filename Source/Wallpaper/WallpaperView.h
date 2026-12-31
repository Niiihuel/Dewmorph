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

    // The same one with more or less of its pixels. One that has moved stays where it is.
    void setPicture(const std::shared_ptr<const morphglass::Image> &picture);

    // From where it is, over and over.
    void play();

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
};

// For the video in a file, or for nothing without one.
WallpaperView::Opener playerOf(const std::filesystem::path &video);

} // namespace dewmorph
