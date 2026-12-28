//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Privacy/CameraService.h"
#include "Applications/ApplicationIcon.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <fcntl.h>
#include <glib-unix.h>
#include <set>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <tuple>
#include <unistd.h>
#include <utility>

namespace dewmorph {
namespace {
namespace fs = std::filesystem;

constexpr unsigned settling = 300;
constexpr const char *prefix = "video";

// The same file under any name, as in a container's folder of devices.
using File = std::tuple<uint32_t, uint32_t, uint64_t>;

// Without asking a disk that is far, which may not answer.
std::optional<File> fileAt(const fs::path &path) {
    struct statx status{};
    if (statx(AT_FDCWD, path.c_str(), AT_NO_AUTOMOUNT | AT_STATX_DONT_SYNC, STATX_INO, &status) != 0) {
        return {};
    }
    return File{status.stx_dev_major, status.stx_dev_minor, status.stx_ino};
}

std::string programOf(const fs::path &process) {
    std::error_code error;
    std::string name = fs::read_symlink(process / "exe", error).filename().string();
    // It was updated while it runs.
    if (const auto end = name.rfind(" (deleted)"); end != std::string::npos) {
        name.resize(end);
    }
    return name;
}

} // namespace

CameraService::CameraService(Handler changed, fs::path devices)
    : handler_(std::make_shared<Handler>(std::move(changed))), devices_(std::move(devices)) {
    loop_.start([this] { return open(); }, [this] { close(); });
}

CameraService::~CameraService() {
    loop_.stop();
}

bool CameraService::open() {
    changes_ = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    // A camera can come later, and can be opened once it has its permissions.
    if (changes_ < 0 || inotify_add_watch(changes_, devices_.c_str(), IN_CREATE | IN_ATTRIB) < 0) {
        return false;
    }
    source_ = g_unix_fd_source_new(changes_, G_IO_IN);
    const GUnixFDSourceFunc changed = [](int file, GIOCondition, void *self) -> gboolean {
        alignas(inotify_event) std::array<char, 4096> events;
        bool isCamera = false;
        for (ssize_t size = 0; (size = read(file, events.data(), events.size())) > 0;) {
            for (ssize_t at = 0; at < size;) {
                const auto *event = reinterpret_cast<const inotify_event *>(events.data() + at);
                // With a name it is of the folder, where everything else is too.
                isCamera = isCamera || event->len == 0 || g_str_has_prefix(event->name, prefix);
                at += static_cast<ssize_t>(sizeof(inotify_event) + event->len);
            }
        }
        if (isCamera) {
            static_cast<CameraService *>(self)->lookSoon();
        }
        return G_SOURCE_CONTINUE;
    };
    g_source_set_callback(source_, G_SOURCE_FUNC(changed), this, nullptr);
    g_source_attach(source_, loop_.context());
    look();
    return true;
}

void CameraService::close() {
    if (source_) {
        g_source_destroy(source_);
        g_source_unref(std::exchange(source_, nullptr));
    }
    if (changes_ >= 0) {
        ::close(std::exchange(changes_, -1));
    }
}

void CameraService::lookSoon() {
    if (!std::exchange(looks_, true)) {
        loop_.perform(
            [this] {
                looks_ = false;
                look();
            },
            settling
        );
    }
}

void CameraService::look() {
    std::error_code error;
    std::set<File> cameras;
    for (const auto &device : fs::directory_iterator(devices_, error)) {
        if (device.path().filename().string().starts_with(prefix)) {
            // The one that is watched already stays as it is.
            inotify_add_watch(changes_, device.path().c_str(), IN_OPEN | IN_CLOSE);
            if (const auto file = fileAt(device.path())) {
                cameras.insert(*file);
            }
        }
    }
    std::set<std::string> programs;
    for (const auto &process : fs::directory_iterator("/proc", error)) {
        if (cameras.empty() || !g_ascii_isdigit(process.path().filename().string().front())) {
            continue;
        }
        std::error_code hidden;
        const bool hasCamera =
            std::ranges::any_of(fs::directory_iterator(process.path() / "fd", hidden), [&](const auto &each) {
                const auto file = fileAt(each.path());
                return file && cameras.contains(*file);
            });
        const std::string program = hasCamera ? programOf(process.path()) : "";
        if (!program.empty() && program != "pipewire" && program != "wireplumber") {
            programs.insert(installedName(program).value_or(program));
        }
    }
    std::vector<std::string> names(programs.begin(), programs.end());
    if (names != published_) {
        published_ = names;
        performOnMainThread([handler = std::weak_ptr(handler_), names = std::move(names)] {
            if (const auto changed = handler.lock()) {
                (*changed)(names);
            }
        });
    }
}

} // namespace dewmorph
