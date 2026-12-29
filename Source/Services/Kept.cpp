//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Services/Kept.h"
#include <cstdio>
#include <fcntl.h>
#include <glib.h>
#include <sys/file.h>
#include <unistd.h>

namespace dewmorph {
namespace {

constexpr const char *group = "Header";

GKeyFile *readKept(const std::filesystem::path &folder) {
    GKeyFile *file = g_key_file_new();
    g_key_file_load_from_file(file, (folder / "kept.ini").c_str(), G_KEY_FILE_NONE, nullptr);
    return file;
}

} // namespace

std::filesystem::path keptFolder() {
    return std::filesystem::path(g_get_user_state_dir()) / "dewmorph";
}

int64_t kept(const char *name, const std::filesystem::path &folder) {
    g_autoptr(GKeyFile) file = readKept(folder);
    return g_key_file_get_int64(file, group, name, nullptr);
}

std::string keptText(const char *name, const std::filesystem::path &folder) {
    g_autoptr(GKeyFile) file = readKept(folder);
    g_autofree char *text = g_key_file_get_string(file, group, name, nullptr);
    return text ? text : "";
}

void keep(const char *name, int64_t value, const std::filesystem::path &folder) {
    keep({{name, value}}, folder);
}

void keep(
    const std::vector<std::pair<std::string, int64_t>> &values,
    const std::filesystem::path &folder,
    const std::vector<std::pair<std::string, std::string>> &texts
) {
    std::error_code ignored;
    std::filesystem::create_directories(folder, ignored);
    // The settings are another program, and what one of them keeps between the two steps of the other one
    // would be lost.
    const int lock = open((folder / "kept.lock").c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    if (lock >= 0) {
        flock(lock, LOCK_EX);
    }
    g_autoptr(GKeyFile) file = readKept(folder);
    for (const auto &[name, text] : texts) {
        g_key_file_set_string(file, group, name.c_str(), text.c_str());
    }
    for (const auto &[name, value] : values) {
        g_key_file_set_int64(file, group, name.c_str(), value);
    }
    g_autoptr(GError) error = nullptr;
    // It writes another one and puts it in its place.
    if (!g_key_file_save_to_file(file, (folder / "kept.ini").c_str(), &error)) {
        std::fprintf(stderr, "Dewmorph: %s\n", error->message);
    }
    if (lock >= 0) {
        close(lock);
    }
}

void KeptWatch::open(GDBusConnection *) {
    std::error_code ignored;
    std::filesystem::create_directories(keptFolder(), ignored);
    g_autoptr(GFile) file = g_file_new_for_path((keptFolder() / "kept.ini").c_str());
    monitor_ = g_file_monitor_file(file, G_FILE_MONITOR_WATCH_MOVES, nullptr, nullptr);
    if (monitor_) {
        const auto changed = +[](GFileMonitor *, GFile *, GFile *, GFileMonitorEvent, KeptWatch *self) {
            performOnMainThread([handler = self->handler_] { (*handler)(); });
        };
        g_signal_connect(monitor_, "changed", G_CALLBACK(changed), this);
    }
}

void KeptWatch::close() {
    if (monitor_) {
        g_signal_handlers_disconnect_by_data(monitor_, this);
        g_clear_object(&monitor_);
    }
}

} // namespace dewmorph
