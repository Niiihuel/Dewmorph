//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Wallpaper/Wallpaper.h"
#include "Images/ImageFile.h"
#include "Images/Pixels.h"
#include "Language/Language.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <format>
#include <fstream>
#include <glib.h>
#include <locale>
#include <optional>
#include <regex>
#include <semaphore>
#include <set>
#include <string_view>
#include <thread>
#include <tuple>
#include <unistd.h>

namespace dewmorph {
namespace {
using morphglass::Color;
using morphglass::Image;

constexpr std::array<std::string_view, 4> kinds{".jpg", ".jpeg", ".png", ".webp"};
constexpr const char *videoKind = ".mp4";
constexpr const char *liveEnding = ".live";
// Of the cards that are not in the middle, and of those of the settings.
constexpr double smallSide = 768;
constexpr size_t loaders = 4;
// Read cached thumbnails and write new ones while at most three full photos are decoded.
constexpr int decoders = 3;
// Of what is left of one that is blurred, and how far each of its three passes goes at each side.
constexpr double blurredSide = 96;
constexpr int blurReach = 3;
constexpr uint32_t blurredLight = 50;
// Enough for the average of a picture.
constexpr double averageSide = 64;
// Of a desktop that the shell does not draw.
const Color usualAverage(0.42F, 0.42F, 0.42F);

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

} // namespace

std::filesystem::path wallpaperFolder() {
    const char *pictures = g_get_user_special_dir(G_USER_DIRECTORY_PICTURES);
    return std::filesystem::path(pictures ? pictures : g_get_home_dir()) / tr("Wallpapers");
}

std::filesystem::path ownWallpaperFolder() {
    std::error_code error;
    return std::filesystem::read_symlink("/proc/self/exe", error).parent_path() / "wallpapers";
}

std::filesystem::path usualWallpaper() {
    return ownWallpaperFolder() / "Lake.jpg";
}

std::vector<Wallpaper> allWallpapers() {
    auto all = findWallpapers(wallpaperFolder());
    std::ranges::move(findWallpapers(ownWallpaperFolder()), std::back_inserter(all));
    return all;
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
    std::counting_semaphore<decoders> decoding(decoders);
    const auto load = [&] {
        for (size_t index = 0; (index = next++) < wallpapers.size();) {
            Wallpaper &one = wallpapers[index];
            one.small = loadImage(files[index]);
            if (!one.small) {
                decoding.acquire();
                one.small = shrunk(loadImage(one.file), smallSide);
                decoding.release();
                if (!one.small) {
                    continue;
                }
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

double lightnessAbove(const Image &picture, lightmorph::Size screen, double height) {
    const auto whole = picture.pixelSize();
    const auto width = static_cast<size_t>(whole.width);
    const auto rows = static_cast<size_t>(whole.height);
    if (!width || !rows || !(screen.width > 0 && screen.height > 0 && height > 0)) {
        return 0;
    }
    const double scale = std::max(screen.width / whole.width, screen.height / whole.height);
    // Its middle is what is seen, as the desktop draws it.
    const auto left = static_cast<size_t>((whole.width - screen.width / scale) / 2);
    const auto top = static_cast<size_t>((whole.height - screen.height / scale) / 2);
    const size_t bottom = top + static_cast<size_t>(std::min(std::ceil(height / scale), double(rows - top)));
    if (bottom <= top || left >= width - left) {
        return 0;
    }
    double sum = 0;
    const bool read = picture.source()->readPixels([&](std::span<const uint8_t> bytes) {
        for (size_t y = top; y < bottom; ++y) {
            for (size_t x = left; x < width - left; ++x) {
                const uint8_t *pixel = bytes.data() + (y * width + x) * 4;
                sum += 0.0722 * pixel[0] + 0.7152 * pixel[1] + 0.2126 * pixel[2];
            }
        }
    });
    const size_t count = (width - 2 * left) * (bottom - top);
    return read ? sum / 255 / static_cast<double>(count) : 0;
}

Color averageOf(const Image &picture) {
    const auto small = shrunk(Image::fromSource(picture.source()), averageSide);
    const auto size = small->pixelSize();
    std::vector<uint8_t> bytes;
    if (!small->source()->rasterize(size_t(size.width), size_t(size.height), size, bytes) || bytes.empty()) {
        return usualAverage;
    }
    std::array<double, 4> sums{};
    for (size_t at = 0; at < bytes.size(); ++at) {
        sums[at % 4] += bytes[at];
    }
    const double most = 255.0 * static_cast<double>(bytes.size() / 4);
    return {float(sums[2] / most), float(sums[1] / most), float(sums[0] / most)};
}

std::filesystem::path averageFile() {
    return std::filesystem::path(g_get_user_runtime_dir()) / "dewmorph-wallpaper-color";
}

void shareAverage(const Color &color, const std::filesystem::path &file) {
    const auto parts = color.components();
    const auto text = std::format("{} {} {}\n", parts.red, parts.green, parts.blue);
    g_file_set_contents(file.c_str(), text.c_str(), -1, nullptr);
}

Color sharedAverage(const std::filesystem::path &path) {
    std::ifstream file(path);
    file.imbue(std::locale::classic());
    std::array<float, 3> parts{};
    for (float &part : parts) {
        if (!(file >> part) || !(part >= 0 && part <= 1)) {
            return usualAverage;
        }
    }
    return {parts[0], parts[1], parts[2]};
}

std::filesystem::path loginWallpaper() {
    const char *folder = std::getenv("DEWMORPH_GREETER_DIR");
    return std::filesystem::path(folder ? folder : "/usr/local/lib/dewmorph") / "wallpaper";
}

void shareWithLogin(const std::filesystem::path &picture, const std::filesystem::path &file) {
    if (access(file.c_str(), W_OK) != 0) {
        return;
    }
    const auto read = [](const std::filesystem::path &each) -> std::optional<std::string> {
        g_autofree char *bytes = nullptr;
        gsize size = 0;
        return g_file_get_contents(each.c_str(), &bytes, &size, nullptr)
                   ? std::optional(std::string(bytes, size))
                   : std::nullopt;
    };
    const auto wanted = read(picture);
    if (!wanted || wanted == read(file)) {
        return;
    }
    // shortcut: written in its place, since the folder is of root, and one that is cut short stays until the
    // shell starts again; give the user a folder of their own there if that is ever seen.
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out.write(wanted->data(), static_cast<std::streamsize>(wanted->size())).flush()) {
        g_printerr("Dewmorph: the wallpaper of the login screen cannot be written\n");
    }
}

std::shared_ptr<const Image> blurred(const Image &picture) {
    const auto whole = picture.pixelSize();
    const double ratio = std::min(blurredSide / std::max(whole.width, whole.height), 1.0);
    const int width = std::max(static_cast<int>(whole.width * ratio), 1);
    const int height = std::max(static_cast<int>(whole.height * ratio), 1);
    const auto small = shrunk(Image::fromSource(picture.source()), blurredSide);
    std::vector<uint8_t> bytes;
    if (!small->source()->rasterize(size_t(width), size_t(height), small->pixelSize(), bytes)) {
        return nullptr;
    }
    const auto pass = [&](int length, int lines, int step, int stride) {
        std::vector<uint8_t> line(static_cast<size_t>(length));
        for (int start = 0; start < lines * 4; ++start) {
            // Each of the colors, on its own.
            const int from = start / 4 * stride * 4 + start % 4;
            for (int at = 0; at < length; ++at) {
                line[size_t(at)] = bytes[size_t(from + at * step * 4)];
            }
            for (int at = 0; at < length; ++at) {
                int sum = 0;
                for (int near = at - blurReach; near <= at + blurReach; ++near) {
                    sum += line[size_t(std::clamp(near, 0, length - 1))];
                }
                bytes[size_t(from + at * step * 4)] = static_cast<uint8_t>(sum / (2 * blurReach + 1));
            }
        }
    };
    for (int count = 0; count < 3; ++count) {
        pass(width, height, 1, width);
        pass(height, width, width, 1);
    }
    std::vector<uint32_t> values(bytes.size() / 4, 0xFF000000);
    for (size_t at = 0; at < bytes.size(); ++at) {
        if (at % 4 != 3) {
            values[at / 4] |= bytes[at] * blurredLight / 100 << (8 * (at % 4));
        }
    }
    return Image::fromSource(std::make_shared<Pixels>(width, height, std::move(values), true));
}

} // namespace dewmorph
