//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Lock/SignIn.h"
#include "Language/Language.h"
#include "Services/Json.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace dewmorph {
namespace {

// More than any answer of it has.
constexpr uint32_t longestAnswer = 1 << 16;

class Greetd final {
    public:
    Greetd() : socket_(::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0)) {
        sockaddr_un address{.sun_family = AF_UNIX, .sun_path = {}};
        const char *path = std::getenv("GREETD_SOCK");
        if (path && std::strlen(path) < sizeof(address.sun_path)) {
            std::strcpy(address.sun_path, path);
            isOpen_ = connect(socket_, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0;
        }
    }

    ~Greetd() {
        ::close(socket_);
    }

    Greetd(const Greetd &) = delete;

    Greetd &operator=(const Greetd &) = delete;

    // Null when it does not answer.
    Json ask(const std::string &request) {
        auto size = static_cast<uint32_t>(request.size());
        std::string message(reinterpret_cast<const char *>(&size), sizeof(size));
        message += request;
        isOpen_ = isOpen_ && send(socket_, message.data(), message.size(), MSG_NOSIGNAL) ==
                                 static_cast<ssize_t>(message.size());
        if (!read(&size, sizeof(size)) || size > longestAnswer) {
            return nullptr;
        }
        std::string answer(size, '\0');
        return read(answer.data(), size) ? Json(wp_spa_json_new_from_stringn(answer.data(), size)) : nullptr;
    }

    private:
    bool read(void *data, size_t size) {
        isOpen_ = isOpen_ && recv(socket_, data, size, MSG_WAITALL) == static_cast<ssize_t>(size);
        return isOpen_;
    }

    int socket_;
    bool isOpen_ = false;
};

} // namespace

PasswordAnswer
signIn(const std::string &user, const std::string &password, const std::vector<std::string> &command) {
    Greetd greetd;
    std::string message;
    Json answer = greetd.ask(R"({"type":"create_session","username":)" + quoted(user) + "}");
    while (text(member(answer, "type")) == "auth_message") {
        const std::string kind = text(member(answer, "auth_message_type"));
        std::string response;
        if (kind == "secret") {
            // shortcut: the password for all that is secret; ask for each when a second factor is used.
            response = R"(,"response":)" + quoted(password);
        } else if (kind != "visible") {
            message = text(member(answer, "auth_message"));
        }
        answer = greetd.ask(R"({"type":"post_auth_message_response")" + response + "}");
    }
    if (text(member(answer, "type")) == "success") {
        std::string words;
        for (const std::string &word : command) {
            words += (words.empty() ? "" : ",") + quoted(word);
        }
        answer = greetd.ask(
            R"({"type":"start_session","env":["XDG_SESSION_TYPE=wayland"],"cmd":[)" + words + "]}"
        );
        if (text(member(answer, "type")) == "success") {
            return {.isRight = true};
        }
    }
    if (!answer) {
        return {.message = tr("The login service does not answer")};
    }
    // That the password is wrong is seen without the words of greetd for it.
    if (message.empty() && text(member(answer, "error_type")) != "auth_error") {
        message = text(member(answer, "description"));
    }
    greetd.ask(R"({"type":"cancel_session"})");
    return {.message = message};
}

} // namespace dewmorph
