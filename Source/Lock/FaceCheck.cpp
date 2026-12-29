//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Lock/FaceCheck.h"
#include "Lock/Password.h"
#include "Services/ServiceLoop.h"
#include <cerrno>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <security/pam_appl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

namespace dewmorph {

bool canCheckFace(const char *service) {
    std::ifstream rules(std::filesystem::path("/etc/pam.d") / service);
    bool asks = false;
    for (std::string line; !asks && std::getline(rules, line);) {
        asks = !line.starts_with('#') && line.find("libbiopass_pam.so") != std::string::npos;
    }
    std::error_code error;
    const auto faces = std::filesystem::path("/var/lib/biopass/users") / std::to_string(getuid()) / "faces";
    return asks && std::filesystem::directory_iterator(faces, error) != std::filesystem::directory_iterator();
}

FaceAnswer checkFace(const char *folder) {
    std::string message;
    const int result = authenticate(faceService, "", message, folder);
    return result == PAM_SUCCESS    ? FaceAnswer::Known
           : result == PAM_AUTH_ERR ? FaceAnswer::Unknown
                                    : FaceAnswer::Unseen;
}

FaceCheck::FaceCheck(std::function<void(FaceAnswer)> answered)
    : answered_(std::make_shared<std::function<void(FaceAnswer)>>(std::move(answered))) {
    posix_spawnattr_t attributes;
    posix_spawnattr_init(&attributes);
    // What it starts is of its group, and ends with it.
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attributes, 0);
    char program[] = "dewmorph";
    char word[] = "face";
    char *const words[]{program, word, nullptr};
    if (posix_spawn(&process_, "/proc/self/exe", nullptr, &attributes, words, environ) != 0) {
        process_ = 0;
    }
    posix_spawnattr_destroy(&attributes);
    thread_ = std::thread([this, process = process_] {
        siginfo_t ended{};
        // It is still there after this, so that its number is of no other.
        while (process > 0 && waitid(P_PID, static_cast<id_t>(process), &ended, WEXITED | WNOWAIT) < 0 &&
               errno == EINTR) {
        }
        int status = -1;
        {
            const std::scoped_lock lock(lock_);
            process_ = 0;
            if (process > 0) {
                waitpid(process, &status, 0);
            }
        }
        const int code = process > 0 && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
        const FaceAnswer answer = code == static_cast<int>(FaceAnswer::Known)     ? FaceAnswer::Known
                                  : code == static_cast<int>(FaceAnswer::Unknown) ? FaceAnswer::Unknown
                                                                                  : FaceAnswer::Unseen;
        performOnMainThread([answered = std::weak_ptr(answered_), answer] {
            if (const auto known = answered.lock()) {
                (*known)(answer);
            }
        });
    });
}

FaceCheck::~FaceCheck() {
    {
        const std::scoped_lock lock(lock_);
        if (process_ > 0) {
            kill(-process_, SIGKILL);
        }
    }
    thread_.join();
}

} // namespace dewmorph
