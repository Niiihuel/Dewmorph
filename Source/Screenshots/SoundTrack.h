//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dewmorph {

// The sound of a video, which goes on by the clock whatever its microphone does: one that stops, or that is
// unplugged, leaves silence, and does not hold the pictures back.
class SoundTrack final {
    public:
    static constexpr size_t rate = 48000;
    // How late a microphone may be before there is silence in its place.
    static constexpr size_t patience = rate / 10;

    // What to write once the video lasts `length`, with what was heard since the last time. Everything is in
    // samples, of two channels of 16 bits each.
    std::vector<uint32_t> next(size_t length, std::span<const uint32_t> heard) {
        std::vector<uint32_t> samples;
        const size_t missing = length > written_ ? length - written_ : 0;
        if (!heard.empty()) {
            // After a silence, the last that was heard is of now. What is older has no place.
            heard = heard.last(std::min(heard.size(), isSilent_ ? missing : missing + patience));
            if (isSilent_) {
                samples.resize(missing - heard.size());
            }
            samples.insert(samples.end(), heard.begin(), heard.end());
            isSilent_ = false;
        } else if (isSilent_ || missing > patience) {
            samples.resize(missing);
            isSilent_ = true;
        }
        written_ += samples.size();
        return samples;
    }

    // The silence that is left until the video ends.
    std::vector<uint32_t> end(size_t length) const {
        return std::vector<uint32_t>(length > written_ ? length - written_ : 0);
    }

    private:
    size_t written_ = 0;
    bool isSilent_ = true;
};

} // namespace dewmorph
