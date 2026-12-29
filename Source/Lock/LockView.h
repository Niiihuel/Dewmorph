//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Battery/BatteryService.h"
#include "Lock/FaceCheck.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Network/NetworkService.h"
#include "Wallpaper/WallpaperView.h"
#include "Status/StatusIcons.h"
#include <functional>

namespace morphglass {
class ActivityIndicatorView;
class FaceScanView;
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
        // What plays it, for one that moves.
        WallpaperView::Opener player{};
        // Of the user. Null for a symbol.
        std::shared_ptr<const morphglass::Image> face;
        std::string name{};
    };

    using Handler = std::function<void(const std::string &password)>;

    // `entered` gets what is to be checked. Nothing else is taken until refuse(). It is not seen until
    // arrive().
    static std::shared_ptr<LockView> create(const Look &look, Handler entered);

    // What the screen showed, for this to come over it. Black otherwise.
    void setDesktop(const std::shared_ptr<const morphglass::Image> &desktop);

    // As the Mac's, it draws back to its place as it appears. The desktop is not kept after. `then` is
    // called at the end.
    void arrive(std::function<void()> then);

    // The other way around, over what is behind the window.
    void leave(std::function<void()> then);

    // Fades all to black, or back. `then` is not called when it is asked for the other before the end.
    void setDark(bool isDark, std::function<void()> then = {});

    void setBattery(const BatteryState &state);

    void setNetwork(const NetworkState &state);

    // It was not the password. `message` is what the system says of it, if anything.
    void refuse(const std::string &message);

    // For who can be known by the face. `look` is called with true to look for it: when the user is back, or
    // presses something, and with false when it is dark again.
    void setFaceHandler(std::function<void(bool)> look);

    // What came of it. `then` is called after the check mark, when it is the user.
    void showFace(FaceAnswer answer, std::function<void()> then);

    // The island, or null without a face.
    const std::shared_ptr<morphglass::FaceScanView> &faceScan() const {
        return scan_;
    }

    bool isLooking() const {
        return isLooking_;
    }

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

    void setAway(bool isAway);

    // Once for each time that the user comes, unless it is `asked`.
    void lookForFace(bool asked);

    void setIslandOpen(bool isOpen);

    void setAsking(bool isAsking);

    void enter();

    void setChecking(bool isChecking);

    void press(const morphglass::KeyEvent &event);

    void tapped(morphglass::TapGestureRecognizer &gesture);

    Handler entered_;
    bool isAsking_ = false;
    std::function<void(bool)> look_;
    bool hasArrived_ = false;
    bool isLooking_ = false;
    bool hasLooked_ = false;
    int refusals_ = 0;
    // Black, where the header has its island, with the face in it.
    std::shared_ptr<morphglass::View> island_;
    std::shared_ptr<morphglass::FaceScanView> scan_;
    std::shared_ptr<morphglass::ImageView> desktop_;
    // All of the lock screen, over the desktop.
    std::shared_ptr<morphglass::View> scenery_;
    std::shared_ptr<morphglass::View> dark_;
    std::shared_ptr<morphglass::View> wallpaper_;
    // The same, or null for colors.
    std::shared_ptr<WallpaperView> picture_;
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
