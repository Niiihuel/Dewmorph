//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Screenshots/ScreenshotService.h"
#include "Windows/ScreenPicture.h"
#include <thread>

namespace dewmorph {

// A video of the screen or of a window, from when it is made until stop(), on a thread of its own. It is
// written by `ffmpeg`, a program of its own that the computer may not have.
class ScreenRecorder final {
    public:
    // Whether there is such a program.
    static bool isAvailable();

    // On the main thread. `microphone` is the name of its node in PipeWire, or empty for a video without
    // sound, and no folder is screenshotFolder(). `ended` is called on the main thread, once, when the video
    // is whole, also when its window was closed; without a small picture if it could not be kept.
    ScreenRecorder(
        SDL_Window *window,
        PictureSubject subject,
        std::filesystem::path folder,
        std::string microphone,
        ScreenshotService::Handler ended
    );

    // Ends the video, and waits until it is whole.
    ~ScreenRecorder() = default;

    ScreenRecorder(const ScreenRecorder &) = delete;

    ScreenRecorder &operator=(const ScreenRecorder &) = delete;

    void stop() {
        thread_.request_stop();
    }

    private:
    // Where it is, with the first of its pictures. Null when it could not be made.
    std::shared_ptr<const morphglass::Image>
    record(const std::stop_token &stops, const std::string &microphone, const std::filesystem::path &file);

    ScreenSource source_;
    std::jthread thread_;
};

} // namespace dewmorph
