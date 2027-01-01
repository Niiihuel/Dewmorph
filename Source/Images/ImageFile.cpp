//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Images/ImageFile.h"
#include "Images/Orientation.h"
#include "Images/Pixels.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <librsvg/rsvg.h>
#include <string>

namespace dewmorph {
namespace {
using morphglass::Image;

constexpr uintmax_t mostBytes = 4 * 1024 * 1024;

// Between the darkest and the lightest of what is still one gray.
constexpr int grayRange = 48;

std::shared_ptr<const Image> drawVector(const std::filesystem::path &path, int side) {
    g_autoptr(GFile) file = g_file_new_for_path(path.c_str());
    RsvgHandle *vector = rsvg_handle_new_from_gfile_sync(file, RSVG_HANDLE_FLAGS_NONE, nullptr, nullptr);
    if (!vector) {
        return nullptr;
    }
    // Cairo's pixels are those of the kit.
    std::vector<uint32_t> values(size_t(side) * side);
    cairo_surface_t *surface = cairo_image_surface_create_for_data(
        reinterpret_cast<unsigned char *>(values.data()), CAIRO_FORMAT_ARGB32, side, side, side * 4
    );
    cairo_t *context = cairo_create(surface);
    const RsvgRectangle whole{0, 0, double(side), double(side)};
    const bool isDrawn = rsvg_handle_render_document(vector, context, &whole, nullptr);
    cairo_destroy(context);
    cairo_surface_flush(surface);
    cairo_surface_destroy(surface);
    g_object_unref(vector);
    return isDrawn ? Image::fromSource(std::make_shared<Pixels>(side, side, std::move(values), false))
                   : nullptr;
}

// Its pixels, each with its alpha apart as files have them, and not in its colors.
std::vector<uint8_t> pixelsOf(const Image &picture) {
    const auto size = picture.pixelSize();
    std::vector<uint8_t> bytes;
    picture.source()->rasterize(size_t(size.width), size_t(size.height), size, bytes);
    for (size_t at = 0; !picture.source()->isOpaque() && at + 3 < bytes.size(); at += 4) {
        const unsigned alpha = bytes[at + 3];
        for (size_t channel = 0; channel < 3 && alpha > 0; ++channel) {
            bytes[at + channel] =
                static_cast<uint8_t>(std::min((bytes[at + channel] * 255U + alpha / 2) / alpha, 255U));
        }
    }
    return bytes;
}

// The kit draws the pixels as the file has them, and a phone says apart how it was held.
std::shared_ptr<const Image> upright(const std::shared_ptr<const Image> &picture, int orientation) {
    if (!picture || orientation == 1) {
        return picture;
    }
    const auto whole = picture->pixelSize();
    const auto wide = static_cast<size_t>(whole.width);
    const auto high = static_cast<size_t>(whole.height);
    std::vector<uint8_t> bytes;
    if (!picture->source()->rasterize(wide, high, whole, bytes)) {
        return picture;
    }
    const bool isLying = orientation >= 5;
    const size_t width = isLying ? high : wide;
    const size_t height = isLying ? wide : high;
    std::vector<uint32_t> values(width * height);
    for (size_t y = 0; y < height; ++y) {
        for (size_t x = 0; x < width; ++x) {
            size_t column = isLying ? y : x;
            size_t row = isLying ? x : y;
            if (orientation == 2 || orientation == 3 || orientation == 7 || orientation == 8) {
                column = wide - 1 - column;
            }
            if (orientation == 3 || orientation == 4 || orientation == 6 || orientation == 7) {
                row = high - 1 - row;
            }
            std::memcpy(&values[y * width + x], bytes.data() + (row * wide + column) * 4, 4);
        }
    }
    return Image::fromSource(
        std::make_shared<Pixels>(width, height, std::move(values), picture->source()->isOpaque())
    );
}

} // namespace

std::shared_ptr<const Image> loadImage(const std::filesystem::path &path, int vectorSide) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error)) {
        return nullptr;
    }
    const auto kind = path.extension();
    if (kind != ".svg" && kind != ".svgz") {
        const auto picture = Image::fromFile(path);
        // The Exif is among the first parts, none of which is over 64 KiB.
        std::string head(picture ? 256 << 10 : 0, '\0');
        std::ifstream file(path, std::ios::binary);
        file.read(head.data(), static_cast<std::streamsize>(head.size()));
        head.resize(static_cast<size_t>(file.gcount()));
        return upright(picture, orientationOf(head));
    }
    const auto size = std::filesystem::file_size(path, error);
    return !error && size <= mostBytes ? drawVector(path, vectorSide) : nullptr;
}

