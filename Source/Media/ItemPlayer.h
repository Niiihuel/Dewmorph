//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/SoundLevels.h"
#include "Media/MediaService.h"
#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include <utility>

namespace dewmorph {

// What can be asked of the players and of the sound.
struct MediaActions {
    std::function<void(const std::string &player, bool playing)> setPlaying;
    std::function<void(const std::string &player, bool forward)> skip;
    std::function<void(const std::string &player, double time)> seek;
    // Of the output.
    std::function<void(double volume)> setVolume;
    // The one whose sound is seen, or none, and how strong that is now, for the waveforms.
    std::function<void(const std::string &player)> listen{};
    // That of a call in place of them, or none.
    std::function<void(std::optional<uint32_t> node)> hearCall{};
    std::function<SoundLevels::Levels()> levels{};
};

// What one of them plays, as the views of the kit take it.
class ItemPlayer final : public morphglass::MediaPlayer {
    public:
    ItemPlayer(MediaItem item, std::shared_ptr<const MediaActions> actions)
        : item_(std::move(item)), actions_(std::move(actions)) {}

    const MediaItem &item() const {
        return item_;
    }

    void setItem(MediaItem item) {
        item_ = std::move(item);
        didChange();
    }

    void setOutput(double volume, bool muted) {
        volume_ = volume;
        muted_ = muted;
        didChange();
    }

    double duration() const override {
        return item_.duration;
    }

    double currentTime() const override {
        return item_.currentTime();
    }

    void seek(double time) override {
        if (item_.canSeek) {
            move(time);
            actions_->seek(item_.player, time);
        }
        didChange();
    }

    bool isPlaying() const override {
        return item_.playing;
    }

    void play() override {
        setPlaying(true);
    }

    void pause() override {
        setPlaying(false);
    }

    void skip(bool forward) {
        actions_->skip(item_.player, forward);
    }

    double speed() const override {
        return item_.speed;
    }

    void setSpeed(double) override {}

    double volume() const override {
        return volume_;
    }

    void setVolume(double volume) override {
        setOutput(volume, false);
        actions_->setVolume(volume);
    }

    bool isMuted() const override {
        return muted_;
    }

    // The output stops being muted when its volume is set.
    void setMuted(bool) override {}

    private:
    // At once, without waiting for the player to say it.
    void setPlaying(bool playing) {
        move(currentTime());
        item_.playing = playing;
        actions_->setPlaying(item_.player, playing);
        didChange();
    }

    void move(double time) {
        item_.position = time;
        item_.positionTime = MediaItem::Clock::now();
    }

    MediaItem item_;
    std::shared_ptr<const MediaActions> actions_;
    double volume_ = 0;
    bool muted_ = false;
};

} // namespace dewmorph
