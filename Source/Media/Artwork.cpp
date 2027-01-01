//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Media/Artwork.h"
#include "Images/ImageFile.h"
#include "Scene/ImageContent.h"
#include "Services/Download.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <glib.h>
#include <vector>

namespace dewmorph {
namespace {
using namespace morphglass;

std::shared_ptr<const Image> load(const std::string &address, const std::stop_token &stop) {
    if (address.starts_with("https://") || address.starts_with("http://")) {
        return Image::fromData(download(address, stop));
    }
    std::filesystem::path path = address;
    if (address.starts_with("file:")) {
        g_autofree char *name = g_filename_from_uri(address.c_str(), nullptr, nullptr);
        path = name ? name : "";
    }
    return path.is_absolute() ? loadImage(path) : nullptr;
}

// The mean of some of its pixels, where the vivid ones count the most, as bright as text.
Color prominentColor(const Image &image) {
    const lightmorph::Size size = image.pixelSize();
    std::vector<uint8_t> pixels;
    if (!image.source()->rasterize(
            static_cast<size_t>(size.width), static_cast<size_t>(size.height), size, pixels
        )) {
        return Color::white();
    }
    std::array<double, 3> sum{};
    double weights = 0;
    // Odd, not to go down the same columns.
    const size_t step = (pixels.size() / 4 / 4096) | 1;
    for (size_t index = 0; index + 3 < pixels.size(); index += 4 * step) {
        const uint8_t *pixel = &pixels[index];
        const auto [least, most] = std::minmax({pixel[0], pixel[1], pixel[2]});
        const double weight = most - least + 4;
        weights += weight;
        for (size_t channel = 0; channel < 3; ++channel) {
            // They go from blue to red.
            sum[channel] += weight * pixel[2 - channel];
        }
    }
    const double most = std::ranges::max(sum);
    if (most < 8 * weights) {
        // It is black.
        return Color::white();
    }
    const auto channel = [&](size_t index) { return static_cast<float>(0.25 + 0.7 * sum[index] / most); };
    return {channel(0), channel(1), channel(2)};
}

} // namespace

std::shared_ptr<const Artwork> loadArtwork(const std::string &address, const std::stop_token &stop) {
    auto image = load(address, stop);
    if (!image) {
        return nullptr;
    }
    const Color color = prominentColor(*image);
    return std::make_shared<const Artwork>(std::move(image), color);
}

} // namespace dewmorph
