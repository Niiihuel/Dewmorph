//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "StatsReader.h"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <string>
#include <string_view>
#include <unistd.h>
#include <utility>

namespace {

volatile std::sig_atomic_t stopRequested = 0;

double monotonicSeconds() {
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

void emit(const std::string &line) {
    std::fwrite(line.data(), 1, line.size(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

bool wantsImmediateRefresh(const std::string &line) {
    return line.find("\"refresh\"") != std::string::npos ||
           (line.find("\"popover\"") != std::string::npos && line.find("\"open\":true") != std::string::npos);
}

// Its own events are of one shape, with words that have nothing to escape.
bool has(const std::string &line, const std::string &key, const std::string &value) {
    return line.find("\"" + key + "\":\"" + value + "\"") != std::string::npos;
}

// Whether the line is one of its settings.
bool takeSetting(const std::string &line, dewmorph::stats::Shown &shown, int &intervalMs) {
    if (!has(line, "event", "setting")) {
        return false;
    }
    const std::pair<const char *, bool *> meters[] = {
        {"cpu", &shown.cpu},
        {"memory", &shown.memory},
        {"gpu", &shown.gpu},
        {"network", &shown.network},
        {"temperature", &shown.temperature}
    };
    for (const auto &[name, isShown] : meters) {
        if (has(line, "id", name)) {
            *isShown = has(line, "value", "on");
        }
    }
    if (has(line, "id", "interval")) {
        for (const int seconds : {1, 2, 5}) {
            intervalMs = has(line, "value", std::to_string(seconds)) ? seconds * 1000 : intervalMs;
        }
    }
    return true;
}

} // namespace

int main(int argc, char **argv) {
    bool once = false;
    int intervalMs = 1000;
    dewmorph::stats::Shown shown;
    std::filesystem::path root = "/";
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--once") {
            once = true;
        } else if (arg == "--interval" && i + 1 < argc) {
            intervalMs = std::max(250, std::atoi(argv[++i]));
        } else if (arg == "--root" && i + 1 < argc) {
            root = argv[++i];
        }
    }

    std::signal(SIGINT, [](int) { stopRequested = 1; });
    std::signal(SIGTERM, [](int) { stopRequested = 1; });
    std::signal(SIGPIPE, SIG_IGN);
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    dewmorph::stats::StatsReader reader(root);
    if (once) {
        if (root == "/") {
            (void)reader.read(monotonicSeconds());
            usleep(100'000);
        }
        emit(dewmorph::stats::snapshotToJson(reader.read(monotonicSeconds())));
        return EXIT_SUCCESS;
    }

    // Immediate first reading so the bar displays instantly.
    emit(dewmorph::stats::snapshotToJson(reader.read(monotonicSeconds())));

    std::string inputBuffer;
    char chunk[1024];
    while (!stopRequested) {
        pollfd pfd{.fd = STDIN_FILENO, .events = POLLIN, .revents = 0};
        const int ready = poll(&pfd, 1, intervalMs);
        bool refreshNow = false;
        if (ready > 0) {
            if (pfd.revents & POLLIN) {
                const ssize_t got = read(STDIN_FILENO, chunk, sizeof(chunk));
                if (got == 0) {
                    // Parent closed stdin — exit cleanly so no orphan remains.
                    break;
                }
                if (got > 0) {
                    inputBuffer.append(chunk, static_cast<size_t>(got));
                    for (size_t nl = inputBuffer.find('\n'); nl != std::string::npos; nl = inputBuffer.find('\n')) {
                        const std::string line = inputBuffer.substr(0, nl);
                        inputBuffer.erase(0, nl + 1);
                        if (takeSetting(line, shown, intervalMs) || wantsImmediateRefresh(line)) {
                            refreshNow = true;
                        }
                    }
                    if (inputBuffer.size() > 8192) {
                        inputBuffer.clear();
                    }
                }
            } else if (pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) {
                break;
            }
        }
        if (stopRequested) {
            break;
        }
        if (ready == 0 || refreshNow) {
            emit(dewmorph::stats::snapshotToJson(reader.read(monotonicSeconds()), shown));
        }
    }
    return EXIT_SUCCESS;
}
