//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Morphglass/Views/Control/Control.h"
#include "Settings/SettingsPanes.h"
#include "Windows/SidebarList.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace morphglass {
class Button;
class GradientView;
class ImageView;
class Label;
class ProgressView;
class ScrollView;
class ShapeView;
class TextField;
} // namespace morphglass

namespace dewmorph {

class SliderRow;

// The panes at the side of the window, under the field that looks for what is in them.
class PaneList final : public morphglass::View {
    public:
    struct Row {
        std::string title;
        Pane pane;
        // Of one that was found in the pane, which is under it.
        std::string id{};
        bool isHit = false;
        // After a gap.
        bool startsGroup = false;
        bool isSelected = false;
        // Of the updates, which are over all the others: how many there are.
        size_t count = 0;

        bool operator==(const Row &) const = default;
    };

    static constexpr double usualWidth = 232;

    static std::shared_ptr<PaneList>
    create(std::function<void(const Row &row)> open, std::function<void()> search);

    void setRows(std::vector<Row> rows);

    const std::vector<Row> &rows() const {
        return rows_;
    }

    // Of the first row of the pane, or null.
    std::shared_ptr<morphglass::View> row(Pane pane) const;

    const std::shared_ptr<morphglass::TextField> &field() const {
        return field_;
    }

    std::shared_ptr<morphglass::ScrollView> scroll() const;

    protected:
    void layoutSubviews() override;

    private:
    PaneList() = default;

    std::function<void(const Row &)> open_;
    std::shared_ptr<morphglass::View> capsule_;
    std::shared_ptr<morphglass::TextField> field_;
    std::shared_ptr<SidebarList> panes_;
    std::vector<Row> rows_;
};

// The card over the rows of a pane: its icon, its name and what it is for.
class PaneHeader final : public morphglass::View {
    public:
    static std::shared_ptr<PaneHeader> create(const PaneLook &look, const std::string &text);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    PaneHeader() = default;

    std::shared_ptr<morphglass::View> icon_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> text_;
};

// A row whose name is at the top of it, beside something tall.
class TallRow final : public morphglass::View {
    public:
    static std::shared_ptr<TallRow>
    create(const std::string &title, const std::shared_ptr<morphglass::View> &view);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    TallRow() = default;

    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::View> view_;
};

// How tinted the glass is, as a Mac asks for it: some of it over pictures that are scrolled, and the slider.
class GlassChoice final : public morphglass::View {
    public:
    static std::shared_ptr<GlassChoice> create(std::function<void(double tint)> changed);

    void update(const SettingsState &state);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    GlassChoice() = default;

    std::shared_ptr<morphglass::ScrollView> pictures_;
    std::vector<std::shared_ptr<const morphglass::Image>> shown_;
    std::shared_ptr<SliderRow> slider_;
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

// Something to choose by its look, with a ring while it is the one chosen, and its name under it if it has.
class ChoiceView final : public morphglass::Control {
    public:
    static std::shared_ptr<ChoiceView> create(const std::string &name, double radius, bool showsName);

    void setPicture(const std::shared_ptr<const morphglass::Image> &picture);

    // Its name is only there while it is the one chosen, and may be wider than it.
    void setNamesOnlyChosen();

    // In place of a picture.
    void setColor(const morphglass::Color &color);

    // Of a menu and a window over the picture, as light or dark as it says.
    void setWindow(morphglass::UserInterfaceStyle style);

    // The light ones, and half of the dark ones over them.
    void setBothWindows();

    // Of a button this large, of 1.
    void setButton(double scale);

    // A gray ring, as that of the wallpapers.
    void setQuiet();

    protected:
    void layoutSubviews() override;

    void stateDidChange() override;

    private:
    ChoiceView() = default;

    double radius_ = 0;
    bool namesOnlyChosen_ = false;
    bool isQuiet_ = false;
    std::shared_ptr<morphglass::ImageView> picture_;
    std::shared_ptr<morphglass::View> window_;
    // The dark half of the picture.
    std::shared_ptr<morphglass::View> night_;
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
        // It is only as large as they are, for the end of a row.
        bool isTight = false;
        // Around all of them.
        double margin = 8;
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

// Two sliders in a row, each with its name over it and what its ends are under it.
class SliderPair final : public morphglass::View {
    public:
    struct Half {
        const char *title;
        // And at which part of it each is.
        std::vector<std::pair<const char *, double>> names;
        std::vector<double> marks;
        bool stopsAtMarks = false;
        std::function<void(double value)> changed;
    };

