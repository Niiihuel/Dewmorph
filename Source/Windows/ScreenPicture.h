//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <SDL3/SDL.h>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace dewmorph {

// What there is to see: a part of the screen, or all of a window, also what is under others.
struct PictureSubject {
    // In points of the screen. Of a window, where it is, or nothing for a point to be a pixel.
    SDL_Rect part{};
    // The name of the window in ext-foreign-toplevel-list, or none for the screen.
    std::string window{};
    bool showsPointer = false;
};

// One picture after another of the same, for as long as this is there.
class ScreenSource final {
    public:
    enum class Answer : uint8_t {
        Taken,
        // Nothing has changed, or the compositor takes its time. It can be asked again.
        Late,
        // The compositor does not let a program see it, or the window was closed.
        Gone
    };

    // As the compositor wrote it.
    struct Picture {
        // Of wl_shm.
        uint32_t format;
        uint32_t width;
        uint32_t height;
        const uint8_t *firstRow;
        // From a row to the next, which is before it when the picture is upside down.
        ptrdiff_t stride;
        uint32_t bytesPerPixel;
    };

    // On the main thread, for the screen of the window. All the rest on a single one, whichever it is.
    ScreenSource(SDL_Window *window, PictureSubject subject);

    ~ScreenSource();

    ScreenSource(const ScreenSource &) = delete;

    ScreenSource &operator=(const ScreenSource &) = delete;

    // Waits for the first picture, and then for one with something new.
    Answer take(std::chrono::milliseconds patience);

    // The last one, once there is any, until another one is taken.
    Picture picture() const;

    // Of the same, for the kit.
    std::shared_ptr<const morphglass::Image> image() const;

    private:
    struct Connection;

    std::unique_ptr<Connection> connection_;
};

// What it shows now, the shell included. It keeps nothing. Null when it cannot be seen, or the compositor
// does not answer in time. It is a long one, since what waits comes without glass otherwise, and a compositor
// that is that busy would not show it before either.
std::shared_ptr<const morphglass::Image> pictureOf(
    SDL_Window *window,
    PictureSubject subject,
    std::chrono::milliseconds patience = std::chrono::milliseconds(500)
);

} // namespace dewmorph
