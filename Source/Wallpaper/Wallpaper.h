//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Images/Image.h"
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace dewmorph {

struct Wallpaper {
    std::filesystem::path file{};
    // For one that moves, or empty.
    std::filesystem::path video{};
    std::string name{};
    // To choose it by.
    std::shared_ptr<const morphglass::Image> small{};
};

// What the header asks for as the user chooses one.
struct WallpaperActions {
    // All of them, and the one that the desktop has if the user chose it.
    using Found = std::function<void(std::vector<Wallpaper> all, const std::filesystem::path &current)>;

    std::function<void(Found found)> find;
    // It may be the next one.
    std::function<void(const std::filesystem::path &file)> prepare;
    using Loaded = std::function<void(const std::shared_ptr<const morphglass::Image> &picture)>;
    // With this many pixels at its longest side, if it has them, or null.
    std::function<void(const std::filesystem::path &file, double side, Loaded loaded)> load;
    // At once, for who covers the desktop meanwhile.
    std::function<void(const std::filesystem::path &file)> show;
    // Nobody is choosing any more.
    std::function<void()> end;
};

// `Wallpapers`, among the pictures of the user.
std::filesystem::path wallpaperFolder();

// Those that come with the shell, beside it.
std::filesystem::path ownWallpaperFolder();

// The one of who has not chosen any.
std::filesystem::path usualWallpaper();

// Those of the user, and then those that come with the shell.
std::vector<Wallpaper> allWallpapers();

// The pictures of a folder, by their name, those that move first. Without the small ones.
std::vector<Wallpaper> findWallpapers(const std::filesystem::path &folder);

// The one that has the name of the picture, beside it, or an empty path.
std::filesystem::path videoOf(const std::filesystem::path &picture);

// The small ones, which are kept in `folder` for the next time, and nothing else is. What is not a picture
// is left out.
void loadSmall(std::vector<Wallpaper> &wallpapers, const std::filesystem::path &folder);

// How light it is, from 0 to 1, along the first `height` points of a screen that it fills.
double lightnessAbove(const morphglass::Image &picture, lightmorph::Size screen, double height);

// The average of its colors, each from 0 to 1.
morphglass::Color averageOf(const morphglass::Image &picture);

// Where the windows of the other programs of the shell find the one of the desktop.
std::filesystem::path averageFile();

void shareAverage(const morphglass::Color &color, const std::filesystem::path &file = averageFile());

// The one that was told, or a gray when none was.
morphglass::Color sharedAverage(const std::filesystem::path &file = averageFile());

// Where the login screen has its picture, which it cannot take from the folder of the user.
std::filesystem::path loginWallpaper();

// Copies it there, if the installer of the login screen left the file to this user.
void shareWithLogin(
    const std::filesystem::path &picture, const std::filesystem::path &file = loginWallpaper()
);

// Its colors without its shapes and darker, for what is over it to be seen.
std::shared_ptr<const morphglass::Image> blurred(const morphglass::Image &picture);

} // namespace dewmorph