std::vector<uint8_t> encode(const Image &picture) {
    const auto size = picture.pixelSize();
    std::vector<uint8_t> pixels = pixelsOf(picture);
    std::vector<uint8_t> result;
    if (pixels.empty()) {
        return result;
    }
    SDL_Surface *surface = SDL_CreateSurfaceFrom(
        static_cast<int>(size.width),
        static_cast<int>(size.height),
        picture.source()->isOpaque() ? SDL_PIXELFORMAT_XRGB8888 : SDL_PIXELFORMAT_ARGB8888,
        pixels.data(),
        static_cast<int>(size.width) * 4
    );
    SDL_IOStream *stream = SDL_IOFromDynamicMem();
    if (surface && stream && SDL_SavePNG_IO(surface, stream, false)) {
        const auto *bytes = static_cast<const uint8_t *>(SDL_GetPointerProperty(
            SDL_GetIOProperties(stream), SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER, nullptr
        ));
        result.assign(bytes, bytes + SDL_GetIOSize(stream));
    }
    SDL_CloseIO(stream);
    SDL_DestroySurface(surface);
    return result;
}

std::shared_ptr<const Image> tinted(const std::shared_ptr<const Image> &icon) {
    const auto size = icon->pixelSize();
    std::vector<uint8_t> pixels;
    if (!icon->source()->rasterize(size_t(size.width), size_t(size.height), size, pixels)) {
        return icon;
    }
    int darkest = 255;
    int lightest = 0;
    for (size_t index = 0; index + 3 < pixels.size(); index += 4) {
        const int alpha = pixels[index + 3];
        // The edges say little of the color.
        for (size_t channel = 0; channel < 3 && alpha >= 128; ++channel) {
            const int value = std::min(pixels[index + channel] * 255 / alpha, 255);
            darkest = std::min(darkest, value);
            lightest = std::max(lightest, value);
        }
    }
    return lightest - darkest < grayRange
               ? icon->withRenderingMode(morphglass::ImageRenderingMode::AlwaysTemplate)
               : icon;
}

std::shared_ptr<const Image> shrunk(const std::shared_ptr<const Image> &picture, double longestSide) {
    if (!picture) {
        return nullptr;
    }
    const auto size = picture->size();
    const double ratio = longestSide / std::max(size.width, size.height);
    const auto whole = picture->pixelSize();
    const auto wide = static_cast<size_t>(whole.width);
    const auto high = static_cast<size_t>(whole.height);
    std::vector<uint8_t> bytes;
    if (ratio >= 1 || !picture->source()->rasterize(wide, high, whole, bytes)) {
        return picture;
    }
    const size_t width = std::max(std::lround(whole.width * ratio), 1L);
    const size_t height = std::max(std::lround(whole.height * ratio), 1L);
    std::vector<uint32_t> values(width * height);
    for (size_t y = 0; y < height; ++y) {
        for (size_t x = 0; x < width; ++x) {
            const size_t top = y * high / height;
            const size_t bottom = (y + 1) * high / height;
            const size_t left = x * wide / width;
            const size_t right = (x + 1) * wide / width;
            std::array<uint32_t, 4> sum{};
            for (size_t row = top; row < bottom; ++row) {
                for (size_t at = 4 * (row * wide + left); at < 4 * (row * wide + right); ++at) {
                    sum[at % 4] += bytes[at];
                }
            }
            const auto count = static_cast<uint32_t>((bottom - top) * (right - left));
            for (size_t channel = 0; channel < 4; ++channel) {
                values[y * width + x] |= (sum[channel] / count) << (8 * channel);
            }
        }
    }
    return Image::fromSource(
        std::make_shared<Pixels>(width, height, std::move(values), picture->source()->isOpaque()),
        picture->scale()
    );
}

} // namespace dewmorph
