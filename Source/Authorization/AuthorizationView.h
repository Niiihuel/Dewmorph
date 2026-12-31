//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Authorization/AuthorizationService.h"
#include "Bar/Overlay.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"

namespace morphglass {
class ActivityIndicatorView;
class Button;
class FaceScanView;
class KeyframeAnimator;
class Label;
class ProgressView;
class TextField;
} // namespace morphglass

namespace dewmorph {

// Asks for the password of an administrator, as large as the dialogs of a Mac. The kit's own goes away with
// any of its buttons, and this one stays until the password is right. It covers the screen, and nothing
// beside it closes it.
class AuthorizationView final : public Overlay {
    public:
    struct Handlers {
        std::function<void(const std::string &password)> answer;
        std::function<void()> cancel;
        // How good a new password is, from -100 to 100, for a bar under it.
        std::function<int(const std::string &password)> rate{};
    };

    // `picture` is what the screen shows, for the glass, or null. It goes behind all that `root` has.
    static std::shared_ptr<AuthorizationView> create(
        const std::shared_ptr<const morphglass::Image> &picture,
        const std::shared_ptr<morphglass::View> &root,
        const AuthorizationRequest &request,
        Handlers handlers
    );

    ~AuthorizationView() override;

    // What came of looking for the face.
    void showFace(bool isKnown);

    // Calls it at once, or after the check mark of the face.
    void whenShown(std::function<void()> then);

    // Shakes, for another try.
    void refuse(const std::string &message);

    void enter(lightmorph::Size room) override;

    void leave(std::function<void()> completion) override;

    void cancel() override;

    const std::shared_ptr<morphglass::VisualEffectView> &panel() const {
        return panel_;
    }

    // Null in a question.
    const std::shared_ptr<morphglass::TextField> &field() const {
        return field_;
    }

    // Where it is typed again, or null.
    const std::shared_ptr<morphglass::TextField> &secondField() const {
        return again_;
    }

    const std::shared_ptr<morphglass::FaceScanView> &faceScan() const {
        return scan_;
    }

    const std::shared_ptr<morphglass::Label> &message() const {
        return message_;
    }

    // It has nothing to send without a password.
    const std::shared_ptr<morphglass::Button> &button() const {
        return allow_;
    }

    private:
    AuthorizationView() = default;

    void answer();

    void setChecking(bool isChecking);

    // Shakes, with what is wrong if it is known, for `field` to be typed again.
    void retry(const std::shared_ptr<morphglass::TextField> &field, const std::string &message);

    void showRating();

    void place();

    Handlers handlers_;
    // What is behind the glass, or null without it.
    std::shared_ptr<morphglass::View> source_;
    std::shared_ptr<morphglass::VisualEffectView> panel_;
    std::shared_ptr<morphglass::View> icon_;
    // The same, or null when nothing looks for a face.
    std::shared_ptr<morphglass::FaceScanView> scan_;
    // The check mark is being drawn.
    bool isMarking_ = false;
    std::function<void()> then_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> message_;
    std::shared_ptr<morphglass::Label> user_;
    std::shared_ptr<morphglass::TextField> field_;
    std::shared_ptr<morphglass::TextField> again_;
    std::string different_;
    bool takesEmpty_ = false;
    std::shared_ptr<morphglass::ProgressView> rating_;
    std::shared_ptr<morphglass::ActivityIndicatorView> activity_;
    std::shared_ptr<morphglass::Button> cancel_;
    std::shared_ptr<morphglass::Button> allow_;
    std::shared_ptr<morphglass::KeyframeAnimator> shake_;
};

} // namespace dewmorph
