//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Interactions/DragSession/DragSession.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/View/View.h"
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class BarButtonItem;
class ImageView;
class Label;
class ProgressView;
class ScrollView;
class SplitViewController;
class ViewController;
class VisualEffectView;
} // namespace morphglass

namespace dewmorph {

// Those that a Mac has, which are only names for whom does not know them.
inline constexpr std::array fileTags{"Red", "Orange", "Yellow", "Green", "Blue", "Purple", "Gray"};

morphglass::Color tagColor(const std::string &tag);

std::shared_ptr<morphglass::ImageView>
makeSymbol(const std::string &name, double size, const morphglass::Color &color);

std::string fileSizeText(uint64_t size);

std::string fileCountText(size_t count);

// One at the side of the window: a folder, or a disk.
struct PlaceRow {
    std::string title;
    std::string symbol;
    // Over the first one of its part.
    std::string header;
    // It is one, whose color its dot has.
    std::string tag;
    // At its end, paler.
    std::string detail;
    // Those of the user have the accent.
    bool isTinted = true;
    bool isSelected = false;
    // It is a disk that can be taken away, or is about to be.
    bool canEject = false;
    bool isEjecting = false;

    bool operator==(const PlaceRow &) const = default;
};

class PlacesView final : public morphglass::View {
    public:
    struct Handlers {
        std::function<void(size_t row)> open;
        std::function<void(size_t row)> eject;
        // What would happen to what is dragged there, and to do it.
        std::function<morphglass::DropOperation(size_t row, const morphglass::DragSession &session)> propose;
        std::function<void(size_t row, const morphglass::DragSession &session)> drop;
    };

    static std::shared_ptr<PlacesView> create(Handlers handlers);

    void setRows(std::vector<PlaceRow> rows);

    // Of one that stays as it is.
    void setDetail(size_t row, const std::string &detail);

    const std::vector<PlaceRow> &rows() const {
        return rows_;
    }

    std::shared_ptr<morphglass::Control> row(size_t index) const;

    const std::shared_ptr<morphglass::ScrollView> &scroll() const {
        return scroll_;
    }

    protected:
    void layoutSubviews() override;

    void safeAreaInsetsDidChange() override;

    private:
    class Dropping;
    class Row;

    PlacesView() = default;

    // The one that something is dragged over.
    void setTarget(std::optional<size_t> row);

    Handlers handlers_;
    std::vector<PlaceRow> rows_;
    std::shared_ptr<morphglass::ScrollView> scroll_;
    std::vector<std::shared_ptr<morphglass::Label>> headers_;
    std::vector<std::shared_ptr<Row>> views_;
    std::optional<size_t> target_;
    std::shared_ptr<Dropping> dropping_;
};

// The ways to see something, one of which is on: symbols on the glass of the bar, that one over a gray plate.
class ViewSwitch final : public morphglass::View {
    public:
    struct Way {
        const char *symbol;
        const char *name;
    };

    static std::shared_ptr<ViewSwitch> create(std::vector<Way> ways, std::function<void(size_t way)> choose);

    void setChosen(size_t way);

    std::shared_ptr<morphglass::Control> way(size_t index) const {
        return ways_[index];
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    private:
    ViewSwitch() = default;

    std::vector<std::shared_ptr<morphglass::Control>> ways_;
};

// The folders that are open in the window, one of which is seen.
class TabStrip final : public morphglass::View {
    public:
    static constexpr double height = 38;

    struct Handlers {
        std::function<void(size_t tab)> choose;
        std::function<void(size_t tab)> close;
        std::function<void()> add;
    };

    static std::shared_ptr<TabStrip> create(Handlers handlers);

    void setTabs(const std::vector<std::string> &titles, size_t chosen);

    std::shared_ptr<morphglass::Control> tab(size_t index) const {
        return tabs_[index].control;
    }

    protected:
    void layoutSubviews() override;

    private:
    struct Tab {
        std::shared_ptr<morphglass::Control> control;
        std::shared_ptr<morphglass::Label> title;
        std::shared_ptr<morphglass::Control> close;
    };

    TabStrip() = default;

    Handlers handlers_;
    std::shared_ptr<morphglass::View> track_;
    std::vector<Tab> tabs_;
    std::shared_ptr<morphglass::Control> add_;
};

// What takes long, how far it is, and a way to stop it.
class ProgressCard final : public morphglass::View {
    public:
    static constexpr lightmorph::Size usualSize{300, 62};

    static std::shared_ptr<ProgressCard> create(std::function<void()> cancel);

    // Without a total it is only said that it goes on.
    void show(const std::string &title, uint64_t done, uint64_t total);

    const std::shared_ptr<morphglass::Control> &cancelButton() const {
        return cancel_;
    }

    protected:
    void layoutSubviews() override;

    private:
    ProgressCard() = default;

    std::shared_ptr<morphglass::VisualEffectView> glass_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> detail_;
    std::shared_ptr<morphglass::ProgressView> bar_;
    std::shared_ptr<morphglass::Control> cancel_;
};

// A window in the way of the files: the places at its side, or something else that scrolls, and beside them what
// they open.
void setColumns(
    morphglass::SplitViewController &window,
    const std::shared_ptr<morphglass::View> &places,
    const std::shared_ptr<morphglass::ScrollView> &scroll,
    const std::shared_ptr<morphglass::ViewController> &content,
    std::function<void()> close
);

// Whether a press there moves the window.
bool isGripOfColumns(morphglass::SplitViewController &window, lightmorph::Point point);

// The bar has its own title in the middle, and that of the Finder is beside the buttons.
std::shared_ptr<morphglass::BarButtonItem> makeBarTitle();

// With a smaller line under it, if there is something to tell in it.
void setBarTitle(
    morphglass::ViewController &content,
    morphglass::BarButtonItem &item,
    const std::string &title,
    const std::string &subtitle = ""
);

} // namespace dewmorph
