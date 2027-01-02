//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <vector>

namespace {

constexpr const char *cliVersion = "1.0.0";

std::string defaultSocketPath() {
    if (const char *runtime = std::getenv("XDG_RUNTIME_DIR"); runtime && *runtime) {
        return (std::filesystem::path(runtime) / "dewmorph-awake.sock").string();
    }
    return "/tmp/dewmorph-awake-" + std::to_string(getuid()) + ".sock";
}

void printHelp() {
    std::cout << "dewmorph-awake status                 Check session and closed-lid status\n"
                 "dewmorph-awake preflight              Verify readyToCloseLid without mutating\n"
                 "dewmorph-awake start <dur> [--lid-open] Start a session if idle\n"
                 "dewmorph-awake ensure <dur>           Start or extend a session to at least <dur>\n"
                 "dewmorph-awake duration <dur>         Reset active timer from now\n"
                 "dewmorph-awake display on|off         Set display sleep prevention\n"
                 "dewmorph-awake config                 Read settings as JSON\n"
                 "dewmorph-awake config set <k> <v>     Update a setting\n"
                 "dewmorph-awake stop                   Stop the shared session\n"
                 "dewmorph-awake schema | version       JSON contract or CLI version\n"
                 "Durations: 30m 1h 2h 4h 8h 12h forever\n"
                 "Settings: closed-mode, display-sleep-prevention, start-on-power,\n"
                 "          hide-when-inactive, use-system-accent (on|off),\n"
                 "          battery-cutoff (5|10|15|20|25|30)\n";
}

void printSchema() {
    std::cout
        << R"({"ok":true,"version":"1.0.0","schemaVersion":1,"backend":"systemd-logind",)"
        << R"("durations":["forever","30m","1h","2h","4h","8h","12h"],)"
        << R"("settings":{"closed-mode":["on","off"],"display-sleep-prevention":["on","off"],)"
        << R"("start-on-power":["on","off"],"hide-when-inactive":["on","off"],)"
        << R"("use-system-accent":["on","off"],"battery-cutoff":["5","10","15","20","25","30"]},)"
        << R"("exitCodes":{"0":"ok","1":"failed or blocked","64":"usage","69":"daemon unreachable"}})"
        << '\n';
}

} // namespace

int main(int argc, char **argv) {
    std::vector<std::string> args;
    bool jsonFlag = false;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--json") {
            jsonFlag = true;
        } else {
            args.emplace_back(arg);
        }
    }

    if (args.empty() || args[0] == "--help" || args[0] == "-h" || args[0] == "help") {
        if (jsonFlag) {
            printSchema();
        } else {
            printHelp();
        }
        return EXIT_SUCCESS;
    }
    if (args[0] == "version" || args[0] == "--version") {
        std::cout << R"({"ok":true,"version":")" << cliVersion << "\"}\n";
        return EXIT_SUCCESS;
    }
    if (args[0] == "schema") {
        printSchema();
        return EXIT_SUCCESS;
    }

    const std::string path = defaultSocketPath();
    const int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        std::cout << R"({"ok":false,"errorCode":"APP_UNREACHABLE","error":"Cannot create socket."})" << '\n';
        return 69;
    }
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    if (path.size() >= sizeof(addr.sun_path)) {
        close(fd);
        return 69;
    }
    std::memcpy(addr.sun_path, path.c_str(), path.size() + 1);
    if (connect(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)) != 0) {
        close(fd);
        std::cout << R"({"ok":false,"errorCode":"APP_UNREACHABLE","error":"Awake plugin is not running in Dewmorph."})"
                  << '\n';
        return 69;
    }

    std::string command;
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) command.push_back(' ');
        command += args[i];
    }
    command.push_back('\n');
    if (write(fd, command.data(), command.size()) < 0) {
        close(fd);
        return 69;
    }

    std::string response;
    char buf[1024];
    for (ssize_t got = 0; (got = read(fd, buf, sizeof(buf))) > 0;) {
        response.append(buf, static_cast<size_t>(got));
    }
    close(fd);

    const size_t nl = response.find('\n');
    if (nl == std::string::npos) {
        std::cout << R"({"ok":false,"errorCode":"REQUEST_FAILED","error":"Invalid response from Awake."})"
                  << '\n';
        return 1;
    }
    const int exitCode = std::atoi(response.substr(0, nl).c_str());
    std::cout << response.substr(nl + 1);
    if (!response.ends_with('\n')) {
        std::cout << '\n';
    }
    return exitCode;
}
