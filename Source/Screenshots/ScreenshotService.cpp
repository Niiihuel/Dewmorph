//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/ScreenshotService.h"
#include "Images/ImageFile.h"
#include "Scene/ImageContent.h"
#include "Screenshots/ThumbnailView.h"
#include <SDL3/SDL.h>
#include "Images/Pixels.h"
#include "Services/DBus.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <format>
#include <vector>

namespace dewmorph {
namespace {
using morphglass::Image;

constexpr const char *shutter = "/usr/share/sounds/freedesktop/stereo/camera-shutter.oga";

constexpr const char *portalName = "org.freedesktop.portal.Desktop";
constexpr const char *portalPath = "/org/freedesktop/portal/desktop";

// Of the shadow of a window in the pictures of a Mac, in points: how far it reaches at each side and below
// its middle, how soft it is, and how dark.
constexpr double shadowReach = 56;
constexpr double shadowDrop = 18;
constexpr double shadowSoftness = 18;
constexpr double shadowAlpha = 0.5;

// Of a rectangle with round corners that fills this one: how much of the pixel is in it.
double coverage(size_t x, size_t y, size_t width, size_t height, double radius) {
    const auto beyond = [radius](size_t at, size_t length) {
        const double middle = static_cast<double>(at) + 0.5;
        return std::max({radius - middle, middle - (static_cast<double>(length) - radius), 0.0});
    };
    const double distance = std::hypot(beyond(x, width), beyond(y, height));
    return std::clamp(radius - distance + 0.5, 0.0, 1.0);
}

// The average of the `radius` values at each side, along rows or, with the width for a step, columns.
void average(
    std::vector<float> &values, size_t lines, size_t length, size_t step, size_t nextLine, size_t radius
) {
    std::vector<float> line(length);
    for (size_t index = 0; index < lines; ++index) {
        float *first = values.data() + index * nextLine;
        for (size_t at = 0; at < length; ++at) {
            line[at] = first[at * step];
        }
        double sum = 0;
        for (size_t at = 0; at < std::min(radius, length); ++at) {
            sum += line[at];
        }
        for (size_t at = 0; at < length; ++at) {
            sum += at + radius < length ? line[at + radius] : 0;
            sum -= at > radius ? line[at - radius - 1] : 0;
            first[at * step] = static_cast<float>(sum / static_cast<double>(2 * radius + 1));
        }
    }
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

// The bytes of the PNG. None when there is no memory for it.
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

// Through a program: a compositor takes nothing to paste from one without the keyboard, as the shell is by
// then, but for a protocol that SDL does not have. It stays there when the shell ends, too.
void copy(const std::vector<uint8_t> &png) {
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocess) program = g_subprocess_new(
        static_cast<GSubprocessFlags>(
            G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_SILENCE |
            G_SUBPROCESS_FLAGS_STDERR_SILENCE
        ),
        &error,
        "wl-copy",
        "--type",
        "image/png",
        nullptr
    );
    g_autoptr(GBytes) bytes = g_bytes_new(png.data(), png.size());
    if (!program || !g_subprocess_communicate(program, bytes, nullptr, nullptr, nullptr, &error)) {
        std::fprintf(stderr, "Dewmorph: the screenshot is not copied: %s\n", error->message);
    } else if (!g_subprocess_get_successful(program)) {
        std::fprintf(stderr, "Dewmorph: the screenshot is not copied\n");
    }
}

// Whole or not at all. Says whether it could, and reports why not.
bool write(const std::vector<uint8_t> &png, const std::filesystem::path &file) {
    if (png.empty()) {
        std::fprintf(stderr, "Dewmorph: the screenshot is not kept: %s\n", SDL_GetError());
        return false;
    }
    std::error_code ignored;
    std::filesystem::create_directories(file.parent_path(), ignored);
    g_autoptr(GError) error = nullptr;
    // It writes another one and puts it in its place: a disk can be full.
    if (!g_file_set_contents(
            file.c_str(), reinterpret_cast<const char *>(png.data()), static_cast<gssize>(png.size()), &error
        )) {
        std::fprintf(stderr, "Dewmorph: the screenshot is not kept: %s\n", error->message);
        return false;
    }
    return true;
}

void playShutter() {
    char program[] = "pw-play";
    std::string file = shutter;
    char *arguments[]{program, file.data(), nullptr};
    std::error_code error;
    if (std::filesystem::exists(file, error)) {
        g_spawn_async(
            nullptr,
            arguments,
            nullptr,
            static_cast<GSpawnFlags>(
                G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL
            ),
            nullptr,
            nullptr,
            nullptr,
            nullptr
        );
    }
}

} // namespace

ScreenshotService::ScreenshotService() {
    loop_.start([] { return true; }, [this] { g_clear_object(&bus_); });
}

ScreenshotService::~ScreenshotService() {
    loop_.stop();
}

void ScreenshotService::save(Screenshot screenshot, Handler saved) {
    loop_.perform([screenshot = std::move(screenshot), saved = std::move(saved), time = screenshotTime()] {
        playShutter();
        const auto picture =
            screenshot.cornerRadius
                ? windowPicture(*screenshot.picture, *screenshot.cornerRadius, screenshot.hasShadow)
                : screenshot.picture;
        const auto file =
            screenshot.goesToClipboard
                ? std::filesystem::path()
                : screenshotFile(screenshot.folder.empty() ? screenshotFolder() : screenshot.folder, time);
        performOnMainThread([saved, file, thumbnail = shrunk(picture, ThumbnailView::longestSide)] {
            saved(file, thumbnail);
        });
        const std::vector<uint8_t> png = encode(*picture);
        if (png.empty() || (!file.empty() && !write(png, file))) {
            performOnMainThread([saved, file] { saved(file, nullptr); });
        }
        if (!png.empty()) {
            copy(png);
        }
    });
}

void ScreenshotService::chooseFolder(std::function<void(const std::filesystem::path &folder)> chosen) {
    loop_.perform([this, chosen = std::move(chosen)] {
        using Answer = std::function<void(std::filesystem::path)>;
        const Answer answer = [chosen](std::filesystem::path folder) {
            performOnMainThread([chosen, folder = std::move(folder)] { chosen(folder); });
        };
        // A dialog that was still open goes with its connection.
        g_clear_object(&bus_);
        bus_ = dbus::connect(G_BUS_TYPE_SESSION, nullptr);
        if (!bus_) {
            answer({});
            return;
        }
        g_dbus_connection_signal_subscribe(
            bus_,
            portalName,
            "org.freedesktop.portal.Request",
            "Response",
            nullptr,
            nullptr,
            G_DBUS_SIGNAL_FLAGS_NONE,
            [](GDBusConnection *,
               const char *,
               const char *,
               const char *,
               const char *,
               GVariant *parameters,
               gpointer data) {
                guint32 code = 1;
                g_autoptr(GVariant) results = nullptr;
                if (g_variant_is_of_type(parameters, G_VARIANT_TYPE("(ua{sv})"))) {
                    g_variant_get(parameters, "(u@a{sv})", &code, &results);
                }
                g_autofree const char **uris = nullptr;
                std::filesystem::path folder;
                if (code == 0 && g_variant_lookup(results, "uris", "^a&s", &uris) && uris[0]) {
                    g_autofree char *path = g_filename_from_uri(uris[0], nullptr, nullptr);
                    folder = path ? path : "";
                }
                (*static_cast<Answer *>(data))(std::move(folder));
            },
            new Answer(answer),
            [](gpointer data) { delete static_cast<Answer *>(data); }
        );
        GVariantBuilder options;
        g_variant_builder_init(&options, G_VARIANT_TYPE_VARDICT);
        g_variant_builder_add(&options, "{sv}", "directory", g_variant_new_boolean(TRUE));
        g_variant_builder_add(
            &options,
            "{sv}",
            "current_folder",
            g_variant_new_bytestring(screenshotFolder().parent_path().c_str())
        );
        dbus::call(
            bus_,
            {portalName, portalPath, "org.freedesktop.portal.FileChooser"},
            "OpenFile",
            g_variant_new("(ssa{sv})", "", "Save To", &options),
            nullptr,
            [answer](GVariant *reply) {
                if (!reply) {
                    std::fprintf(stderr, "Dewmorph: there is no dialog to choose a folder\n");
                    answer({});
                }
            }
        );
    });
}

void ScreenshotService::open(const std::filesystem::path &file) {
    loop_.perform([file] {
        g_autoptr(GError) error = nullptr;
        g_autofree char *uri = g_filename_to_uri(file.c_str(), nullptr, &error);
        if (!uri || !g_app_info_launch_default_for_uri(uri, nullptr, &error)) {
            std::fprintf(stderr, "Dewmorph: the screenshot does not open: %s\n", error->message);
        }
    });
}

void ScreenshotService::load(
    const std::filesystem::path &file,
    double scale,
    std::function<void(const std::shared_ptr<const Image> &picture)> loaded
) {
    loop_.perform([file, scale, loaded = std::move(loaded)] {
        performOnMainThread([loaded, picture = Image::fromFile(file, scale)] { loaded(picture); });
    });
}

void ScreenshotService::draw(
    const std::filesystem::path &file, std::shared_ptr<const Image> picture, Markup markup
) {
    loop_.perform([file, picture = std::move(picture), markup = std::move(markup)] {
        const auto drawn = flatten(picture, markup);
        const std::vector<uint8_t> png = drawn ? encode(*drawn) : std::vector<uint8_t>();
        write(png, file);
        // It can be pasted even if the disk is full.
        if (!png.empty()) {
            copy(png);
        }
    });
}

void ScreenshotService::share(
    const std::filesystem::path &file, std::shared_ptr<const Image> picture, Markup markup, Sharing sharing
) {
    loop_.perform([this, file, picture = std::move(picture), markup = std::move(markup), sharing] {
        const auto drawn = flatten(picture, markup);
        const std::vector<uint8_t> png = drawn ? encode(*drawn) : std::vector<uint8_t>();
        if (png.empty()) {
            return;
        }
        if (sharing == Sharing::Copy) {
            copy(png);
            return;
        }
        const auto folder = std::filesystem::path(g_get_user_runtime_dir()) / "dewmorph";
        std::error_code ignored;
        std::filesystem::create_directories(folder, ignored);
        const auto sent = folder / file.filename();
        if (!write(png, sent)) {
            return;
        }
        if (sharing == Sharing::Open) {
            open(sent);
            return;
        }
        g_autoptr(GError) error = nullptr;
        g_autoptr(GSubprocess) program = g_subprocess_new(
            G_SUBPROCESS_FLAGS_STDOUT_SILENCE, &error, "xdg-email", "--attach", sent.c_str(), nullptr
        );
        if (!program) {
            std::fprintf(stderr, "Dewmorph: the screenshot is not mailed: %s\n", error->message);
        }
    });
}

bool ScreenshotService::canMail() {
    g_autofree char *program = g_find_program_in_path("xdg-email");
    g_autoptr(GAppInfo) mail = g_app_info_get_default_for_uri_scheme("mailto");
    return program && mail;
}

void ScreenshotService::showInFolder(const std::filesystem::path &file) {
    loop_.perform([file] {
        g_autoptr(GError) error = nullptr;
        g_autofree char *uri = g_filename_to_uri(file.c_str(), nullptr, &error);
        g_autoptr(GDBusConnection) bus = uri ? g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &error) : nullptr;
        const char *uris[]{uri, nullptr};
        const dbus::Value reply(
            bus ? g_dbus_connection_call_sync(
                      bus,
                      "org.freedesktop.FileManager1",
                      "/org/freedesktop/FileManager1",
                      "org.freedesktop.FileManager1",
                      "ShowItems",
                      g_variant_new("(^ass)", uris, ""),
                      nullptr,
                      G_DBUS_CALL_FLAGS_NONE,
                      -1,
                      nullptr,
                      &error
                  )
                : nullptr
        );
        if (!reply) {
            std::fprintf(stderr, "Dewmorph: the folder is not shown: %s\n", error->message);
        }
    });
}

