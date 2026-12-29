//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Battery/BatteryService.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Network/NetworkService.h"
#include "Status/StatusIcons.h"
#include <functional>

namespace morphglass {
class ActivityIndicatorView;
class ImageView;
class KeyframeAnimator;
class Label;
class TapGestureRecognizer;
class TextField;
class TimelineView;
} // namespace morphglass

namespace dewmorph {

// The lock screen of macOS 26: the date and the time on glass over the wallpaper, and at the foot the user,
// whose password is asked for once a key or the mouse is pressed.
class LockView final : public morphglass::View {
    public:
    struct Look {
        // Null for colors of its own.
        std::shared_ptr<const morphglass::Image> wallpaper;
        // Of the user. Null for a symbol.
        std::shared_ptr<const morphglass::Image> face;
        std::string name{};
    };

    using Handler = std::function<void(const std::string &password)>;

    // `entered` gets what is to be checked. Nothing else is taken until refuse().
    static std::shared_ptr<LockView> create(const Look &look, Handler entered);

    void setBattery(const BatteryState &state);

    void setNetwork(const NetworkState &state);

    // It was not the password. `message` is what the system says of it, if anything.
    void refuse(const std::string &message);

    // Whether the field is there, and not only the user.
    bool isAsking() const {
        return isAsking_;
    }

    const std::shared_ptr<morphglass::TextField> &field() const {
        return field_;
    }

    const std::shared_ptr<morphglass::Label> &message() const {
        return message_;
    }

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    private:
    class Field;

    LockView() = default;

    void build(const Look &look);

    void setAsking(bool isAsking);

    void enter();

    void setChecking(bool isChecking);

    void press(const morphglass::KeyEvent &event);

    void tapped(morphglass::TapGestureRecognizer &gesture);

    Handler entered_;
    bool isAsking_ = false;
    std::shared_ptr<morphglass::View> wallpaper_;
    std::shared_ptr<morphglass::TimelineView> clock_;
    std::shared_ptr<morphglass::Label> date_;
    // The glass, which is cut by the time.
    std::shared_ptr<morphglass::VisualEffectView> glass_;
    std::shared_ptr<morphglass::Label> time_;
    std::shared_ptr<morphglass::ImageView> face_;
    std::shared_ptr<morphglass::Label> name_;
    // What is there instead of the field.
    std::shared_ptr<morphglass::Label> hint_;
    std::shared_ptr<morphglass::VisualEffectView> panel_;
    std::shared_ptr<morphglass::TextField> field_;
    std::shared_ptr<morphglass::ActivityIndicatorView> activity_;
    std::shared_ptr<morphglass::KeyframeAnimator> shake_;
    std::shared_ptr<morphglass::Label> message_;
    std::shared_ptr<morphglass::Label> charge_;
    std::shared_ptr<BatteryIcon> battery_;
    std::shared_ptr<WiFiIcon> wifi_;
};

} // namespace dewmorph
