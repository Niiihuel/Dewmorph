//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Lock/Password.h"
#include "Language/Language.h"
#include <cstdlib>
#include <cstring>
#include <pwd.h>
#include <security/pam_appl.h>
#include <unistd.h>

namespace dewmorph {
namespace {

// The rules to log in at a console, which every system has: a file of our own would need to be installed.
constexpr const char *service = "login";

struct Conversation {
    const std::string &password;
    std::string &message;
};

int answer(int count, const pam_message **messages, pam_response **responses, void *data) {
    auto &conversation = *static_cast<Conversation *>(data);
    if (count <= 0 || count > PAM_MAX_NUM_MSG) {
        return PAM_CONV_ERR;
    }
    // PAM frees them.
    auto *answers =
        static_cast<pam_response *>(std::calloc(static_cast<size_t>(count), sizeof(pam_response)));
    if (!answers) {
        return PAM_BUF_ERR;
    }
    for (int index = 0; index < count; ++index) {
        const pam_message &message = *messages[index];
        if (message.msg_style == PAM_PROMPT_ECHO_OFF) {
            // shortcut: the password for all that is secret; ask for each when a second factor is used.
            answers[index].resp = strdup(conversation.password.c_str());
        } else if (message.msg_style == PAM_ERROR_MSG || message.msg_style == PAM_TEXT_INFO) {
            conversation.message = message.msg ? message.msg : "";
        }
    }
    *responses = answers;
    return PAM_SUCCESS;
}

} // namespace

int authenticate(const char *service, const std::string &password, std::string &message, const char *folder) {
    const passwd *user = getpwuid(getuid());
    if (!user) {
        message = tr("The system does not know the user");
        return PAM_USER_UNKNOWN;
    }
    Conversation conversation{password, message};
    const pam_conv talk{.conv = answer, .appdata_ptr = &conversation};
    pam_handle_t *handle = nullptr;
    int result = pam_start_confdir(service, user->pw_name, &talk, folder, &handle);
    if (result == PAM_SUCCESS) {
        result = pam_authenticate(handle, 0);
    }
    pam_end(handle, result);
    return result;
}

PasswordAnswer checkPassword(const std::string &password, const char *folder) {
    PasswordAnswer answer;
    answer.isRight = authenticate(service, password, answer.message, folder) == PAM_SUCCESS;
    return answer;
}

} // namespace dewmorph
