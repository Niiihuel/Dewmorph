//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Views/WindowButtons/WindowButtons.h"
#include <SDL3/SDL.h>
#include <filesystem>
#include <functional>
#include <memory>

struct wl_callback;
#include <string>
#include <vector>

namespace dewmorph {

// Starts this program again with a word, for one of its windows.
void openOwnWindow(const char *word, const char *part = nullptr);

// The program of this name that is with this one, or nothing when it is not installed.
std::filesystem::path programBeside(const char *name);

void openBeside(const char *name, const char *word = nullptr, const char *part = nullptr);

// In the file manager that is beside this program, or in the one of the user, which only opens the folder.
void showInFolder(const std::string &path);

// With the tools of a screenshot, which are in the program beside this one.
void openInMarkup(const std::string &path);

// In a new message, if there is a program for them.
bool canMail();
void mail(const std::vector<std::string> &paths);

// Whether no other program has the window of this word, which is then of this one until it ends.
bool isOnlyWindow(const char *word);

// Of the buttons in the bar of a window, those of macOS 26: the kit's own are for fingers.
constexpr double barItemHeight = 36;
constexpr double barSymbolSize = 13;
// The bar of the kit is this much higher than that of a Mac, with the same buttons at the same place.
constexpr double barExcess = 2;

// Those of a window of macOS 27: what the bar and the content are over, the lines and every other row of a
// list. What is at the side is a little darker.
morphglass::Color windowContent();
morphglass::Color windowSide();
// Of a bar over what scrolls under it.
morphglass::Color windowBar();
morphglass::Color windowField();
morphglass::Color windowTitle();
morphglass::Color windowLine();
morphglass::Color windowStripe();

// A gray of a dark window, from 0 to 255 over black, with the color that macOS gives it from the wallpaper.
// shortcut: of all the wallpaper as the window opens, and not of what is behind it; ask again when it moves,
// once the compositor tells where windows are.
morphglass::Color tintedGray(double gray, double share = 0.098);

// Makes it as high as in macOS.
void setUpBar(morphglass::NavigationController &navigation);

// At the right of the bar, each in its glass, those that can be pressed now. The others are not there.
void showUsable(
    morphglass::NavigationItem &bar, const std::vector<std::shared_ptr<morphglass::BarButtonItem>> &buttons
);

// The start of a bar without places beside it, which the buttons of the window are over.
std::shared_ptr<morphglass::BarButtonItemGroup> roomForButtons(double width);

// Whether a drag there moves the window: its bar, where it has nothing else.
bool isGripOfBar(morphglass::NavigationController &navigation, lightmorph::Point point);

// The same above this height, in a window without that bar.
bool isGripOver(morphglass::View &root, lightmorph::Point point, double foot);

// What an ordinary window of the shell has in place of a frame: its edges change its size, what `isGrip` says
// moves it, and what is behind it is seen through it where the compositor can blur that. The compositor puts
// it beside the others as any other, unless it is one that comes over them, as what is as small as a dialog.
class WindowFrame final {
    public:
    // Before the window is seen, which has the size it wants by then. The background is that of the view.
    WindowFrame(
        SDL_Window *window,
        lightmorph::Size least,
        morphglass::View &view,
        const morphglass::Color &background,
        std::function<bool(lightmorph::Point)> isGrip,
        bool floats = false
    );

    ~WindowFrame();

    // Those that close it, put it away and fill the screen with it, over everything else in `inside`. Closing
    // asks the same as from the compositor.
    void addButtons(
        morphglass::View &inside, double margin = morphglass::WindowButtons::besideToolbar, bool canFillScreen = true
    );

    const std::shared_ptr<morphglass::WindowButtons> &buttons() const {
        return buttons_;
    }

    // Whether what is behind the window is seen through its background.
    bool isClear() const {
        return isClear_;
    }

    WindowFrame(const WindowFrame &) = delete;

    WindowFrame &operator=(const WindowFrame &) = delete;

    private:
    static bool SDLCALL watchFocus(void *frame, SDL_Event *event);

    static SDL_HitTestResult partAt(SDL_Window *window, const SDL_Point *point, void *frame);

    // Does the next of these once what is drawn next is on the screen.
    void awaitFrame();

    void allowAnySize();

    void loosen();

    void askForSize();

    SDL_Window *const window_;
    const lightmorph::Size least_;
    const std::function<bool(lightmorph::Point)> isGrip_;
    const bool isClear_;
    std::shared_ptr<morphglass::WindowButtons> buttons_;
    // Until it is on the screen.
    wl_callback *shown_ = nullptr;
    bool isLoose_ = false;
};

} // namespace dewmorph
