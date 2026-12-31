//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/ServiceLoop.h"
#include "Wallpaper/Wallpaper.h"
#include <gio/gio.h>

namespace dewmorph {

// Draws the wallpaper behind the windows, as the lines of its input tell, until that ends. It is a program of
// its own, as the kit draws a single window, and shows nothing until there is a wallpaper.
int drawWallpaper(const std::string &screen);

// Has the wallpaper that the user chose drawn, once there is one. Until then whatever draws the desktop goes
// on as it was. The choice is kept in the settings of the desktop, where the lock screen looks for it.
class WallpaperService final {
    public:
    // On the screen of this name.
    explicit WallpaperService(std::string screen);

    ~WallpaperService();

    WallpaperService(const WallpaperService &) = delete;

    WallpaperService &operator=(const WallpaperService &) = delete;

    // `found` is called on the main thread.
    void find(WallpaperActions::Found found);

    // It may be the next one: a large picture takes a moment to read.
    void prepare(const std::filesystem::path &file);

    // `loaded` is called on the main thread.
    void load(const std::filesystem::path &file, double side, WallpaperActions::Loaded loaded);

    // At once, for who covers it meanwhile.
    void show(const std::filesystem::path &file);

    // The user chose it elsewhere, as in the settings.
    void follow(const std::filesystem::path &file);

    // Nobody is choosing any more.
    void end();

    // Whether one that moves does it: with a window in front, nobody looks at it.
    void setPlaying(bool isPlaying);

    private:
    // All of it on the thread.
    void say(const std::string &line);

    void start();

    void hangUp();

    ServiceLoop loop_;
    std::filesystem::path chosen_;
    bool isPlaying_ = true;
    GSubprocess *program_ = nullptr;
    const std::string screen_;
    // Its input, or -1.
    int line_ = -1;
};

} // namespace dewmorph
