//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Display/BrightnessService.h"
#include "Services/DBus.h"
#include <algorithm>
#include <cmath>
#include <fcntl.h>
#include <fstream>
#include <glib-unix.h>
#include <string>
#include <unistd.h>
#include <utility>

namespace dewmorph {
namespace {

constexpr double lowestLevel = 0.01;
// Of the light that there was.
constexpr double dimmed = 0.4;

double numberIn(const std::filesystem::path &file) {
    double number = 0;
    std::ifstream(file) >> number;
    return number;
}

} // namespace

std::filesystem::path backlight(const std::filesystem::path &folder) {
    // The connector of a screen tells whether it is in use. Some cards do not say which one they light.
    const auto rank = [](const std::filesystem::path &screen) {
        std::string state;
        std::ifstream(screen / "device" / "enabled") >> state;
        return state == "enabled" ? 0 : state.empty() ? 1 : 2;
    };
    std::filesystem::path best;
    std::error_code error;
    for (const auto &entry : std::filesystem::directory_iterator(folder, error)) {
        const auto &screen = entry.path();
        if (numberIn(screen / "max_brightness") > 0 &&
            (best.empty() || std::pair(rank(screen), screen) < std::pair(rank(best), best))) {
            best = screen;
        }
    }
    return best;
}

BrightnessService::BrightnessService(Handler changed, std::filesystem::path folder)
    : handler_(std::make_shared<Handler>(std::move(changed))), folder_(std::move(folder)) {}

void BrightnessService::open(GDBusConnection *bus) {
    bus_ = bus;
    screen_ = backlight(folder_);
    if (!screen_.empty()) {
        maximum_ = numberIn(screen_ / "max_brightness");
        file_ = ::open((screen_ / "actual_brightness").c_str(), O_RDONLY | O_CLOEXEC);
    }
    if (file_ >= 0) {
        changes_ = g_unix_fd_source_new(file_, G_IO_PRI);
        const GUnixFDSourceFunc changed = [](int, GIOCondition, void *self) -> gboolean {
            static_cast<BrightnessService *>(self)->read();
            return G_SOURCE_CONTINUE;
        };
        g_source_set_callback(changes_, G_SOURCE_FUNC(changed), this, nullptr);
        g_source_attach(changes_, g_main_context_get_thread_default());
    }
    read();
}

void BrightnessService::close() {
    // Or it stays dimmed, and is taken for the usual one the next time.
    if (usualLevel_) {
        write(*std::exchange(usualLevel_, std::nullopt));
    }
    if (changes_) {
        g_source_destroy(changes_);
        g_source_unref(std::exchange(changes_, nullptr));
    }
    if (file_ >= 0) {
        ::close(std::exchange(file_, -1));
    }
    bus_ = nullptr;
    screen_.clear();
    read();
}

void BrightnessService::read() {
    if (file_ >= 0) {
        // Until it is read the kernel goes on saying that it changed.
        char text[32];
        [[maybe_unused]] const auto count = pread(file_, text, sizeof(text), 0);
    }
    std::optional<double> level;
    if (!screen_.empty()) {
        // What was asked for: what there is can be a little off it.
        level = std::clamp(numberIn(screen_ / "brightness") / maximum_, 0.0, 1.0);
    }
    if (level != level_) {
        level_ = level;
        performOnMainThread([handler = handler_, level] { (*handler)(level); });
    }
}

void BrightnessService::setLevel(double level) {
    perform([this, level] { write(level); });
}

void BrightnessService::setDimmed(bool isDimmed) {
    perform([this, isDimmed] {
        if (isDimmed && !usualLevel_ && level_) {
            usualLevel_ = level_;
            write(*level_ * dimmed);
        } else if (!isDimmed && usualLevel_) {
            write(*std::exchange(usualLevel_, std::nullopt));
        }
    });
}

void BrightnessService::write(double level) {
    if (!bus_ || screen_.empty()) {
        return;
    }
    const double value = std::round(std::clamp(level, lowestLevel, 1.0) * maximum_);
    dbus::call(
        bus_,
        {"org.freedesktop.login1", "/org/freedesktop/login1/session/auto", "org.freedesktop.login1.Session"},
        "SetBrightness",
        g_variant_new(
            "(ssu)", "backlight", screen_.filename().c_str(), static_cast<guint32>(std::max(value, 1.0))
        ),
        nullptr
    );
}

} // namespace dewmorph
