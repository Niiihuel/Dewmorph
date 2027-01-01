//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Media/ItemPlayer.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>

namespace morphglass {
class Button;
class ImageView;
class Label;
} // namespace morphglass

namespace dewmorph {

class SliderRow;

// What the menus of the header have that is not a row, with the places that a Mac gives it. A slider is under
// the name of what it changes.
class SliderContent : public morphglass::View {
    public:
    static std::shared_ptr<SliderContent> create(std::shared_ptr<SliderRow> slider);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    std::shared_ptr<SliderRow> slider_;
};

// The light of the screen, over what changes its colors.
class DisplayContent final : public SliderContent {
    public:
    static std::shared_ptr<DisplayContent> create(
        std::shared_ptr<SliderRow> slider,
        std::function<void(bool)> setDark,
        std::function<void(bool)> setNightShift
    );

    // Nothing for what the computer does not have.
    void setDark(std::optional<bool> isOn);

    void setNightShift(std::optional<bool> isOn);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    struct Toggle {
        std::shared_ptr<morphglass::Button> button;
        std::shared_ptr<morphglass::View> disc;
        std::shared_ptr<morphglass::ImageView> symbol;
        std::shared_ptr<morphglass::Label> title;
        std::shared_ptr<morphglass::Label> state;
        std::shared_ptr<bool> isOn;
    };

    Toggle makeToggle(const char *title, const char *symbol, std::function<void(bool)> changed);

    static void set(const Toggle &toggle, std::optional<bool> isOn);

    Toggle dark_;
    Toggle night_;
};

// What plays, in one line.
class MediaContent final : public morphglass::View {
    public:
    static std::shared_ptr<MediaContent> create(std::shared_ptr<const MediaActions> actions);

    void setItem(const std::optional<MediaItem> &item);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    std::shared_ptr<const MediaActions> actions_;
    std::optional<MediaItem> item_;
    std::shared_ptr<morphglass::ImageView> picture_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> artist_;
    std::shared_ptr<morphglass::Button> play_;
    std::shared_ptr<morphglass::Button> next_;
};

} // namespace dewmorph
