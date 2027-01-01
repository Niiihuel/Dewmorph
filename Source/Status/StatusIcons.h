//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Battery/BatteryService.h"
#include "Morphglass/Views/View/View.h"
#include <optional>

namespace morphglass {
class Canvas;
class ImageView;
class Label;
} // namespace morphglass

namespace dewmorph {

// The arcs of Wi-Fi in the tint of where it is, of which the ones that the signal does not reach are dim.
class WiFiIcon final : public morphglass::View {
    public:
    static std::shared_ptr<WiFiIcon> create(double pointSize);

    // From 0, with no network, to 3.
    void setStrength(int strength);

    int strength() const {
        return strength_;
    }

    void setOn(bool on);

    bool isOn() const {
        return isOn_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    private:
    WiFiIcon() = default;

    double pointSize_ = 0;
    int strength_ = 3;
    bool isOn_ = true;
    std::shared_ptr<morphglass::ImageView> all_;
    std::shared_ptr<morphglass::View> reach_;
    std::shared_ptr<morphglass::ImageView> reached_;
};

// Of what stands on the wallpaper: white, or black where the wallpaper is light, which the style of where it
// is tells.
morphglass::Color inkColor();

// What the charge of a battery is painted with, wherever it is drawn. Green while it charges or is full, and
// of the ink while the power is there and it is on hold.
morphglass::Color batteryColor(const BatteryState &state);

// A battery that is filled up to its level, as in iOS 27: one solid piece without an outline, of which what
// is left to charge is dimmed. A bolt, cut out of it, says that the power is there, and nothing else does.
class BatteryIcon final : public morphglass::View {
    public:
    static constexpr lightmorph::Size size{26, 13};

    static std::shared_ptr<BatteryIcon> create();

    void setState(const BatteryState &state);

    // In numbers too, before it.
    void setShowsLevel(bool shows);

    lightmorph::Size sizeThatFits(lightmorph::Size) const override;

    protected:
    void layoutSubviews() override;

    private:
    BatteryIcon() = default;

    std::shared_ptr<morphglass::Label> level_;
    std::shared_ptr<morphglass::Canvas> battery_;
    BatteryState state_;
};

// A bell, or a moon while it does not ring, with a dot while there is something to see.
class BellIcon final : public morphglass::View {
    public:
    static std::shared_ptr<BellIcon> create(double pointSize);

    void setMarked(bool isMarked);

    void setQuiet(bool isQuiet);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    private:
    BellIcon() = default;

    double pointSize_ = 0;
    std::shared_ptr<morphglass::ImageView> bell_;
    std::shared_ptr<morphglass::View> dot_;
};

// The switches of the Control Center, and at their right a dot while there is something to know there.
class ControlsIcon final : public morphglass::View {
    public:
    static std::shared_ptr<ControlsIcon> create(double pointSize);

    void setDot(std::optional<morphglass::Color> color);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    private:
    ControlsIcon() = default;

    std::shared_ptr<morphglass::ImageView> switches_;
    std::shared_ptr<morphglass::View> dot_;
};

// What ends a video of the screen: a square in a ring.
std::shared_ptr<morphglass::View> makeStopIcon(double side);

// The logo of Hyprland, for when it is the compositor. It is a trademark of Hyprland Development, whose
// policy asks for its official artwork, as it is but for its color: https://hypr.land/trademark-usage.
std::shared_ptr<morphglass::View> makeHyprlandLogo(double height);

} // namespace dewmorph
