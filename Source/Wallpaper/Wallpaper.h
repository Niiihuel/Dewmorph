//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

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
    // It grows from this place of the screen.
    std::function<void(const std::filesystem::path &file, const lightmorph::Rect &from)> show;
    // Nobody is choosing any more.
    std::function<void()> end;
};

// `Wallpapers`, among the pictures of the user.
std::filesystem::path wallpaperFolder();

// The pictures of a folder, by their name, those that move first. Without the small ones.
std::vector<Wallpaper> findWallpapers(const std::filesystem::path &folder);

// The one that has the name of the picture, beside it, or an empty path.
std::filesystem::path videoOf(const std::filesystem::path &picture);

// The small ones, which are kept in `folder` for the next time, and nothing else is. What is not a picture
// is left out.
void loadSmall(std::vector<Wallpaper> &wallpapers, const std::filesystem::path &folder);

// What the screen shows once the desktop goes from a wallpaper to another: the new one where the other was
// seen, or everywhere when that one is not known. With a pixel for each point, for the glass over it.
std::shared_ptr<const morphglass::Image> repainted(
    const morphglass::Image &screen,
    const std::shared_ptr<const morphglass::Image> &before,
    const morphglass::Image &after
);

} // namespace dewmorph
