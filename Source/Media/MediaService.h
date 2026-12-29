//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Media/Artwork.h"
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace dewmorph {

// What a player plays, or did last.
struct MediaItem {
    using Clock = std::chrono::steady_clock;

    // Its name in D-Bus, which no other has.
    std::string player;
    // Zero until it is known.
    uint32_t process = 0;
    // What its icon may be called, the likeliest first.
    std::vector<std::string> iconNames;
    std::string title;
    std::string artist;
    // Null until it arrives, and without one.
    std::shared_ptr<const Artwork> artwork;
    // The picture is still that of the song before.
    bool awaitsArtwork = false;
    bool playing = false;
    // It plays, or stopped a moment ago.
    bool recent = false;
    // In seconds: zero when it is not known, and infinite for what is live.
    double duration = 0;
    // At a moment, from which it goes on at its speed.
    double position = 0;
    Clock::time_point positionTime = Clock::now();
    double speed = 1;
    bool canSeek = false;
    bool canGoNext = false;
    bool canGoPrevious = false;

    double currentTime() const;
};

// The players of the session, through the interface that they share: MPRIS. It works on a thread of its own,
// and comes back when the session's bus does.
class MediaService final {
    public:
    // What plays goes first, and then what played last. Called on the main thread.
    using Handler = std::function<void(const std::vector<MediaItem> &)>;

    explicit MediaService(Handler changed);

    ~MediaService();

    MediaService(const MediaService &) = delete;

    MediaService &operator=(const MediaService &) = delete;

    void setPlaying(const std::string &player, bool playing);

    void skip(const std::string &player, bool forward);

    void seek(const std::string &player, double time);

    private:
    class Connection;

    std::unique_ptr<Connection> connection_;
};

} // namespace dewmorph
