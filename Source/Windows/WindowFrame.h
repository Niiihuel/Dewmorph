//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include <SDL3/SDL.h>
#include <functional>
#include <memory>

struct wl_callback;
#include <string>
#include <vector>

namespace dewmorph {

// Starts this program again with a word, for one of its windows.
void openOwnWindow(const char *word, const char *part = nullptr);

// In the file manager that is beside this program, or in the one of the user, which only opens the folder.
void showInFolder(const std::string &path);

// Whether no other program has the window of this word, which is then of this one until it ends.
bool isOnlyWindow(const char *word);

// Of the buttons in the bar of a window, those of macOS 26: the kit's own are for fingers.
constexpr double barItemHeight = 36;
constexpr double barSymbolSize = 13;

// Makes it as high as in macOS.
void setUpBar(morphglass::NavigationController &navigation);

// At the right of the bar, each in its glass, those that can be pressed now. The others are not there.
void showUsable(
    morphglass::NavigationItem &bar, const std::vector<std::shared_ptr<morphglass::BarButtonItem>> &buttons
);

// Whether a drag there moves the window: its bar, where it has nothing else.
bool isGripOfBar(morphglass::NavigationController &navigation, lightmorph::Point point);

// What an ordinary window of the shell has in place of a frame: its edges change its size, what `isGrip` says
// moves it, and what is behind it is seen through it where the compositor can blur that. It comes floating,
// and from then on the compositor does with it as with any other.
class WindowFrame final {
    public:
    // Before the window is seen, which has the size it wants by then. The background is that of the view.
    WindowFrame(
        SDL_Window *window,
        lightmorph::Size least,
        morphglass::View &view,
        const morphglass::Color &background,
        std::function<bool(lightmorph::Point)> isGrip
    );

    ~WindowFrame();

    // Whether what is behind the window is seen through its background.
    bool isClear() const {
        return isClear_;
    }

    WindowFrame(const WindowFrame &) = delete;

    WindowFrame &operator=(const WindowFrame &) = delete;

    private:
    static SDL_HitTestResult partAt(SDL_Window *window, const SDL_Point *point, void *frame);

    // Does the next of these once what is drawn next is on the screen.
    void awaitFrame();

    void loosen();

    void askForSize();

    SDL_Window *const window_;
    const lightmorph::Size least_;
    const std::function<bool(lightmorph::Point)> isGrip_;
    const bool isClear_;
    // Until it is on the screen.
    wl_callback *shown_ = nullptr;
    bool isLoose_ = false;
};

} // namespace dewmorph
