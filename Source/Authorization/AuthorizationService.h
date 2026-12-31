//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Language/Language.h"
#include "Services/ServiceLoop.h"
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace dewmorph {

// A program that wants to do what only an administrator can, or another one that needs a password.
struct AuthorizationRequest {
    // Its own while Dewmorph runs.
    uint32_t number = 0;
    // What it wants, as polkit tells it.
    std::string message;
    // Whose password it takes.
    std::string user;
    // The camera looks for their face meanwhile.
    bool looksForFace = false;
    // Of what is not from polkit.
    std::string title = tr("Administrator Password");
    // What the field says, or nothing for a question of yes or no.
    std::string prompt = tr("Password");
    // What a second one says, for a new password.
    std::string again{};
    std::string different = tr("They are not the same");
    std::string accept = "OK";
    // Nothing for there to be only the other button.
    std::string refuse = tr("Cancel");
    bool takesEmpty = false;
    std::string symbol = "lock.fill";
};

// The agent of polkit for this session, on a thread of its own: the system asks it for the password, and it
// is polkit's own helper that checks it. When another program is the agent, it waits for it to end. shortcut:
// it only answers for a password or a face; show the text of the prompt too if a second factor or a finger is
// ever set up.
class AuthorizationService final {
    public:
    // Called on the main thread.
    struct Handlers {
        // The one to ask the user about, or nothing once that is over. The others wait for it.
        std::function<void(const std::optional<AuthorizationRequest> &)> asked;
        // It was not the password, with what the system has to say of it.
        std::function<void(const std::string &message)> refused;
        // Whether it was their face, once that is known. It comes before the end of what it was for.
        std::function<void(bool isKnown)> faced{};
    };

    explicit AuthorizationService(Handlers handlers);

    ~AuthorizationService();

    AuthorizationService(const AuthorizationService &) = delete;

    AuthorizationService &operator=(const AuthorizationService &) = delete;

    void answer(uint32_t number, std::string password);

    void cancel(uint32_t number);

    private:
    struct Agent;
    struct Asking;

    // Tries again while it is not possible.
    void enroll();

    void close();

    void add(std::unique_ptr<Asking> asking);

    void check(uint32_t number, std::string password);

    // With the one that the user sees now, for which the camera may look.
    void begin();

    void tellFace(bool isKnown) const;

    void end(uint32_t number, bool isGranted);

    void tell() const;

    const std::shared_ptr<Handlers> handlers_;
    // Of the thread.
    Agent *agent_ = nullptr;
    void *enrollment_ = nullptr;
    bool isTold_ = false;
    uint32_t lastNumber_ = 0;
    // The first one is the one that the user sees.
    std::deque<std::unique_ptr<Asking>> askings_;
    ServiceLoop loop_;
};

} // namespace dewmorph
