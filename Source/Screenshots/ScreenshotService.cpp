//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/ScreenshotService.h"
#include "Images/ImageFile.h"
#include "Scene/ImageContent.h"
#include "Screenshots/ThumbnailView.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <format>
#include <gio/gio.h>

namespace dewmorph {

ScreenshotService::ScreenshotService() {
    loop_.start([] { return true; }, [] {});
}

ScreenshotService::~ScreenshotService() {
    loop_.stop();
}

void ScreenshotService::save(std::shared_ptr<const morphglass::Image> picture, Handler saved) {
    // That of the kit has no seconds.
    const auto time = std::chrono::current_zone()->to_local(
        std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now())
    );
    loop_.perform([picture = std::move(picture), saved = std::move(saved), time] {
        const auto file = screenshotFile(screenshotFolder(), time);
        performOnMainThread([saved, file, thumbnail = shrunk(picture, ThumbnailView::longestSide)] {
            saved(file, thumbnail);
        });
        if (!writePicture(*picture, file)) {
            performOnMainThread([saved, file] { saved(file, nullptr); });
        }
    });
}

void ScreenshotService::open(const std::filesystem::path &file) {
    loop_.perform([file] {
        g_autoptr(GError) error = nullptr;
        g_autofree char *uri = g_filename_to_uri(file.c_str(), nullptr, &error);
        if (!uri || !g_app_info_launch_default_for_uri(uri, nullptr, &error)) {
            std::fprintf(stderr, "Dewmorph: the screenshot does not open: %s\n", error->message);
        }
    });
}

std::filesystem::path screenshotFolder() {
    const char *pictures = g_get_user_special_dir(G_USER_DIRECTORY_PICTURES);
    return (pictures ? std::filesystem::path(pictures)
                     : std::filesystem::path(g_get_home_dir()) / "Pictures") /
           "Screenshots";
}

std::filesystem::path screenshotFile(const std::filesystem::path &folder, std::chrono::local_seconds time) {
    const std::string name = std::format("Screenshot {:%Y-%m-%d} at {:%H.%M.%S}", time, time);
    auto file = folder / (name + ".png");
    std::error_code error;
    for (int number = 2; std::filesystem::exists(file, error); ++number) {
        file = folder / std::format("{} ({}).png", name, number);
    }
    return file;
}

bool writePicture(const morphglass::Image &picture, const std::filesystem::path &file) {
    const auto size = picture.pixelSize();
    const int width = static_cast<int>(size.width);
    const int height = static_cast<int>(size.height);
    std::vector<uint8_t> bytes;
    if (!picture.source()->rasterize(width, height, size, bytes)) {
        return false;
    }
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    // A disk can be full.
    auto unfinished = file;
    unfinished.replace_filename("." + file.filename().string() + ".part");
    SDL_Surface *surface =
        SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_XRGB8888, bytes.data(), width * 4);
    const bool isWritten = surface && SDL_SavePNG(surface, unfinished.c_str());
    std::string reason = SDL_GetError();
    SDL_DestroySurface(surface);
    if (isWritten) {
        std::filesystem::rename(unfinished, file, error);
        if (!error) {
            return true;
        }
        reason = error.message();
    }
    std::filesystem::remove(unfinished, error);
    std::fprintf(stderr, "Dewmorph: the screenshot is not kept: %s\n", reason.c_str());
    return false;
}

} // namespace dewmorph
