//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/Folder.h"
#include "Language/Language.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Interactions/DragSession/DragSession.h"
#include "Morphglass/Menus/ContextMenuInteraction/ContextMenuInteraction.h"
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
class Button;
class BarButtonItem;
class BarButtonItemGroup;
class ImageView;
class Label;
class ProgressView;
class ScrollView;
class SplitViewController;
class TextField;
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

// Where what is seen is, at the foot of the window: a press goes to one of its folders, and it can be written
// too.
class PathBar final : public morphglass::View, public morphglass::ContextMenuInteractionDelegate {
    public:
    static constexpr double height = 32;

    struct Handlers {
        std::function<void(const std::string &uri)> open;
        // Of the one under the pointer.
        std::function<std::shared_ptr<morphglass::Menu>(const std::string &uri)> menu;
        std::function<void()> copy;
        std::function<void(const std::string &text)> go;
    };

    static std::shared_ptr<PathBar> create(Handlers handlers);

    // Without `text` there is nothing to copy.
    void show(std::vector<FolderPlace> path, const std::string &text);

    // All of it is selected, to be copied or to write another.
    void beginEditing();

    // Whether it was being written.
    bool endEditing();

    const std::shared_ptr<morphglass::TextField> &field() const {
        return field_;
    }

    const std::shared_ptr<morphglass::Control> &copyButton() const {
        return copy_;
    }

    const std::vector<std::shared_ptr<morphglass::Control>> &steps() const {
        return steps_;
    }

    std::shared_ptr<morphglass::ContextMenuConfiguration> configurationForMenuAtLocation(
        morphglass::ContextMenuInteraction &interaction, lightmorph::Point location
    ) override;

    protected:
    void layoutSubviews() override;

    private:
    PathBar() = default;

    Handlers handlers_;
    std::vector<FolderPlace> path_;
    std::string text_;
    std::shared_ptr<morphglass::Control> room_;
    std::vector<std::shared_ptr<morphglass::Control>> steps_;
    std::vector<std::shared_ptr<morphglass::ImageView>> arrows_;
    std::shared_ptr<morphglass::Control> copy_;
    std::shared_ptr<morphglass::View> line_;
    // Null while it is not being written.
    std::shared_ptr<morphglass::TextField> field_;
    std::shared_ptr<morphglass::ContextMenuInteraction> interaction_;
};

// At the foot of the window when another program wants something chosen: the name to write it with, which
// files are seen, and the buttons.
class ChooserBar final : public morphglass::View {
    public:
    static constexpr double height = 52;

    struct Content {
        std::string button;
        // None when nothing is to be written.
        std::optional<std::string> name{};
        std::vector<std::string> filters{};
        size_t filter = 0;
        bool makesFolders = false;
    };

    struct Handlers {
        std::function<void()> choose;
        std::function<void()> cancel;
        // The name is another.
        std::function<void()> change;
        std::function<void()> makeFolder;
        std::function<void(size_t filter)> filter;
    };

    static std::shared_ptr<ChooserBar> create(Content content, Handlers handlers);

    std::string name() const;

    void setName(const std::string &name);

    // The keyboard goes to the name, all of it selected but for what tells its kind.
    void beginEditing();

    // Whether there is something to choose, and whether the folder takes another in it.
    void setEnabled(bool canChoose, bool canMakeFolder);

    bool isEnabled() const;

    const std::shared_ptr<morphglass::TextField> &field() const {
        return field_;
    }

    const std::shared_ptr<morphglass::Button> &button() const {
        return choose_;
    }

    protected:
    void layoutSubviews() override;

    private:
    ChooserBar() = default;

    void showFilter();

    Content content_;
    Handlers handlers_;
    std::shared_ptr<morphglass::View> line_;
    // Null when nothing is to be written.
    std::shared_ptr<morphglass::Label> label_;
    std::shared_ptr<morphglass::TextField> field_;
    // Null with less than two.
    std::shared_ptr<morphglass::Button> filter_;
    std::shared_ptr<morphglass::Button> folder_;
    std::shared_ptr<morphglass::Button> cancel_;
    std::shared_ptr<morphglass::Button> choose_;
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

// A window in the way of the files: the places at its side, or something else that scrolls, and beside them
// what they open.
void setColumns(
    const std::shared_ptr<morphglass::SplitViewController> &window,
    const std::shared_ptr<morphglass::View> &places,
    const std::shared_ptr<morphglass::ScrollView> &scroll,
    const std::shared_ptr<morphglass::ViewController> &content,
    std::function<void()> close
);

// Whether the places let through what is behind the window, blurred, as in a Mac: they have no material of
// their own then.
void showBehindPlaces(morphglass::SplitViewController &window, bool isClear);

void togglePlaces(morphglass::SplitViewController &window);

// Whether a press there moves the window.
bool isGripOfColumns(morphglass::SplitViewController &window, lightmorph::Point point);

// The leading side of the bar beside the places: the buttons of the content and its title, which in the
// Finder is not in the middle. While the places are away it has what closes the window and what brings them
// back. Without a window of columns there are none.
class ContentBar {
    public:
    using Groups = std::vector<std::shared_ptr<morphglass::BarButtonItemGroup>>;

    ContentBar(
        morphglass::ViewController &content,
        const std::shared_ptr<morphglass::SplitViewController> &window,
        std::function<void()> close,
        const Groups &own = {}
    );

    // With a smaller line under it, if there is something to tell in it.
    void setTitle(const std::string &title, const std::string &subtitle = "");

    // After each layout of the content, since the places can be dragged away too, and as a search begins or
    // ends: in a small window its field takes the room of the title.
    void update();

    private:
    class Title;

    void place();

    morphglass::ViewController &content_;
    const std::weak_ptr<morphglass::SplitViewController> window_;
    std::shared_ptr<Title> title_;
    // The same ones always: what is in a group that goes would go with it.
    Groups groups_;
    bool isBeside_ = false;
    bool hidesTitle_ = false;
};

} // namespace dewmorph
