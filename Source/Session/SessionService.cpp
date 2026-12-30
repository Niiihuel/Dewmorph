//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Session/SessionService.h"
#include "Lock/LockScreen.h"
#include "Services/DBus.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <gio/gunixfdlist.h>
#include <string_view>
#include <sys/utsname.h>
#include <unistd.h>
#include <utility>

namespace dewmorph {
namespace {

constexpr const char *logind = "org.freedesktop.login1";
constexpr const char *manager = "org.freedesktop.login1.Manager";
constexpr const char *managerPath = "/org/freedesktop/login1";
constexpr const char *session = "org.freedesktop.login1.Session";
// The one of the program, or the one on the screen when it runs outside of any, as a service of the user.
constexpr const char *sessionPath = "/org/freedesktop/login1/session/auto";

constexpr int patience = 2000;

// What follows the name in the first line that starts with it.
std::string valueOf(const char *path, const std::string &name) {
    std::ifstream file(path);
    for (std::string line; std::getline(file, line);) {
        if (line.starts_with(name)) {
            const auto start = line.find_first_not_of(" \t:=\"", name.size());
            const auto end = line.find_last_not_of(" \"");
            return start == std::string::npos ? "" : line.substr(start, end + 1 - start);
        }
    }
    return "";
}

} // namespace

SessionService::~SessionService() {
    // The locker goes on.
    g_clear_object(&lockerLines_);
    g_clear_object(&locker_);
}

void SessionService::open(GDBusConnection *bus) {
    bus_ = bus;
    if (!isGuard_) {
        return;
    }
    sleeping_ = g_dbus_connection_signal_subscribe(
        bus,
        logind,
        manager,
        "PrepareForSleep",
        managerPath,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        [](GDBusConnection *,
           const char *,
           const char *,
           const char *,
           const char *,
           GVariant *arguments,
           gpointer data) {
            gboolean isGoing = FALSE;
            g_variant_get(arguments, "(b)", &isGoing);
            static_cast<SessionService *>(data)->prepareSleep(isGoing);
        },
        this,
        nullptr
    );
    // It may be what this was started for.
    const dbus::Value reply(g_dbus_connection_call_sync(
        bus,
        logind,
        managerPath,
        "org.freedesktop.DBus.Properties",
        "Get",
        g_variant_new("(ss)", manager, "PreparingForSleep"),
        G_VARIANT_TYPE("(v)"),
        G_DBUS_CALL_FLAGS_NONE,
        patience,
        ending(),
        nullptr
    ));
    g_autoptr(GVariant) isGoing = nullptr;
    if (reply) {
        g_variant_get(reply.get(), "(v)", &isGoing);
    }
    if (dbus::isTrue(isGoing)) {
        prepareSleep(true);
    } else {
        delaySleep();
    }
}

void SessionService::prepareSleep(bool isGoing) {
    if (!isGoing) {
        delaySleep();
    }
    if (sleeps_) {
        performOnMainThread([this, isGoing] { sleeps_(isGoing); });
    } else if (isGoing) {
        lockNow([this](bool) { letSleep(); });
    }
}

void SessionService::allowSleep() {
    SystemService::perform([this] { letSleep(); });
}

void SessionService::close() {
    if (sleeping_) {
        g_dbus_connection_signal_unsubscribe(bus_, std::exchange(sleeping_, 0));
    }
    bus_ = nullptr;
    letSleep();
}

void SessionService::delaySleep() {
    if (delay_ >= 0) {
        return;
    }
    g_autoptr(GError) error = nullptr;
    g_autoptr(GUnixFDList) files = nullptr;
    const dbus::Value reply(g_dbus_connection_call_with_unix_fd_list_sync(
        bus_,
        logind,
        managerPath,
        manager,
        "Inhibit",
        g_variant_new("(ssss)", "sleep", "Dewmorph", "To lock the screen before", "delay"),
        G_VARIANT_TYPE("(h)"),
        G_DBUS_CALL_FLAGS_NONE,
        patience,
        nullptr,
        &files,
        ending(),
        &error
    ));
    if (reply && files) {
        gint32 place = 0;
        g_variant_get(reply.get(), "(h)", &place);
        delay_ = g_unix_fd_list_get(files, place, nullptr);
    } else {
        std::fprintf(stderr, "Dewmorph: the screen may lock after the computer sleeps: %s\n", error->message);
    }
}

void SessionService::letSleep() {
    if (delay_ >= 0) {
        ::close(std::exchange(delay_, -1));
    }
}

void SessionService::lock(LockHandler then) {
    SystemService::perform([this, then = std::move(then)] {
        lockNow([then](bool isLocked) { performOnMainThread([then, isLocked] { then(isLocked); }); });
    });
}

void SessionService::lockNow(LockHandler then) {
    waiting_.push_back(std::move(then));
    if (isLocked_) {
        endWaiting();
    } else {
        startLocker();
    }
}

void SessionService::startLocker() {
    if (locker_) {
        return;
    }
    g_autoptr(GError) error = nullptr;
    locker_ = g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE, &error, "/proc/self/exe", "lock", nullptr);
    if (!locker_) {
        std::fprintf(stderr, "Dewmorph: the screen cannot be locked: %s\n", error->message);
        endWaiting();
        return;
    }
    lockerLines_ = g_data_input_stream_new(g_subprocess_get_stdout_pipe(locker_));
    readLocker();
}

