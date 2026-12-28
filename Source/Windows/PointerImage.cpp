//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/PointerImage.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <map>

namespace dewmorph {
namespace {
// In points, with the point that it shows in the middle.
// shortcut: one image, which is soft on a screen with more pixels. Hyprland 0.57 draws a larger one, that SDL
// asks it to make smaller, as large as it is; add SDL_AddSurfaceAlternateImage when it does not.
constexpr int side = 32;
constexpr int crossReach = 11;

// Where it is black.
using Mask = std::array<uint8_t, side * side>;

Mask crossMask() {
    Mask mask{};
    for (int at = side / 2 - crossReach; at < side / 2 + crossReach; ++at) {
        mask[side / 2 * side + at] = mask[at * side + side / 2] = 255;
    }
    return mask;
}

// Its body, what is over it, and its lens, with a ring around. The kit gives its symbols to layers only.
double cameraInk(double x, double y) {
    const auto isIn = [&](double centerY, double halfWidth, double halfHeight, double radius) {
        const double beyondX = std::max(std::abs(x) - halfWidth + radius, 0.0);
        const double beyondY = std::max(std::abs(y - centerY) - halfHeight + radius, 0.0);
        return std::hypot(beyondX, beyondY) <= radius;
    };
    const double fromLens = std::hypot(x, y - 1);
    const bool isBody = isIn(1, 9.5, 6.5, 2.5) || isIn(-5, 4, 2.5, 1.5);
    return isBody && !(fromLens > 2.6 && fromLens < 4.1) ? 1 : 0;
}

Mask cameraMask() {
    // In each direction, for smooth edges.
    constexpr int samples = 4;
    Mask mask{};
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            double sum = 0;
            for (int index = 0; index < samples * samples; ++index) {
                sum += cameraInk(
                    x + (index % samples + 0.5) / samples - side / 2.0,
                    y + (index / samples + 0.5) / samples - side / 2.0
                );
            }
            mask[y * side + x] = static_cast<uint8_t>(std::lround(255 * sum / samples / samples));
        }
    }
    return mask;
}

// Black with a white edge, to be seen over anything.
SDL_Cursor *make(const Mask &mask) {
    SDL_Surface *surface = SDL_CreateSurface(side, side, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) {
        return nullptr;
    }
    for (int y = 0; y < side; ++y) {
        auto *row =
            reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(surface->pixels) + y * surface->pitch);
        for (int x = 0; x < side; ++x) {
            uint8_t around = 0;
            for (int nearY = std::max(y - 1, 0); nearY <= std::min(y + 1, side - 1); ++nearY) {
                for (int nearX = std::max(x - 1, 0); nearX <= std::min(x + 1, side - 1); ++nearX) {
                    around = std::max(around, mask[nearY * side + nearX]);
                }
            }
            const uint32_t white = 255U - mask[y * side + x];
            row[x] = uint32_t(around) << 24 | white << 16 | white << 8 | white;
        }
    }
    SDL_Cursor *cursor = SDL_CreateColorCursor(surface, side / 2, side / 2);
    SDL_DestroySurface(surface);
    return cursor;
}

SDL_Cursor *make(Pointer pointer) {
    switch (pointer) {
        case Pointer::Arrow:
            break;
        case Pointer::Cross:
            return make(crossMask());
        case Pointer::Camera:
            return make(cameraMask());
        case Pointer::Move:
            return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_MOVE);
        case Pointer::LeftRight:
            return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
        case Pointer::UpDown:
            return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
        case Pointer::Falling:
            return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NWSE_RESIZE);
        case Pointer::Rising:
            return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NESW_RESIZE);
    }
    return SDL_GetDefaultCursor();
}

} // namespace

void showPointer(Pointer pointer) {
    // SDL frees them when it ends.
    static std::map<Pointer, SDL_Cursor *> known;
    const auto [cursor, isNew] = known.try_emplace(pointer);
    if (isNew) {
        cursor->second = make(pointer);
    }
    SDL_SetCursor(cursor->second);
}

} // namespace dewmorph