    // That of the Dock is a little lower than that of the keys, with the second longer.
    static std::shared_ptr<SliderPair> create(Half first, Half second, bool isLow = false);

    void setValues(double first, double second);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    struct Column {
        std::shared_ptr<morphglass::Label> title;
        std::shared_ptr<SliderRow> slider;
        std::vector<std::pair<std::shared_ptr<morphglass::Label>, double>> names;
    };

    SliderPair() = default;

    std::vector<Column> columns_;
    bool isLow_ = false;
};

// A list to choose one of, with a second column or not.
class PickList final : public morphglass::View {
    public:
    struct Row {
        std::string title;
        std::string kind{};

        bool operator==(const Row &) const = default;
    };

    // With these names over the columns it goes from edge to edge, as a table.
    static std::shared_ptr<PickList>
    create(std::optional<Row> head, std::function<void(size_t index)> choose);

    void setRows(std::vector<Row> rows, std::optional<size_t> chosen);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    class RowView;

    PickList() = default;

    std::function<void(size_t)> choose_;
    std::shared_ptr<RowView> head_;
    std::vector<Row> rows_;
    std::optional<size_t> chosen_;
    std::vector<std::shared_ptr<RowView>> views_;
};

// The screen of this computer, drawn, with the picture of the desktop in it.
class ComputerView final : public morphglass::View {
    public:
    static std::shared_ptr<ComputerView> create();

    void update(const SettingsState &state);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    ComputerView() = default;

    bool isLaptop_ = false;
    std::shared_ptr<morphglass::ShapeView> shadow_;
    std::shared_ptr<morphglass::ShapeView> foot_;
    std::shared_ptr<morphglass::ShapeView> base_;
    // Its light from above.
    std::shared_ptr<morphglass::ShapeView> turn_;
    // Where a finger opens it.
    std::shared_ptr<morphglass::ShapeView> notch_;
    std::shared_ptr<morphglass::ShapeView> frame_;
    std::shared_ptr<morphglass::ImageView> picture_;
    std::shared_ptr<morphglass::GradientView> shine_;
};

// What a pane has over its rows, which stays while they are scrolled.
class PaneTop : public morphglass::View {
    public:
    virtual void update(const SettingsState &state) = 0;
};

// The screen and its name.
class ScreenTop final : public PaneTop {
    public:
    static std::shared_ptr<ScreenTop> create();

    void update(const SettingsState &state) override;

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    ScreenTop() = default;

    std::shared_ptr<ComputerView> computer_;
    std::shared_ptr<morphglass::Label> name_;
};

// The picture of the desktop, what it is called and where it is.
class WallpaperTop final : public PaneTop {
    public:
    static std::shared_ptr<WallpaperTop> create(std::function<void()> openFolder);

    void update(const SettingsState &state) override;

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    WallpaperTop() = default;

    std::shared_ptr<morphglass::ImageView> picture_;
    std::shared_ptr<morphglass::View> card_;
    std::shared_ptr<morphglass::View> cardLine_;
    std::shared_ptr<morphglass::Label> name_;
    std::shared_ptr<morphglass::Label> kind_;
    std::shared_ptr<morphglass::Label> folder_;
    std::shared_ptr<morphglass::Label> path_;
    std::shared_ptr<morphglass::Button> button_;
    std::shared_ptr<morphglass::View> line_;
};

// What the controls are, with a small drawing of them, and the button that edits them.
class ControlsCard final : public morphglass::View {
    public:
    static std::shared_ptr<ControlsCard> create(std::function<void()> edit);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    ControlsCard() = default;

    std::shared_ptr<morphglass::View> drawing_;
    std::shared_ptr<morphglass::Label> text_;
    std::shared_ptr<morphglass::Button> button_;
};

// The computer and its name, over what it has.
class ComputerHeader final : public morphglass::View {
    public:
    static std::shared_ptr<ComputerHeader> create();

    void update(const SettingsState &state);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    ComputerHeader() = default;

    std::shared_ptr<ComputerView> computer_;
    std::shared_ptr<morphglass::Label> name_;
};

} // namespace dewmorph
