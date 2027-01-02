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
#include <functional>
#include <memory>
#include <string>

struct wl_surface;

namespace morphglass {
class ImageView;
}

namespace dewmorph {

// What there is to see: a part of the screen, or all of a window, also what is under others.
struct PictureSubject {
    // In points of the screen. Of a window, where it is, or nothing for a point to be a pixel.
    SDL_Rect part{};
    // The name of the window in ext-foreign-toplevel-list, or none for the screen.
    std::string window{};
    bool showsPointer = false;
    // A window of the shell: only what is behind it, where the compositor can tell.
    wl_surface *beneath = nullptr;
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

    // From any thread: it does not wait any more, for good.
    void interrupt();

    // Whether it has only what is behind the window, which the shell can draw without seeing itself.
    bool isBeneath() const;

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

// What is behind the window, a part of the shell, in this part of the screen. It is one that follow() goes on
// with where the compositor can tell, as Dewmorph's niri, and otherwise the same as pictureOf().
std::shared_ptr<const morphglass::Image> pictureBehind(SDL_Window *window, SDL_Rect part);

// Whether it is one that follow() goes on with.
bool isLive(const morphglass::Image &picture);

// Tells on the main thread each picture that comes after this one, whenever what is behind changes, for as long
// as what it gives is kept, which is let go of on the main thread too. Null when there are none. Once for each.
std::shared_ptr<void> follow(
    const morphglass::Image &picture,
    std::function<void(const std::shared_ptr<const morphglass::Image> &)> changed
);

// A view of the picture, and of those that come after it for as long as it is there.
std::shared_ptr<morphglass::ImageView> makeLiveView(const std::shared_ptr<const morphglass::Image> &picture);

} // namespace dewmorph
