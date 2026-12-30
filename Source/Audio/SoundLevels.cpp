//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Audio/SoundLevels.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace dewmorph {
namespace {

// In hertz, about as far from each other to the ear.
constexpr std::array<double, SoundLevels::bandCount> centers{80, 200, 500, 1200, 3000, 7000};
// Music has less of the high ones.
constexpr std::array<double, SoundLevels::bandCount> weights{1, 1.1, 1.4, 1.9, 2.7, 4};
constexpr double quality = 1.1;
// Under it there is only noise, which is not to look like a sound.
constexpr double quietest = 3e-4;
// What it takes to go most of the way, in seconds: a bar up, a bar down, and what is taken as loud. A bar that
// jumps with each block of sound flickers.
constexpr double rise = 0.06;
constexpr double fall = 0.2;
constexpr double forgetting = 6;
// So that what is not as loud is seen too.
constexpr double curve = 0.7;

} // namespace

// The band-pass filter of the Audio EQ Cookbook.
void SoundLevels::setRate(double rate) {
    rate_ = rate;
    for (size_t index = 0; index < bandCount; ++index) {
        const double angle = 2 * std::numbers::pi * std::min(centers[index], rate * 0.45) / rate;
        const double alpha = std::sin(angle) / (2 * quality);
        bands_[index] = {
            .strength = alpha / (1 + alpha),
            .back1 = -2 * std::cos(angle) / (1 + alpha),
            .back2 = (1 - alpha) / (1 + alpha)
        };
    }
}

void SoundLevels::add(std::span<const float> samples, double rate) {
    if (samples.empty() || rate <= 0) {
        return;
    }
    if (rate != rate_) {
        setRate(rate);
    }
    Levels heard{};
    for (size_t index = 0; index < bandCount; ++index) {
        Band &band = bands_[index];
        double sum = 0;
        for (const float sample : samples) {
            const double in = band.strength * (std::isfinite(sample) ? sample : 0);
            const double out = in + band.kept1;
            band.kept1 = band.kept2 - band.back1 * out;
            band.kept2 = -in - band.back2 * out;
            sum += out * out;
        }
        heard[index] = weights[index] * std::sqrt(sum / static_cast<double>(samples.size()));
    }
    const double passed = static_cast<double>(samples.size()) / rate;
    loudest_ = std::max({loudest_ * std::exp(-passed / forgetting), std::ranges::max(heard), quietest});
    for (size_t index = 0; index < bandCount; ++index) {
        const double level = heard[index] < quietest / 4 ? 0 : std::pow(heard[index] / loudest_, curve);
        const double time = level > levels_[index] ? rise : fall;
        levels_[index] = level + (levels_[index] - level) * std::exp(-passed / time);
    }
}

} // namespace dewmorph
