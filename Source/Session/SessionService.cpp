//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Session/SessionService.h"
#include "Services/DBus.h"
#include <cmath>
#include <fstream>
#include <sys/utsname.h>
#include <unistd.h>

namespace dewmorph {
namespace {

constexpr const char *logind = "org.freedesktop.login1";
constexpr const char *manager = "org.freedesktop.login1.Manager";
constexpr const char *managerPath = "/org/freedesktop/login1";
constexpr const char *session = "org.freedesktop.login1.Session";
// The one of the program, or the one on the screen when it runs outside of any, as a service of the user.
constexpr const char *sessionPath = "/org/freedesktop/login1/session/auto";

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

void SessionService::perform(SessionAction action) {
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
            case SessionAction::Restart:
                stop("Reboot");
                break;
            case SessionAction::ShutDown:
                stop("PowerOff");
                break;
            case SessionAction::Lock:
                call({logind, sessionPath, session}, "Lock", nullptr);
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
