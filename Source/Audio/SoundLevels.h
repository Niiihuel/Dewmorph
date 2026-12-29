//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <array>
#include <span>

namespace dewmorph {

// How strong each part of a sound is, from the low to the high, as a waveform shows it: the loudest of the
// last seconds is near 1, whatever the volume of the program is.
class SoundLevels final {
    public:
    static constexpr size_t bandCount = 6;

    // From 0 to 1.
    using Levels = std::array<double, bandCount>;

    // Of one channel, what came after the last ones.
    void add(std::span<const float> samples, double rate);

    const Levels &levels() const {
        return levels_;
    }

    private:
    // What lets a band through, with what it keeps of the last samples.
    struct Band {
        double strength = 0;
        double back1 = 0;
        double back2 = 0;
        double kept1 = 0;
        double kept2 = 0;
    };

    void setRate(double rate);

    std::array<Band, bandCount> bands_{};
    Levels levels_{};
    double rate_ = 0;
    double loudest_ = 0;
};

} // namespace dewmorph
