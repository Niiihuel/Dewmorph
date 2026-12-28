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
#include <gio/gio.h>
#include <memory>
#include <optional>
#include <string>

namespace dewmorph {

// A picture to keep.
struct Screenshot {
    std::shared_ptr<const morphglass::Image> picture{};
    // Of a window, in points: its corners are cut as the compositor does, and it has the shadow of a Mac's
    // around it if it is asked for.
    std::optional<double> cornerRadius{};
    bool hasShadow = false;
    // None is screenshotFolder().
    std::filesystem::path folder{};
    // Instead of a file.
    bool goesToClipboard = false;
};

// Keeps pictures of the screen as files, or for other programs to paste, on a thread of its own.
class ScreenshotService final {
    public:
    // Called on the main thread with where it is going to be, which is nowhere in the clipboard, and a small
    // one to show, before it is there: a large one takes a while. It is called again without the small one if
    // it cannot be kept.
    using Handler = std::function<
        void(const std::filesystem::path &file, const std::shared_ptr<const morphglass::Image> &thumbnail)>;

    ScreenshotService();

    ~ScreenshotService();

    ScreenshotService(const ScreenshotService &) = delete;

    ScreenshotService &operator=(const ScreenshotService &) = delete;

    // With the sound of a camera, where the computer has one.
    void save(Screenshot screenshot, Handler saved);

    // In the application that the user has for pictures or videos, once it is there.
    void open(const std::filesystem::path &file);

    // With the dialog that the desktop has for it. None when the user does not choose any, or there is no
    // dialog.
    void chooseFolder(std::function<void(const std::filesystem::path &folder)> chosen);

    private:
    ServiceLoop loop_;
    // Of the thread, while the dialog is open.
    GDBusConnection *bus_ = nullptr;
};

// `Screenshots` in the folder that the user has for pictures.
std::filesystem::path screenshotFolder();

// With the name that a Mac gives it, and a number when there is one of that second.
std::filesystem::path screenshotFile(
    const std::filesystem::path &folder,
    std::chrono::local_seconds time,
    const char *kind = "Screenshot",
    const char *extension = ".png"
);

// Now, where files have the time of their names.
std::chrono::local_seconds screenshotTime();

// The window without its corners, and with a shadow around it when it has one.
std::shared_ptr<const morphglass::Image>
windowPicture(const morphglass::Image &picture, double cornerRadius, bool hasShadow);

// As a PNG, whole or not at all. Says whether it could, and reports why not.
bool writePicture(const morphglass::Image &picture, const std::filesystem::path &file);

} // namespace dewmorph
