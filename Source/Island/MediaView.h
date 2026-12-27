//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Island/RevealView.h"
#include "Media/MediaService.h"

namespace morphglass {
class ImageView;
class NowPlayingView;
class WaveformView;
} // namespace morphglass

namespace dewmorph {

// What the island can ask of the players and of the sound.
struct MediaActions {
    std::function<void(const std::string &player, bool playing)> setPlaying;
    std::function<void(const std::string &player, bool forward)> skip;
    std::function<void(const std::string &player, double time)> seek;
    // Of the output.
    std::function<void(double volume)> setVolume;
};

// What a player plays, as a phone's island has it: its picture and a waveform at the ends of the pill, which
// go to their places in a card with the time and the buttons when it opens. It fills the island, and is laid
// out for the size that has in each step.
class MediaView final : public morphglass::View {
    public:
    enum class Mode : uint8_t { Hidden, Pill, Card };

    static constexpr lightmorph::Size pillSize{168, 30};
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
    class Player;

    MediaView() = default;

    void showArtwork(const MediaItem &item);

    std::shared_ptr<Player> player_;
    Mode mode_ = Mode::Hidden;
    std::shared_ptr<RevealView> cardHolder_;
    std::shared_ptr<morphglass::NowPlayingView> card_;
    std::shared_ptr<RevealView> artworkHolder_;
    std::shared_ptr<morphglass::ImageView> artwork_;
    std::shared_ptr<RevealView> waveformHolder_;
    std::shared_ptr<morphglass::WaveformView> waveform_;
};

} // namespace dewmorph