void ScreenshotService::remove(const std::filesystem::path &file) {
    loop_.perform([file] {
        g_autoptr(GError) error = nullptr;
        g_autoptr(GFile) one = g_file_new_for_path(file.c_str());
        if (!g_file_trash(one, nullptr, &error)) {
            std::fprintf(stderr, "Dewmorph: the screenshot is not in the trash: %s\n", error->message);
        }
    });
}

std::filesystem::path screenshotFolder() {
    const char *pictures = g_get_user_special_dir(G_USER_DIRECTORY_PICTURES);
    return (pictures ? std::filesystem::path(pictures)
                     : std::filesystem::path(g_get_home_dir()) / "Pictures") /
           "Screenshots";
}

std::chrono::local_seconds screenshotTime() {
    // That of the kit has no seconds.
    return std::chrono::current_zone()->to_local(
        std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now())
    );
}

std::filesystem::path screenshotFile(
    const std::filesystem::path &folder,
    std::chrono::local_seconds time,
    const char *kind,
    const char *extension
) {
    const std::string name = std::format("{} {:%Y-%m-%d} at {:%H.%M.%S}", kind, time, time);
    auto file = folder / (name + extension);
    std::error_code error;
    for (int number = 2; std::filesystem::exists(file, error); ++number) {
        file = folder / std::format("{} ({}){}", name, number, extension);
    }
    return file;
}

