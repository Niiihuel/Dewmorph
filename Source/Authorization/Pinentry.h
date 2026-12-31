//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Authorization/AuthorizationService.h"
#include "Bar/Overlay.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Images/Image.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace dewmorph {

class AuthorizationView;

// What gpg wants the user to be asked: a password, or yes or no.
struct PinQuestion {
    AuthorizationRequest request;
    // What was wrong with the one before.
    std::string error{};
    // How good a new password is, which gpg says.
    bool isRated = false;
    // After these it is no longer waited for. 0 is never.
    unsigned seconds = 0;
};

// The side of pinentry in what gpg-agent and others talk with it, a line at a time.
class PinDialogue final {
    public:
    // What is answered to a line, or nothing when it is the user who does, to `question`.
    std::optional<std::string> hear(std::string_view line);

    // What is to be asked. It is only there once.
    PinQuestion takeQuestion();

    bool isOver() const {
        return isOver_;
    }

    private:
    std::string set(std::string_view option);

    PinQuestion question_{.request = {.title = "", .prompt = ""}};
    std::string prompt_;
    bool isOver_ = false;
};

// What is told of what the user did: their password, which is empty for a question, or nothing when they
// left it.
std::string pinAnswer(const PinQuestion &question, const std::optional<std::string> &password);

// Asks it over all of its view, once that has its size.
class PinController final : public morphglass::ViewController {
    public:
    struct Handlers {
        std::function<void(std::optional<std::string> password)> answer;
        // From -100 to 100, which is good.
        std::function<int(const std::string &password)> rate;
    };

    // `picture` is what the screen shows, for the glass, or null.
    PinController(PinQuestion question, std::shared_ptr<const morphglass::Image> picture, Handlers handlers);

    const std::shared_ptr<AuthorizationView> &asking() const {
        return asking_;
    }

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    private:
    void end(std::optional<std::string> password);

    const PinQuestion question_;
    std::shared_ptr<const morphglass::Image> picture_;
    Handlers handlers_;
    std::shared_ptr<AuthorizationView> asking_;
    bool hasEnded_ = false;
};

// Whether the compositor has where to ask, which that of GNOME does not.
bool canAskForPins();

// Does it, in the place of pinentry, for what is at the other end of the input and the output.
int runPinentry();

} // namespace dewmorph
