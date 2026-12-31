//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Morphglass/Views/Control/Control.h"
#include "Settings/SettingsPanes.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace morphglass {
class ControlTile;
class ImageView;
class Label;
class ProgressView;
class ShapeView;
class TimelineView;
} // namespace morphglass

namespace dewmorph {

class BatteryIcon;

// The door to a pane: a tile of the Control Center, which says how it is. That of the wallpaper has its
// picture behind.
class PaneTile final : public morphglass::View {
    public:
    static std::shared_ptr<PaneTile> create(const PaneLook &look, std::function<void()> open);

    void update(const SettingsState &state);

    const PaneLook &look() const {
        return look_;
    }

    const std::shared_ptr<morphglass::ControlTile> &tile() const {
        return tile_;
    }

    protected:
    void layoutSubviews() override;

    private:
    explicit PaneTile(const PaneLook &look) : look_(look) {}

    const PaneLook look_;
    std::shared_ptr<morphglass::ControlTile> tile_;
    // Of the wallpaper.
    std::shared_ptr<morphglass::ImageView> picture_;
    std::shared_ptr<morphglass::View> shade_;
};

// At the end of a row that tells what is being done.
class ProgressBar final : public morphglass::View {
    public:
    ProgressBar();

    void setProgress(double progress);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    private:
    std::shared_ptr<morphglass::ProgressView> bar_;
};

// Where each tile goes, from left to right and down, with the later ones in the holes that a wide one leaves.
struct TilePlace {
    size_t column = 0;
    size_t row = 0;
    size_t width = 1;

    bool operator==(const TilePlace &) const = default;
};

std::vector<TilePlace> placeTiles(const std::vector<bool> &areWide, size_t columns);

// Something to choose by its look, with a ring while it is the one chosen, and its name under it if it has.
class ChoiceView final : public morphglass::Control {
    public:
    static std::shared_ptr<ChoiceView> create(const std::string &name, double radius, bool showsName);

    void setPicture(const std::shared_ptr<const morphglass::Image> &picture);

    // In place of a picture.
    void setColor(const morphglass::Color &color);

    // Of a window over the picture, as light or dark as it says.
    void setWindow(morphglass::UserInterfaceStyle style);

    // A light one, and the half of a dark one over it.
    void setBothWindows();

    // Of a button this large, of 1.
    void setButton(double scale);

    protected:
    void layoutSubviews() override;

    void stateDidChange() override;

    private:
    ChoiceView() = default;

    double radius_ = 0;
    std::shared_ptr<morphglass::ImageView> picture_;
    std::shared_ptr<morphglass::View> window_;
    // The dark half of the picture, and its window.
    std::shared_ptr<morphglass::View> night_;
    std::shared_ptr<morphglass::View> nightWindow_;
    std::shared_ptr<morphglass::Label> button_;
    double buttonScale_ = 1;
    std::shared_ptr<morphglass::ShapeView> ring_;
    std::shared_ptr<morphglass::Label> name_;
};

// The choices of a row, in as many rows as they need.
class ChoiceGrid final : public morphglass::View {
    public:
    struct Layout {
        // They grow in width to fill the row, if they are not of one size.
        lightmorph::Size least;
        double gap = 0;
        bool grows = false;
    };

    static std::shared_ptr<ChoiceGrid> create(const Layout &layout, std::function<void(size_t index)> choose);

    void setChoices(const std::vector<std::shared_ptr<ChoiceView>> &choices);

    const std::vector<std::shared_ptr<ChoiceView>> &choices() const {
        return choices_;
    }

    void setChosen(std::optional<size_t> index);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    ChoiceGrid() = default;

    struct Cells {
        size_t columns = 1;
        lightmorph::Size size;
    };

    Cells cells(double width) const;

    Layout layout_{};
    std::function<void(size_t)> choose_;
    std::vector<std::shared_ptr<ChoiceView>> choices_;
};

// The screen, small, with what is being set on it.
class ScreenPreview final : public morphglass::View {
    public:
    enum class Shows : uint8_t { Desktop, Notification, Lock };

    static std::shared_ptr<ScreenPreview> create(Shows shows);

    void update(const SettingsState &state);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    explicit ScreenPreview(Shows shows) : shows_(shows) {}

    const Shows shows_;
    std::shared_ptr<morphglass::View> screen_;
    std::shared_ptr<morphglass::ImageView> picture_;
    std::shared_ptr<morphglass::View> warmth_;
    std::shared_ptr<morphglass::View> darkness_;
    std::shared_ptr<morphglass::Label> time_;
    std::shared_ptr<morphglass::TimelineView> clock_;
    std::shared_ptr<morphglass::Label> date_;
    std::vector<std::shared_ptr<morphglass::ImageView>> icons_;
    std::shared_ptr<BatteryIcon> battery_;
    std::shared_ptr<morphglass::Label> application_;
    std::shared_ptr<morphglass::View> banner_;
    Appearance appearance_{};
    morphglass::CalendarLocale dates_{};
};

} // namespace dewmorph
