//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Services/ServiceLoop.h"
#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>

namespace dewmorph {

// Keeps pictures of the screen as files, on a thread of its own.
class ScreenshotService final {
    public:
    // Called on the main thread with where it is going to be and a small one to show, before it is there: a
    // large one takes a while. It is called again without the small one if it cannot be kept.
    using Handler = std::function<
        void(const std::filesystem::path &file, const std::shared_ptr<const morphglass::Image> &thumbnail)>;

    ScreenshotService();

    ~ScreenshotService();

    ScreenshotService(const ScreenshotService &) = delete;

    ScreenshotService &operator=(const ScreenshotService &) = delete;

    void save(std::shared_ptr<const morphglass::Image> picture, Handler saved);

    // In the application that the user has for pictures, once it is there.
    void open(const std::filesystem::path &file);

    private:
    ServiceLoop loop_;
};

// `Screenshots` in the folder that the user has for pictures.
std::filesystem::path screenshotFolder();

// With the name that a Mac gives it, and a number when there is one of that second.
std::filesystem::path screenshotFile(const std::filesystem::path &folder, std::chrono::local_seconds time);

// As a PNG, whole or not at all. Says whether it could, and reports why not.
bool writePicture(const morphglass::Image &picture, const std::filesystem::path &file);

} // namespace dewmorph
