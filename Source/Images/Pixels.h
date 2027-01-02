//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/ImageContent.h"
#include <cstdint>
#include <cstring>
#include <vector>

namespace dewmorph {

// A picture that is already in memory, with its colors multiplied by their alpha.
class Pixels final : public lightmorph::ImageSource {
    public:
    Pixels(size_t width, size_t height, std::vector<uint32_t> values, bool isOpaque)
        : width_(width), height_(height), values_(std::move(values)), isOpaque_(isOpaque) {}

    lightmorph::Size pixelSize() const override {
        return {static_cast<double>(width_), static_cast<double>(height_)};
    }

    bool isOpaque() const override {
        return isOpaque_;
    }

    bool readPixels(const PixelReader &read) const override {
        if (!read || !width_ || !height_ || height_ > values_.size() / width_) {
            return false;
        }
        read({reinterpret_cast<const uint8_t *>(values_.data()), width_ * height_ * 4});
        return true;
    }

    bool
    rasterize(size_t width, size_t height, lightmorph::Size, std::vector<uint8_t> &output) const override {
        if (width == 0 || height == 0 || width > 16384 || height > 16384) {
            return false;
        }
        output.resize(width * height * 4);
        for (size_t y = 0; y < height; ++y) {
            const uint32_t *row = values_.data() + y * height_ / height * width_;
            for (size_t x = 0; x < width; ++x) {
                std::memcpy(output.data() + (y * width + x) * 4, row + x * width_ / width, 4);
            }
        }
        return true;
    }

    private:
    size_t width_;
    size_t height_;
    // BGRA in memory.
    std::vector<uint32_t> values_;
    bool isOpaque_;
};

} // namespace dewmorph
