//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Menus/MenuController.h"
#include "Screenshots/ScreenshotService.h"
#include "Services/Kept.h"
#include "Windows/CompositorService.h"
#include "Windows/PointerImage.h"
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace dewmorph {

enum class CaptureMode : uint8_t { Screen, Window, Part };

// How the user wants the pictures and the videos of the screen, from one time to the next.
struct CaptureOptions {
    CaptureMode mode = CaptureMode::Screen;
    // A video, and not a picture.
    bool records = false;
    // Where they go: none is `Screenshots`, in the folder of pictures.
    std::filesystem::path folder{};
    // Pictures, instead of a folder.
    bool goesToClipboard = false;
    // The seconds before it.
    int delay = 0;
    bool showsThumbnail = true;
    bool remembersPart = true;
    // In pictures. Videos always have it.
    bool showsPointer = false;
    // The name of a node of PipeWire that videos hear, or none.
    std::string microphone{};
    // The one of the last time, in points of the screen. Empty before the first.
    lightmorph::Rect part{};
};

// What is taken, once the user has chosen it.
struct CaptureTarget {
    CaptureMode mode = CaptureMode::Screen;
    // In points of the screen. Empty for all of it.
    lightmorph::Rect part{};
    // Of a window: its name in ext-foreign-toplevel-list, the radius of its corners, and whether it has a
    // shadow in the picture.
    std::string window{};
    double cornerRadius = 0;
    bool hasShadow = true;
};

// What the pictures and the videos of the screen need from the computer.
struct CaptureActions {
    // On the main thread, in points of the screen and the first over the others. Null where the compositor
    // does not tell.
    std::function<void(std::function<void(std::vector<DesktopWindow>)> found)> findWindows{};
    std::function<void(Pointer pointer)> point{};
    std::function<void(const CaptureOptions &options)> keep{};
    // None when the user does not choose any.
    std::function<void(std::function<void(const std::filesystem::path &folder)> chosen)> chooseFolder{};
    // Null when it cannot be seen.
    std::function<std::shared_ptr<const morphglass::Image>(const CaptureTarget &target, bool showsPointer)>
        picture{};
    std::function<void(Screenshot screenshot, ScreenshotService::Handler saved)> save{};
    // Until `stop`, or until it cannot go on. Null where nothing writes videos.
    std::function<
        void(const CaptureTarget &target, const CaptureOptions &options, ScreenshotService::Handler ended)>
        record{};
    std::function<void()> stop{};
    std::function<void(const std::filesystem::path &file)> open{};
    // To draw on a picture, and what was drawn.
    std::function<void(
        const std::filesystem::path &file,
        double scale,
        std::function<void(const std::shared_ptr<const morphglass::Image> &picture)> loaded
    )>
        load{};
    std::function<void(
        const std::filesystem::path &file, std::shared_ptr<const morphglass::Image> picture, Markup markup
    )>
        draw{};
    // The picture with it, while the file stays as it is.
    std::function<void(
        const std::filesystem::path &file,
        std::shared_ptr<const morphglass::Image> picture,
        Markup markup,
        Sharing sharing
    )>
        share{};
    std::function<bool()> canMail{};
    std::function<std::vector<Signature>()> signatures{};
    std::function<void(const std::vector<Signature> &signatures)> keepSignatures{};
    std::function<void(const std::filesystem::path &file)> showInFolder{};
    std::function<void(const std::filesystem::path &file)> remove{};
};

// The menu of `Options`. `choose` gets them as they would be after a row.
std::vector<MenuSection> captureMenu(
    const CaptureOptions &options,
    const std::vector<AudioInput> &microphones,
    const std::function<void(CaptureOptions options)> &choose,
    std::function<void()> chooseFolder
);

CaptureOptions keptCaptureOptions(const std::filesystem::path &folder = keptFolder());

void keep(const CaptureOptions &options, const std::filesystem::path &folder = keptFolder());

} // namespace dewmorph
