//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Notifications/NotificationHistory.h"
#include "Images/ImageFile.h"
#include "Images/Pixels.h"
#include <algorithm>
#include <cstdio>
#include <gio/gio.h>

namespace dewmorph {
namespace {
using morphglass::Image;

constexpr const char *fileName = "notifications";
// The pictures, each one once: their width, their height and their pixels. Then the notifications: the
// number, the entry, the program, the title, the text, the seconds and which picture it has, from 1.
constexpr const char *format = "(a(uuau)a(ussssxu))";
// Of the side of a picture, for the largest that it is shown with two pixels for each point.
constexpr double side = 72;

GVariant *packed(const std::shared_ptr<const Image> &image) {
    const auto small = shrunk(image, side / image->scale());
    const auto size = small->pixelSize();
    std::vector<uint8_t> pixels;
    if (!small->source()->rasterize(size_t(size.width), size_t(size.height), size, pixels)) {
        return nullptr;
    }
    return g_variant_new(
        "(uu@au)",
        uint32_t(size.width),
        uint32_t(size.height),
        g_variant_new_fixed_array(G_VARIANT_TYPE_UINT32, pixels.data(), pixels.size() / 4, 4)
    );
}

std::shared_ptr<const Image> unpacked(GVariant *value) {
    uint32_t width = 0;
    uint32_t height = 0;
    g_autoptr(GVariant) pixels = nullptr;
    g_variant_get(value, "(uu@au)", &width, &height, &pixels);
    gsize count = 0;
    const auto *values = static_cast<const uint32_t *>(g_variant_get_fixed_array(pixels, &count, 4));
    if (width < 1 || height < 1 || width > side || height > side || count != size_t{width} * height) {
        return nullptr;
    }
    return tinted(
        Image::fromSource(
            std::make_shared<Pixels>(width, height, std::vector<uint32_t>(values, values + count), false)
        )
    );
}

} // namespace

std::vector<Notification> keptNotifications(const std::filesystem::path &folder) {
    g_autofree char *content = nullptr;
    gsize length = 0;
    if (!g_file_get_contents((folder / fileName).c_str(), &content, &length, nullptr)) {
        return {};
    }
    g_autoptr(GBytes) bytes = g_bytes_new_take(g_steal_pointer(&content), length);
    // What is wrong in it reads as empty.
    g_autoptr(GVariant) all =
        g_variant_ref_sink(g_variant_new_from_bytes(G_VARIANT_TYPE(format), bytes, FALSE));
    g_autoptr(GVariant) pictures = g_variant_get_child_value(all, 0);
    g_autoptr(GVariant) entries = g_variant_get_child_value(all, 1);
    std::vector<std::shared_ptr<const Image>> images;
    for (gsize index = 0; index < g_variant_n_children(pictures); ++index) {
        g_autoptr(GVariant) picture = g_variant_get_child_value(pictures, index);
        images.push_back(unpacked(picture));
    }
    std::vector<Notification> notifications;
    for (gsize index = 0; index < g_variant_n_children(entries); ++index) {
        uint32_t id = 0;
        const char *entry = nullptr;
        const char *application = nullptr;
        const char *title = nullptr;
        const char *text = nullptr;
        int64_t seconds = 0;
        uint32_t image = 0;
        g_autoptr(GVariant) one = g_variant_get_child_value(entries, index);
        g_variant_get(one, "(u&s&s&s&sxu)", &id, &entry, &application, &title, &text, &seconds, &image);
        if (id == 0) {
            continue;
        }
        // It came before all the others, so it does not come over the windows again.
        notifications.push_back(
            {.id = id,
             .application = application,
             .entry = entry,
             .title = title,
             .text = text,
             .image = image > 0 && image <= images.size() ? images[image - 1] : nullptr,
             .time = std::chrono::local_seconds(std::chrono::seconds(seconds))}
        );
    }
    return notifications;
}

void keep(const std::vector<Notification> &notifications, const std::filesystem::path &folder) {
    std::vector<std::shared_ptr<const Image>> images;
    GVariantBuilder pictures;
    GVariantBuilder entries;
    g_variant_builder_init(&pictures, G_VARIANT_TYPE("a(uuau)"));
    g_variant_builder_init(&entries, G_VARIANT_TYPE("a(ussssxu)"));
    for (const Notification &each : notifications) {
        if (each.isTransient) {
            continue;
        }
        auto place = std::ranges::find(images, each.image);
        if (each.image && place == images.end()) {
            if (GVariant *picture = packed(each.image)) {
                g_variant_builder_add_value(&pictures, picture);
                images.push_back(each.image);
                place = std::prev(images.end());
            }
        }
        g_variant_builder_add(
            &entries,
            "(ussssxu)",
            each.id,
            each.entry.c_str(),
            each.application.c_str(),
            each.title.c_str(),
            each.text.c_str(),
            int64_t{each.time.time_since_epoch().count()},
            place == images.end() ? 0 : static_cast<uint32_t>(place - images.begin()) + 1
        );
    }
    g_autoptr(GVariant) all = g_variant_ref_sink(g_variant_new(format, &pictures, &entries));
    std::error_code ignored;
    std::filesystem::create_directories(folder, ignored);
    g_autoptr(GError) error = nullptr;
    // It writes another one and puts it in its place.
    if (!g_file_set_contents_full(
            (folder / fileName).c_str(),
            static_cast<const char *>(g_variant_get_data(all)),
            static_cast<gssize>(g_variant_get_size(all)),
            G_FILE_SET_CONTENTS_CONSISTENT,
            0600,
            &error
        )) {
        std::fprintf(stderr, "Dewmorph: the notifications are not kept: %s\n", error->message);
    }
}

} // namespace dewmorph
