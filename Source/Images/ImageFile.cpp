//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Images/ImageFile.h"
#include "Images/Pixels.h"
#include <librsvg/rsvg.h>

namespace dewmorph {
namespace {
using morphglass::Image;

// The largest that an icon is shown, in a notification, at twice its size.
constexpr int side = 72;
constexpr uintmax_t mostBytes = 4 * 1024 * 1024;

std::shared_ptr<const Image> drawVector(const std::filesystem::path &path) {
    g_autoptr(GFile) file = g_file_new_for_path(path.c_str());
    RsvgHandle *vector = rsvg_handle_new_from_gfile_sync(file, RSVG_HANDLE_FLAGS_NONE, nullptr, nullptr);
    if (!vector) {
        return nullptr;
    }
    // Cairo's pixels are those of the kit.
    std::vector<uint32_t> values(side * side);
    cairo_surface_t *surface = cairo_image_surface_create_for_data(
        reinterpret_cast<unsigned char *>(values.data()), CAIRO_FORMAT_ARGB32, side, side, side * 4
    );
    cairo_t *context = cairo_create(surface);
    const RsvgRectangle whole{0, 0, side, side};
    const bool isDrawn = rsvg_handle_render_document(vector, context, &whole, nullptr);
    cairo_destroy(context);
    cairo_surface_flush(surface);
    cairo_surface_destroy(surface);
    g_object_unref(vector);
    return isDrawn ? Image::fromSource(std::make_shared<Pixels>(side, side, std::move(values), false))
                   : nullptr;
}

} // namespace

std::shared_ptr<const Image> loadImage(const std::filesystem::path &path) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error)) {
        return nullptr;
    }
    const auto kind = path.extension();
    if (kind != ".svg" && kind != ".svgz") {
        return Image::fromFile(path);
    }
    const auto size = std::filesystem::file_size(path, error);
    return !error && size <= mostBytes ? drawVector(path) : nullptr;
}

} // namespace dewmorph
