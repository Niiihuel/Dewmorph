//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Applications/ApplicationService.h"
#include "Bar/Overlay.h"
#include "Menus/EdgeFade.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include <functional>
#include <optional>
#include <string_view>

namespace morphglass {
class Button;
class ContentUnavailableView;
class HoverGestureRecognizer;
class ImageView;
class Label;
class ShapeView;
class TapGestureRecognizer;
} // namespace morphglass

namespace dewmorph {

// Of a text that says how long, in English or in Spanish: "15 min", "1h 30m" or "45 segundos". Up to a day,
// and nothing for a number alone, or for anything else.
std::optional<double> typedSeconds(std::string_view text);

// Finds the applications, as Spotlight in macOS 26 and 27: a field of glass that grows down into a list of
// what is found while something is typed, or into all of the applications, with their kinds and the ones that
// were opened last. It covers the screen while it is there, and a press beside the glass closes it.
class LauncherView final : public Overlay, public morphglass::ScrollViewDelegate {
    public:
    // Of all the applications, of which the first row has those that were opened last.
    static constexpr size_t columns = 7;

    struct Handlers {
        std::function<void(const std::string &id)> open;
        std::function<void()> close;
        // What comes of a calculation that is typed. Without it there are none.
        std::function<void(const std::string &result)> copy{};
        // With a time that is typed. It is there with the calculations.
        std::function<void(double seconds)> startTimer{};
        // Where the pill of the island is, for the field to come out of it and to go back there: it is black
        // and smaller then, at the top of the screen. Without it, it is of glass and in the middle.
        std::function<lightmorph::Rect()> pill{};
        // All of the applications in a list and not in a grid, as the user chose. Without it there is no choice.
        std::function<void(bool isList)> keepList{};
    };

    // `picture` is what the screen shows, for the glass, or null. It goes behind all that `root` has.
    static std::shared_ptr<LauncherView> create(
        const std::shared_ptr<const morphglass::Image> &picture,
        const std::shared_ptr<morphglass::View> &root,
        Handlers handlers
    );

    ~LauncherView() override;

    // `recent` are the last that were opened, the newest first.
    void setApplications(std::vector<Application> applications, const std::vector<std::string> &recent);

    // From the field to all of the applications.
    void browse();

    // In which of the two ways it shows all of them.
    void setListsAll(bool isList);

    // What it has are not applications but what was copied, all of it in the list.
    void showClipboard();

    bool showsClipboard() const {
        return content_ == Content::Clipboard;
    }

    // The same with the keys of the user's and what they do.
    void showKeys();

    bool showsKeys() const {
        return content_ == Content::Keys;
    }

    void enter(lightmorph::Size room) override;

    void leave(std::function<void()> completion) override;

    // It forgets what was typed, or closes.
    void cancel() override;

    // How all of them are shown.
    const std::shared_ptr<morphglass::Button> &more() const {
        return more_;
    }

    // Those that are shown, in their order.
    std::vector<std::string> shown() const;

    // The one that Return opens, or nothing.
    std::optional<std::string> selected() const;

    bool isOfIsland() const {
        return handlers_.pill != nullptr;
    }

    // Of glass, or of a thick material without a picture, or black as the island.
    const std::shared_ptr<morphglass::VisualEffectView> &panel() const {
        return panel_;
    }

    const std::vector<std::shared_ptr<morphglass::Button>> &kindButtons() const {
        return kinds_;
    }

    // What follows the text in the field.
    const std::shared_ptr<morphglass::Label> &completion() const {
        return completion_;
    }

    private:
    class Field;

    // The field alone, what it finds in a list, or all of the applications.
    enum class Mode : uint8_t { Bar, List, All };

    enum class Content : uint8_t { Applications, Clipboard, Keys };

    struct Tile {
        std::shared_ptr<morphglass::Button> button;
        // Its place among the applications.
        size_t application = 0;
    };

    LauncherView() = default;

    void scrollViewDidScroll(morphglass::ScrollView &) override {
        fade_.update(*column_, *list_, true);
    }

    Mode mode() const;

    Tile makeTile(size_t application);

    void open(std::string id);

    // As a row of the list, or as one of the grid.
    void style(const Tile &tile) const;

    void setKind(std::optional<ApplicationKind> kind);

    // Finds what the field asks for, and puts it in its place.
    void update();

    // The kinds that there are among those that are found. Returns where they end.
    double placeKinds(const std::vector<size_t> &found, double width);

    // The glass, as large as what is in it.
    void place(lightmorph::Size size);

    void setPanel(const lightmorph::Rect &frame);

    void select(std::optional<size_t> place);

    void complete();

    bool press(const morphglass::KeyEvent &event);

    // From the one that is selected to the next one there.
    void move(morphglass::Key key);

    void hovered(morphglass::HoverGestureRecognizer &gesture);

    void tapped(morphglass::TapGestureRecognizer &gesture);

    Handlers handlers_;
    std::vector<Application> applications_;
    bool browses_ = false;
    Content content_ = Content::Applications;
    bool isHovered_ = false;
    bool listsAll_ = false;
    // Whether the applications are styled as rows.
    bool hasRows_ = false;
    // Before the text of the field.
    std::optional<ApplicationKind> kind_;
    // What is behind the glass, or null without it.
    std::shared_ptr<morphglass::View> source_;
    std::shared_ptr<morphglass::VisualEffectView> panel_;
    // Of the panel when it is the island, or null.
    std::shared_ptr<morphglass::ShapeView> rim_;
    // Of what is typed, when it is a time.
    std::optional<double> seconds_;
    // Beside the field, once the pointer moves: it goes to all of the applications.
    std::shared_ptr<morphglass::VisualEffectView> browse_;
    // All that the panel has, which is cut where the glass ends.
    std::shared_ptr<morphglass::View> body_;
    std::shared_ptr<morphglass::ImageView> symbol_;
    std::shared_ptr<morphglass::Label> token_;
    std::shared_ptr<Field> field_;
    std::shared_ptr<morphglass::Label> completion_;
    std::shared_ptr<morphglass::ImageView> match_;
    std::shared_ptr<morphglass::Button> more_;
    // Under the field.
    std::shared_ptr<morphglass::View> line_;
    std::shared_ptr<morphglass::ScrollView> kindList_;
    std::vector<std::shared_ptr<morphglass::Button>> kinds_;
    // It has the list and nothing else, for its mask.
    std::shared_ptr<morphglass::View> column_;
    std::shared_ptr<morphglass::ScrollView> list_;
    EdgeFade fade_;
    std::shared_ptr<morphglass::View> separator_;
    std::shared_ptr<morphglass::ContentUnavailableView> nothing_;
    std::vector<Tile> recent_;
    std::vector<Tile> all_;
    std::vector<Tile> shown_;
    std::optional<size_t> selected_;
};

} // namespace dewmorph
