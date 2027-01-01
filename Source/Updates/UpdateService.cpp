//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Updates/UpdateService.h"
#include "Language/Language.h"
#include "Services/DBus.h"
#include "Services/Kept.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <climits>
#include <cmath>
#include <ctime>
#include <optional>
#include <sys/utsname.h>

namespace dewmorph {
namespace {

constexpr const char *systemd = "org.freedesktop.systemd1";
constexpr const char *unit = "dewmorph-update.service";
// As systemd writes its name in a path.
constexpr const char *unitPath = "/org/freedesktop/systemd1/unit/dewmorph_2dupdate_2eservice";
constexpr const char *logFile = "/run/dewmorph-update.log";
// What the script writes as it begins.
constexpr std::string_view beginning = ":: Dewmorph installs the updates";
constexpr const char *checkedName = "UpdatesChecked";
constexpr int64_t day = 24 * 60 * 60;
constexpr unsigned stepTime = 500;
// The session has enough to do as it begins.
constexpr unsigned firstDelay = 2 * 60 * 1000;
constexpr unsigned dailyDelay = 60 * 60 * 1000;

// What runs until the computer starts again, by the beginning of its name.
constexpr std::array<std::string_view, 9> deep{
    "linux", "systemd", "glibc", "mesa", "nvidia", "amd-ucode", "intel-ucode", "wayland", "dbus"
};

// How each line of what is installed begins, as "upgrading glibc...".
constexpr std::array<std::string_view, 5> changes{
    "upgrading", "installing", "reinstalling", "downgrading", "removing"
};

template <class Visit> void forEachLine(std::string_view text, const Visit &visit) {
    while (!text.empty()) {
        const size_t end = std::min(text.find('\n'), text.size());
        visit(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
}

std::vector<std::string_view> wordsOf(std::string_view line) {
    std::vector<std::string_view> words;
    while (!line.empty()) {
        const size_t end = std::min(line.find(' '), line.size());
        if (end > 0) {
            words.push_back(line.substr(0, end));
        }
        line.remove_prefix(std::min(end + 1, line.size()));
    }
    return words;
}

int numberOf(std::string_view text) {
    int number = 0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

std::string cachedDatabase() {
    return std::string(g_get_user_cache_dir()) + "/dewmorph/updates";
}

// Runs it without waiting. `done` is told on this thread what it wrote and with what it ended, or nothing
// when it could not run.
void run(
    std::vector<const char *> words,
    GCancellable *cancellable,
    std::function<void(std::optional<int> status, std::string text)> done
) {
    using Done = decltype(done);
    words.push_back(nullptr);
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(
        static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE)
    );
    g_subprocess_launcher_setenv(launcher, "LC_ALL", "C.UTF-8", true);
    g_subprocess_launcher_setenv(launcher, "CHECKUPDATES_DB", cachedDatabase().c_str(), true);
    g_autoptr(GSubprocess) program = g_subprocess_launcher_spawnv(launcher, words.data(), nullptr);
    if (!program) {
        done(std::nullopt, "");
        return;
    }
    g_subprocess_communicate_utf8_async(
        program,
        nullptr,
        cancellable,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            const std::unique_ptr<Done> done(static_cast<Done *>(data));
            GSubprocess *program = G_SUBPROCESS(source);
            g_autoptr(GError) error = nullptr;
            g_autofree char *text = nullptr;
            g_subprocess_communicate_utf8_finish(program, result, &text, nullptr, &error);
            if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
                return;
            }
            const bool hasEnded = !error && g_subprocess_get_if_exited(program);
            (*done)(
                hasEnded ? std::optional(g_subprocess_get_exit_status(program)) : std::nullopt,
                text ? text : ""
            );
        },
        new Done(std::move(done))
    );
}

} // namespace

std::vector<Update> readUpdates(std::string_view text) {
    std::vector<Update> updates;
    forEachLine(text, [&](std::string_view line) {
        const auto words = wordsOf(line);
        if (words.size() == 4 && words[2] == "->") {
            updates.push_back({std::string(words[0]), std::string(words[1]), std::string(words[3])});
        }
    });
    return updates;
}

void readDetails(std::vector<Update> &updates, std::string_view text) {
    Update *one = nullptr;
    forEachLine(text, [&](std::string_view line) {
        // "Name            : glibc", and what goes on in the next line begins with a space.
        const size_t colon = line.find(" : ");
        if (colon == std::string_view::npos || line.starts_with(' ')) {
            return;
        }
        const std::string_view key = line.substr(0, line.find_last_not_of(' ', colon) + 1);
        const std::string value(line.substr(colon + 3));
        if (key == "Name") {
            const auto found = std::ranges::find(updates, value, &Update::name);
            one = found != updates.end() && found->summary.empty() ? &*found : nullptr;
        } else if (!one) {
            return;
        } else if (key == "Description") {
            one->summary = value;
        } else if (key == "URL") {
            one->website = value;
        } else if (key == "Download Size") {
            // As "20.79 MiB".
            constexpr std::array<std::string_view, 4> units{"B", "KiB", "MiB", "GiB"};
            const auto unit = std::ranges::find(units, std::string_view(value).substr(value.find(' ') + 1));
            one->size = unit == units.end() ? 0
                                            : static_cast<uint64_t>(std::ldexp(
                                                  g_ascii_strtod(value.c_str(), nullptr),
                                                  static_cast<int>(10 * (unit - units.begin()))
                                              ));
        }
    });
}

UpdatesState readUpdateLog(std::string_view text) {
    UpdatesState state{.step = tr("Preparing")};
    int all = 0;
    int downloaded = 0;
    int installed = 0;
    forEachLine(text, [&](std::string_view line) {
        const auto words = wordsOf(line);
        if (words.empty()) {
            return;
        }
        if (line.starts_with(beginning)) {
            state.step = tr("Preparing");
            state.progress = 0;
            state.problem.clear();
            all = 0;
        } else if (line.starts_with("error: ") && state.problem.empty()) {
            // The first one is what happened, and the others what came of it.
            state.problem = line.substr(7);
        } else if (
            (words[0] == "Packages" || words[0] == "Package") && words.size() > 1 && words[1].starts_with('(')
        ) {
            // "Packages (29) one-1 two-2", or "Package (29)  Old Version" with the table of VerbosePkgLists.
            // Neither what is downloaded nor what is installed is numbered.
            all = std::max(numberOf(words[1].substr(1)), 1);
            downloaded = 0;
            installed = 0;
        } else if (line.starts_with(":: Running post-transaction hooks")) {
            state.step = tr("Finishing");
            state.progress = 0.95;
        } else if (all > 0 && words.back() == "downloading...") {
            downloaded = std::min(downloaded + 1, all);
            state.step = tr("Downloading ") + std::to_string(downloaded) + tr(" of ") + std::to_string(all);
            state.progress = 0.5 * downloaded / all;
        } else if (all > 0 && words.size() == 2 && std::ranges::find(changes, words[0]) != changes.end()) {
            installed = std::min(installed + 1, all);
            state.step = tr("Installing ") + std::to_string(installed) + tr(" of ") + std::to_string(all);
            state.progress = 0.5 + 0.45 * installed / all;
            state.needsRestart = state.needsRestart || std::ranges::any_of(deep, [&](std::string_view each) {
                                     return words[1].starts_with(each);
                                 });
        }
    });
    return state;
}

std::string downloadText(uint64_t bytes) {
    g_autofree char *text = g_format_size(bytes);
    return std::string(text) + tr(" to download");
}

UpdateService::UpdateService(Handler changed, bool isDaily)
    : handler_(std::make_shared<Handler>(std::move(changed))), isDaily_(isDaily) {}

void UpdateService::open(GDBusConnection *bus) {
    bus_ = bus;
    g_autofree char *checker = g_find_program_in_path("checkupdates");
    state_.isPresent = checker != nullptr;
    follow();
    checkOwn();
    if (!isWaiting_) {
        isWaiting_ = true;
        perform([this] { checkLater(); }, firstDelay);
    }
}

void UpdateService::close() {
    bus_ = nullptr;
}

void UpdateService::setDaily(bool isDaily) {
    perform([this, isDaily] { isDaily_ = isDaily; });
}

void UpdateService::checkLater() {
    // A computer that sleeps does not count the hours, so it is the clock that is asked.
    const int64_t passed = std::time(nullptr) - kept(checkedName);
    if (isDaily_ && (passed < 0 || passed >= day)) {
        checkNow();
    }
    perform([this] { checkLater(); }, dailyDelay);
}

void UpdateService::check() {
    perform([this] { checkNow(); });
}

void UpdateService::checkNow() {
    if (!state_.isPresent || state_.isChecking || state_.isInstalling) {
        return;
    }
    state_.isChecking = true;
    publish();
    g_mkdir_with_parents(cachedDatabase().c_str(), 0700);
    run({"checkupdates", "--nocolor"}, ending(), [this](std::optional<int> status, const std::string &text) {
        // As its manual says: 2 is that there are none.
        constexpr int none = 2;
        state_.isChecking = false;
        if (status != 0 && status != none) {
            state_.problem = tr("The updates cannot be found now. Is there a connection?");
            publish();
            return;
        }
        state_.wasChecked = true;
        state_.problem.clear();
        state_.found = readUpdates(text);
        keep(
            {{checkedName, std::time(nullptr)}, {updatesFoundName, static_cast<int64_t>(state_.found.size())}}
        );
        state_.size = 0;
        publish();
        if (!state_.found.empty()) {
            checkSize();
            checkDetails();
        }
    });
}

void UpdateService::checkSize() {
    const std::string database = cachedDatabase();
    run({"pacman", "-Su", "--dbpath", database.c_str(), "--print", "--print-format", "%s"},
        ending(),
        [this](std::optional<int>, const std::string &text) {
            uint64_t size = 0;
            forEachLine(text, [&](std::string_view line) {
                uint64_t one = 0;
                std::from_chars(line.data(), line.data() + line.size(), one);
                size += one;
            });
            state_.size = size;
            publish();
        });
}

void UpdateService::checkDetails() {
    const std::string database = cachedDatabase();
    std::vector<const char *> words{"pacman", "-Si", "--dbpath", database.c_str(), "--"};
    std::ranges::transform(state_.found, std::back_inserter(words), [](const Update &each) {
        return each.name.c_str();
    });
    run(std::move(words), ending(), [this](std::optional<int>, const std::string &text) {
        readDetails(state_.found, text);
        publish();
    });
}

void UpdateService::checkOwn() {
    run({"pacman", "-Qi", "--", "dewmorph"},
        ending(),
        [this](std::optional<int> status, const std::string &text) {
            std::vector<Update> own{{.name = "dewmorph", .before = "", .after = ""}};
            readDetails(own, text);
            forEachLine(text, [&](std::string_view line) {
                if (line.starts_with("Version ") && status == 0) {
                    own.front().after = line.substr(line.find(" : ") + 3);
                }
            });
            state_.own = own.front();
            publish();
        });
}

void UpdateService::install() {
    perform([this] {
        if (!bus_ || state_.isInstalling) {
            return;
        }
        state_.problem.clear();
        g_dbus_connection_call(
            bus_,
            systemd,
            "/org/freedesktop/systemd1",
            "org.freedesktop.systemd1.Manager",
            "StartUnit",
            g_variant_new("(ss)", unit, "fail"),
            nullptr,
            G_DBUS_CALL_FLAGS_ALLOW_INTERACTIVE_AUTHORIZATION,
            // As long as the user takes to write the password.
            INT_MAX,
            ending(),
            [](GObject *source, GAsyncResult *result, gpointer data) {
                g_autoptr(GError) error = nullptr;
                const dbus::Value reply(
                    g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, &error)
                );
                if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
                    return;
                }
                auto &self = *static_cast<UpdateService *>(data);
                if (reply) {
                    self.state_.isInstalling = true;
                    self.state_.step = tr("Preparing");
                    self.state_.progress = 0;
                    self.publish();
                    self.follow();
                    return;
                }
                g_autofree char *name = g_dbus_error_get_remote_error(error);
                const std::string_view kind = name ? name : "";
                // Who refuses knows it.
                if (kind != "org.freedesktop.DBus.Error.InteractiveAuthorizationRequired" &&
                    kind != "org.freedesktop.DBus.Error.AccessDenied") {
                    g_dbus_error_strip_remote_error(error);
                    self.state_.problem = error->message;
                }
                self.publish();
            },
            this
        );
    });
}

