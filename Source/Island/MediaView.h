//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Island/RevealView.h"
#include "Media/ItemPlayer.h"

namespace morphglass {
class ImageView;
class Label;
class NowPlayingView;
class WaveformView;
} // namespace morphglass

namespace dewmorph {

// What a player plays, as a phone's island has it: its picture and a waveform at the ends of the pill, which
// go to their places beside the name of a song that begins, and in a card with the time and the buttons when
// it opens. It fills the island, and is laid out for the size that has in each step.
class MediaView final : public morphglass::View {
    public:
    enum class Mode : uint8_t { Hidden, Pill, Song, Card };

    static constexpr lightmorph::Size pillSize{168, 30};
    static constexpr lightmorph::Size songSize{340, 64};
    static constexpr double cardWidth = 326;
    static constexpr double tallestCard = 216;

    static std::shared_ptr<MediaView> create(MediaItem item, std::shared_ptr<const MediaActions> actions);

    const MediaItem &item() const;

    void setItem(MediaItem item);

    void setVolume(double volume, bool muted);

    Mode mode() const {
        return mode_;
    }

    // What comes and goes. What moves does it in the animation of the island, with morph().
    void setMode(Mode mode);

    void morph();

    // Under the buttons, until the card closes.
    void showVolume();

    double cardHeight() const;

    const std::shared_ptr<morphglass::NowPlayingView> &card() const {
        return card_;
    }

    protected:
    void layoutSubviews() override;

    void animatableDataDidChange() override;

    private:
    MediaView() = default;

    void showArtwork(const MediaItem &item);

    std::shared_ptr<ItemPlayer> player_;
    Mode mode_ = Mode::Hidden;
    std::shared_ptr<RevealView> cardHolder_;
    std::shared_ptr<morphglass::NowPlayingView> card_;
    std::shared_ptr<RevealView> namesHolder_;
    std::shared_ptr<morphglass::View> names_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> artist_;
    std::shared_ptr<RevealView> artworkHolder_;
    std::shared_ptr<morphglass::ImageView> artwork_;
    std::shared_ptr<RevealView> waveformHolder_;
    std::shared_ptr<morphglass::WaveformView> waveform_;
};

} // namespace dewmorph