void SessionService::readLocker() {
    g_data_input_stream_read_line_async(
        lockerLines_,
        G_PRIORITY_DEFAULT,
        ending(),
        [](GObject *lines, GAsyncResult *result, gpointer data) {
            g_autoptr(GError) error = nullptr;
            g_autofree char *line =
                g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(lines), result, nullptr, &error);
            if (!g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
                static_cast<SessionService *>(data)->lockerSaid(line);
            }
        },
        this
    );
}

void SessionService::lockerSaid(const char *line) {
    if (!line) {
        setLocked(false);
        g_clear_object(&lockerLines_);
        g_clear_object(&locker_);
        endWaiting();
        return;
    }
    const std::string_view said(line);
    if (said == lockerLocked) {
        setLocked(true);
        endWaiting();
    } else if (said == lockerUnlocked) {
        setLocked(false);
    }
    readLocker();
}

void SessionService::setLocked(bool isLocked) {
    if (std::exchange(isLocked_, isLocked) != isLocked && lockChanged_) {
        performOnMainThread([this, isLocked] { lockChanged_(isLocked); });
    }
}

void SessionService::endWaiting() {
    for (const auto &then : std::exchange(waiting_, {})) {
        then(isLocked_);
    }
}

void SessionService::perform(SessionAction action) {
    if (action == SessionAction::Lock) {
        lock([](bool) {});
        return;
    }
    SystemService::perform([this, action] {
        if (!bus_) {
            return;
        }
        const auto call = [this](const dbus::Address &address, const char *method, GVariant *arguments) {
            dbus::call(bus_, address, method, arguments, ending());
        };
        const auto stop = [&](const char *method) {
            call({logind, managerPath, manager}, method, g_variant_new("(b)", TRUE));
        };
        switch (action) {
            case SessionAction::Sleep:
                stop("Suspend");
                break;
            case SessionAction::Hibernate:
                // Nobody is there to be asked for a password. Without a place for its memory, it stays on.
                call({logind, managerPath, manager}, "Hibernate", g_variant_new("(b)", FALSE));
                break;
            case SessionAction::Restart:
                stop("Reboot");
                break;
            case SessionAction::ShutDown:
                stop("PowerOff");
                break;
            case SessionAction::Lock:
                break;
            case SessionAction::LogOut:
                call({logind, sessionPath, session}, "Terminate", nullptr);
                break;
        }
    });
}

Computer thisComputer() {
    utsname system{};
    uname(&system);
    const double bytes =
        static_cast<double>(sysconf(_SC_PHYS_PAGES)) * static_cast<double>(sysconf(_SC_PAGESIZE));
    return {
        .name = system.nodename,
        .processor = valueOf("/proc/cpuinfo", "model name"),
        // The system keeps some of it, and it is sold in even gigabytes.
        .memory = std::to_string(2 * std::lround(std::ceil(bytes / (1 << 30) / 2))) + " GB",
        .system = valueOf("/etc/os-release", "PRETTY_NAME"),
        .kernel = system.release
    };
}

} // namespace dewmorph