void UpdateService::follow() {
    if (!bus_) {
        return;
    }
    dbus::call(
        bus_,
        {systemd, unitPath, "org.freedesktop.DBus.Properties"},
        "Get",
        g_variant_new("(ss)", "org.freedesktop.systemd1.Unit", "ActiveState"),
        ending(),
        [this](GVariant *reply) {
            g_autoptr(GVariant) state = nullptr;
            if (reply) {
                g_variant_get(reply, "(v)", &state);
            }
            // systemd itself is installed again at times, and does not answer then.
            read(state ? dbus::text(state) : state_.isInstalling ? "activating" : "");
        }
    );
}

void UpdateService::read(const std::string &state) {
    g_autofree char *text = nullptr;
    g_file_get_contents(logFile, &text, nullptr, nullptr);
    const UpdatesState log = readUpdateLog(text ? text : "");
    const bool wasInstalling = state_.isInstalling;
    state_.isInstalling = state == "activating" || state == "active";
    state_.step = log.step;
    state_.progress = log.progress;
    if (state_.isInstalling) {
        perform([this] { follow(); }, stepTime);
    } else if (wasInstalling || state == "failed") {
        state_.problem = state != "failed"     ? ""
                         : log.problem.empty() ? tr("The updates were not installed.")
                                               : log.problem;
    }
    if (!state_.isInstalling) {
        utsname system{};
        uname(&system);
        std::error_code problem;
        // Without what the kernel is made of, what is plugged in from now on may not work.
        state_.needsRestart =
            log.needsRestart ||
            (std::filesystem::exists("/usr/lib/modules", problem) &&
             !std::filesystem::exists(std::filesystem::path("/usr/lib/modules") / system.release, problem));
        // The file that this runs from is not there any more.
        state_.needsLogOut =
            std::filesystem::read_symlink("/proc/self/exe", problem).string().ends_with(" (deleted)");
    }
    publish();
    if (wasInstalling && !state_.isInstalling) {
        checkOwn();
    }
    if (wasInstalling && !state_.isInstalling && state_.problem.empty()) {
        checkNow();
    }
}

void UpdateService::publish() {
    performOnMainThread([handler = handler_, state = state_] { (*handler)(state); });
}

} // namespace dewmorph
