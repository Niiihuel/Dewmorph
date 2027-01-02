//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "AwakeEngine.h"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <poll.h>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include <vector>

namespace {

volatile std::sig_atomic_t stopRequested = 0;

double epochSeconds() {
    using Clock = std::chrono::system_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

double monoSeconds() {
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

void emit(const std::string &line) {
    std::fwrite(line.data(), 1, line.size(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

std::string extractJsonString(const std::string &json, const std::string &key) {
    const std::string pattern = "\"" + key + "\":";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) {
        return {};
    }
    pos += pattern.size();
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) {
        ++pos;
    }
    if (pos >= json.size() || json[pos] != '"') {
        return {};
    }
    ++pos;
    std::string out;
    while (pos < json.size() && json[pos] != '"') {
        if (json[pos] == '\\' && pos + 1 < json.size()) {
            ++pos;
        }
        out.push_back(json[pos++]);
    }
    return out;
}

int openUnixServer(const std::string &path) {
    unlink(path.c_str());
    const int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return -1;
    }
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    if (path.size() >= sizeof(addr.sun_path)) {
        close(fd);
        return -1;
    }
    std::memcpy(addr.sun_path, path.c_str(), path.size() + 1);
    if (bind(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)) != 0 || listen(fd, 8) != 0) {
        close(fd);
        return -1;
    }
    chmod(path.c_str(), 0600);
    return fd;
}

std::vector<std::string> splitWords(const std::string &line) {
    std::vector<std::string> words;
    std::istringstream iss(line);
    for (std::string w; iss >> w;) {
        words.push_back(std::move(w));
    }
    return words;
}

} // namespace

int main(int argc, char **argv) {
    bool once = false;
    std::filesystem::path root = "/";
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--once") {
            once = true;
        } else if (arg == "--root" && i + 1 < argc) {
            root = argv[++i];
        }
    }

    std::signal(SIGINT, [](int) { stopRequested = 1; });
    std::signal(SIGTERM, [](int) { stopRequested = 1; });
    std::signal(SIGPIPE, SIG_IGN);
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    dewmorph::awake::AwakeEngine engine(
        root, dewmorph::awake::AwakeEngine::defaultStateFile(), root == "/"
    );
    if (once) {
        emit(engine.toPluginJson(epochSeconds(), monoSeconds()));
        return EXIT_SUCCESS;
    }

    const std::string sockPath = dewmorph::awake::defaultSocketPath();
    const int serverFd = openUnixServer(sockPath);

    std::string lastJson = engine.toPluginJson(epochSeconds(), monoSeconds());
    emit(lastJson);

    std::string stdinBuf;
    char chunk[1024];
    while (!stopRequested && !engine.shouldStop()) {
        std::vector<pollfd> fds;
        fds.push_back({.fd = STDIN_FILENO, .events = POLLIN, .revents = 0});
        if (serverFd >= 0) {
            fds.push_back({.fd = serverFd, .events = POLLIN, .revents = 0});
        }
        const int ready = poll(fds.data(), fds.size(), 2000);
        bool forceEmit = false;

        if (ready > 0) {
            if (fds[0].revents & POLLIN) {
                const ssize_t got = read(STDIN_FILENO, chunk, sizeof(chunk));
                if (got == 0) {
                    break;
                }
                if (got > 0) {
                    stdinBuf.append(chunk, static_cast<size_t>(got));
                    for (size_t nl = stdinBuf.find('\n'); nl != std::string::npos; nl = stdinBuf.find('\n')) {
                        const std::string line = stdinBuf.substr(0, nl);
                        stdinBuf.erase(0, nl + 1);
                        const std::string event = extractJsonString(line, "event");
                        if (event == "popover") {
                            const bool isOpen = line.find("\"open\":true") != std::string::npos;
                            engine.setPopoverOpen(isOpen, monoSeconds());
                            forceEmit = true;
                        } else if (event == "action" || event == "setting") {
                            const std::string id = extractJsonString(line, "id");
                            const std::string val = extractJsonString(line, "value");
                            engine.handleAction(id, val, epochSeconds(), monoSeconds());
                            forceEmit = true;
                        } else if (event == "click") {
                            engine.handleAction("toggle-session", "", epochSeconds(), monoSeconds());
                            forceEmit = true;
                        }
                    }
                    if (stdinBuf.size() > 8192) {
                        stdinBuf.clear();
                    }
                }
            } else if (fds[0].revents & (POLLHUP | POLLERR | POLLNVAL)) {
                break;
            }

            if (serverFd >= 0 && fds.size() > 1 && (fds[1].revents & POLLIN)) {
                const int client = accept4(serverFd, nullptr, nullptr, SOCK_CLOEXEC);
                if (client >= 0) {
                    pollfd cfd{.fd = client, .events = POLLIN, .revents = 0};
                    std::string cmdLine;
                    if (poll(&cfd, 1, 500) > 0 && (cfd.revents & POLLIN)) {
                        const ssize_t got = read(client, chunk, sizeof(chunk));
                        if (got > 0) {
                            cmdLine.assign(chunk, static_cast<size_t>(got));
                            if (const size_t nl = cmdLine.find('\n'); nl != std::string::npos) {
                                cmdLine.resize(nl);
                            }
                        }
                    }
                    const auto reply =
                        engine.handleCliCommand(splitWords(cmdLine), epochSeconds(), monoSeconds());
                    std::string response = std::to_string(reply.exitCode) + "\n" + reply.json + "\n";
                    [[maybe_unused]] const ssize_t ignored =
                        write(client, response.data(), response.size());
                    close(client);
                    forceEmit = true;
                }
            }
        }

        if (stopRequested || engine.shouldStop()) {
            break;
        }
        engine.tick(epochSeconds(), monoSeconds());
        const std::string nextJson = engine.toPluginJson(epochSeconds(), monoSeconds());
        if (forceEmit || nextJson != lastJson) {
            lastJson = nextJson;
            emit(lastJson);
        }
    }

    if (serverFd >= 0) {
        close(serverFd);
        unlink(sockPath.c_str());
    }
    return EXIT_SUCCESS;
}
