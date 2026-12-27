//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Media/Artwork.h"
#include "Scene/ImageContent.h"
#include <algorithm>
#include <array>
#include <curl/curl.h>
#include <filesystem>
#include <glib.h>
#include <vector>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr size_t mostBytes = 8 * 1024 * 1024;

std::vector<uint8_t> download(const std::string &address, const std::stop_token &stop) {
    std::vector<uint8_t> bytes;
    const std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> transfer(curl_easy_init(), curl_easy_cleanup);
    if (!transfer) {
        return bytes;
    }
    const auto set = [&](CURLoption option, auto value) { curl_easy_setopt(transfer.get(), option, value); };
    set(CURLOPT_URL, address.c_str());
    // The address is the player's word: it does not reach files or other services with it.
    set(CURLOPT_PROTOCOLS_STR, "https,http");
    set(CURLOPT_REDIR_PROTOCOLS_STR, "https,http");
    set(CURLOPT_FOLLOWLOCATION, 1L);
    set(CURLOPT_MAXREDIRS, 3L);
    set(CURLOPT_CONNECTTIMEOUT, 5L);
    set(CURLOPT_TIMEOUT, 15L);
    set(CURLOPT_FAILONERROR, 1L);
    set(CURLOPT_NOSIGNAL, 1L);
    set(CURLOPT_WRITEDATA, &bytes);
    set(
        CURLOPT_WRITEFUNCTION, +[](char *data, size_t, size_t count, void *to) -> size_t {
            auto &bytes = *static_cast<std::vector<uint8_t> *>(to);
            if (bytes.size() + count > mostBytes) {
                return 0;
            }
            bytes.insert(bytes.end(), data, data + count);
            return count;
        }
    );
    set(CURLOPT_NOPROGRESS, 0L);
    set(CURLOPT_XFERINFODATA, &stop);
    set(
        CURLOPT_XFERINFOFUNCTION, +[](void *stop, curl_off_t, curl_off_t, curl_off_t, curl_off_t) -> int {
            return static_cast<const std::stop_token *>(stop)->stop_requested();
        }
    );
    if (curl_easy_perform(transfer.get()) != CURLE_OK) {
        bytes.clear();
    }
    return bytes;
}

// shortcut: no `data:` addresses, which no player here uses; decode them when one does.
std::shared_ptr<const Image> load(const std::string &address, const std::stop_token &stop) {
    if (address.starts_with("https://") || address.starts_with("http://")) {
        return Image::fromData(download(address, stop));
    }
    std::filesystem::path path = address;
    if (address.starts_with("file:")) {
        g_autofree char *name = g_filename_from_uri(address.c_str(), nullptr, nullptr);
        path = name ? name : "";
    }
    std::error_code error;
    // Not a pipe or a device, which may never end.
    return path.is_absolute() && std::filesystem::is_regular_file(path, error) ? Image::fromFile(path)
                                                                               : nullptr;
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