std::shared_ptr<const Image> windowPicture(const Image &picture, double cornerRadius, bool hasShadow) {
    const auto size = picture.pixelSize();
    const auto width = static_cast<size_t>(size.width);
    const auto height = static_cast<size_t>(size.height);
    std::vector<uint8_t> window;
    if (!picture.source()->rasterize(width, height, size, window)) {
        return nullptr;
    }
    const double scale = picture.scale();
    const double radius = cornerRadius * scale;
    const size_t margin = hasShadow ? static_cast<size_t>(std::lround(shadowReach * scale)) : 0;
    const auto drop = static_cast<size_t>(hasShadow ? std::lround(shadowDrop * scale) : 0);
    const size_t top = margin - drop;
    const size_t wide = width + 2 * margin;
    const size_t high = height + 2 * margin;
    std::vector<uint8_t> result(wide * high * 4);
    std::vector<float> shadow(hasShadow ? wide * high : 0);
    for (size_t y = 0; y < height; ++y) {
        for (size_t x = 0; x < width; ++x) {
            const double part = radius > 0 ? coverage(x, y, width, height, radius) : 1;
            const uint8_t *from = window.data() + 4 * (y * width + x);
            uint8_t *to = result.data() + 4 * ((y + top) * wide + x + margin);
            for (size_t channel = 0; channel < 4; ++channel) {
                to[channel] = static_cast<uint8_t>(std::lround(from[channel] * part));
            }
            if (hasShadow) {
                shadow[(y + margin) * wide + x + margin] = static_cast<float>(part);
            }
        }
    }
    if (hasShadow) {
        // Three averages are very near to a Gaussian of this deviation.
        const auto reach = static_cast<size_t>(std::lround(shadowSoftness * scale - 0.5));
        for (int time = 0; time < 3; ++time) {
            average(shadow, high, wide, 1, wide, reach);
            average(shadow, wide, high, wide, 1, reach);
        }
        for (size_t at = 0; at < shadow.size(); ++at) {
            uint8_t &alpha = result[4 * at + 3];
            alpha = static_cast<uint8_t>(alpha + std::lround((255 - alpha) * shadowAlpha * shadow[at]));
        }
    }
    std::vector<uint32_t> values(wide * high);
    std::memcpy(values.data(), result.data(), result.size());
    return Image::fromSource(std::make_shared<Pixels>(wide, high, std::move(values), false), scale);
}

bool writePicture(const Image &picture, const std::filesystem::path &file) {
    return write(encode(picture), file);
}

} // namespace dewmorph
