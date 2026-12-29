//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Wallpaper/Wallpaper.h"
#include "Images/ImageFile.h"
#include "Images/Pixels.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <format>
#include <glib.h>
#include <regex>
#include <set>
#include <string_view>
#include <thread>
#include <tuple>

namespace dewmorph {
namespace {
using morphglass::Image;

constexpr std::array<std::string_view, 4> kinds{".jpg", ".jpeg", ".png", ".webp"};
constexpr const char *videoKind = ".mp4";
constexpr const char *liveEnding = ".live";
// Of the open card of the strip, with two pixels for each point.
constexpr double smallSide = 768;
// Each has a whole picture in memory for a moment.
constexpr size_t loaders = 4;
// Between what is still the wallpaper and what is not, of 255: a video rests at another frame than its
// picture.
constexpr float leastApart = 12;
constexpr float mostApart = 36;

std::string nameOf(const std::filesystem::path &file) {
    std::string name = file.stem();
    if (name.ends_with(liveEnding)) {
        name.resize(name.size() - std::string_view(liveEnding).size());
    }
    // The identifier that a site of wallpapers puts at the end, which no word is like.
    static const std::regex identifier("-(?=[a-z]*[0-9]|[a-z]*q(?!u))[a-z0-9]{6}$");
    name = std::regex_replace(name, identifier, "");
    std::ranges::replace(name, '-', ' ');
    std::ranges::replace(name, '_', ' ');
    if (!name.empty()) {
        name[0] = g_ascii_toupper(name[0]);
    }
    return name;
}

struct Bytes {
    explicit Bytes(const Image &image)
        : width(static_cast<size_t>(image.pixelSize().width)),
          height(static_cast<size_t>(image.pixelSize().height)) {
        image.source()->rasterize(width, height, image.pixelSize(), values);
    }

    size_t width;
    size_t height;
    std::vector<uint8_t> values{};
};

} // namespace

std::filesystem::path wallpaperFolder() {
    const char *pictures = g_get_user_special_dir(G_USER_DIRECTORY_PICTURES);
    return std::filesystem::path(pictures ? pictures : g_get_home_dir()) / "Wallpapers";
}

std::filesystem::path videoOf(const std::filesystem::path &picture) {
    auto video = picture;
    video.replace_extension(videoKind);
    std::error_code error;
    return std::filesystem::is_regular_file(video, error) ? video : "";
}

std::vector<Wallpaper> findWallpapers(const std::filesystem::path &folder) {
    std::vector<Wallpaper> found;
    std::error_code error;
    for (std::filesystem::directory_iterator each(folder, error), end; !error && each != end;
         each.increment(error)) {
        const auto &file = each->path();
        g_autofree char *kind = g_ascii_strdown(file.extension().c_str(), -1);
        // A line tells which one to draw.
        if (std::ranges::find(kinds, kind) != kinds.end() && file.string().find('\n') == std::string::npos) {
            found.push_back({.file = file, .video = videoOf(file), .name = nameOf(file)});
        }
    }
    std::ranges::sort(found, {}, [](const Wallpaper &one) {
        return std::tuple(one.video.empty(), one.name, one.file);
    });
    return found;
}

void loadSmall(std::vector<Wallpaper> &wallpapers, const std::filesystem::path &folder) {
    std::error_code ignored;
    std::filesystem::create_directories(folder, ignored);
    std::set<std::filesystem::path> used;
    std::vector<std::filesystem::path> files;
    for (const Wallpaper &one : wallpapers) {
        const auto changed = std::filesystem::last_write_time(one.file, ignored).time_since_epoch().count();
        const auto key = std::format("{} {}", one.file.string(), changed);
        g_autofree char *name = g_compute_checksum_for_string(G_CHECKSUM_SHA256, key.c_str(), -1);
        files.push_back(folder / (std::string(name) + ".png"));
        used.insert(files.back());
    }
    std::atomic<size_t> next = 0;
    const auto load = [&] {
        for (size_t index = 0; (index = next++) < wallpapers.size();) {
            Wallpaper &one = wallpapers[index];
            one.small = loadImage(files[index]);
            if (const auto whole = one.small ? nullptr : loadImage(one.file)) {
                one.small = shrunk(whole, smallSide);
                const auto png = encode(*one.small);
                g_file_set_contents(
                    files[index].c_str(),
                    reinterpret_cast<const char *>(png.data()),
                    static_cast<gssize>(png.size()),
                    nullptr
                );
            }
        }
    };
    {
        std::vector<std::jthread> threads;
        for (size_t count = 0; count < std::min(loaders, wallpapers.size()); ++count) {
            threads.emplace_back(load);
        }
    }
    std::erase_if(wallpapers, [](const Wallpaper &one) { return !one.small; });
    std::vector<std::filesystem::path> old;
    for (const auto &each : std::filesystem::directory_iterator(folder, ignored)) {
        if (!used.contains(each.path())) {
            old.push_back(each.path());
        }
    }
    for (const auto &file : old) {
        std::filesystem::remove(file, ignored);
    }
}

std::shared_ptr<const Image>
repainted(const Image &screen, const std::shared_ptr<const Image> &before, const Image &after) {
    const auto width = static_cast<size_t>(screen.size().width);
    const auto height = static_cast<size_t>(screen.size().height);
    const Bytes from(screen);
    const Bytes to(after);
    const auto old = before ? std::optional<Bytes>(*before) : std::nullopt;
    // Each covers the screen, as the wallpaper does.
    const auto covering = [&](const Bytes &picture, size_t x, size_t y) {
        const double scale =
            std::max(double(width) / double(picture.width), double(height) / double(picture.height));
        const auto at = [scale](size_t place, size_t length, size_t own) {
            const double middle = (double(place) + 0.5 - double(length) / 2) / scale + double(own) / 2;
            return std::min(static_cast<size_t>(std::max(middle, 0.0)), own - 1);
        };
        return &picture.values
                    [4 * (at(y, height, picture.height) * picture.width + at(x, width, picture.width))];
    };
    std::vector<uint32_t> values(width * height);
    for (size_t y = 0; y < height; ++y) {
        for (size_t x = 0; x < width; ++x) {
            const uint8_t *seen =
                &from.values[4 * (y * from.height / height * from.width + x * from.width / width)];
            const uint8_t *fresh = covering(to, x, y);
            // How much of what is there is not the wallpaper.
            float kept = 0;
            if (old) {
                const uint8_t *was = covering(*old, x, y);
                int apart = 0;
                for (size_t channel = 0; channel < 3; ++channel) {
                    apart = std::max(apart, std::abs(seen[channel] - was[channel]));
                }
                kept = std::clamp((float(apart) - leastApart) / (mostApart - leastApart), 0.0F, 1.0F);
            }
            uint32_t &value = values[y * width + x];
            value = 0xFF000000;
            for (size_t channel = 0; channel < 3; ++channel) {
                const float mixed = float(fresh[channel]) + kept * float(seen[channel] - fresh[channel]);
                value |= static_cast<uint32_t>(mixed) << (8 * channel);
            }
        }
    }
    return Image::fromSource(std::make_shared<Pixels>(width, height, std::move(values), true));
}

} // namespace dewmorph
