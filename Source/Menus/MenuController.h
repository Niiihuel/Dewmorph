//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Menus/EdgeFade.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/CollectionViewDiffableDataSource/CollectionViewDiffableDataSource.h"
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace morphglass {
class Button;
struct ButtonConfiguration;
class Image;
class ListContentConfiguration;
class Switch;
class TextField;
class Timer;
} // namespace morphglass

namespace dewmorph {

// A row of a menu.
struct MenuRow {
    enum class Kind : uint8_t {
        // The name of the menu, with `value` at its end or with a switch when it has an action.
        Title,
        // The name of a page, which goes back to the one before.
        Back,
        // Something to press.
        Choice,
        // `title` and at its side `value`, to be read.
        Property,
        // What a page does, in the color of the buttons. With `enter` it takes what the password has.
        Button,
        // `title` is what it asks for, and Return enters it.
        Password,
        // `title`, and at its end `value`, to be written in. `change` is told of what there is each time, and
        // Return enters it.
        Field,
        // Something that is on or off, with a switch at its end.
        Switch,
        // The same in a form, with a box at its start.
        Check,
        // `value` is one of `options`, which a menu at its end has.
        PopUp,
        // `title`, and at its end `view`, which is a slider.
        Slider,
        // `view`, from edge to edge.
        View,
        // `title` in small, only to be read.
        Note,
        // The name of what follows, which a press shows or puts away. It is on while that is seen.
        Disclosure
    };

    enum class Mark : uint8_t { None, Check, Lock, Progress };

    Kind kind = Kind::Choice;
    // Tells it from the others of its menu while they change, so it must be unique there.
    std::string id{};
    std::string title{};
    // Under the title, or alone.
    std::string detail{};
    // Before that of a title, in bold.
    std::string detailName{};
    // Of its circle while it is on, when it is not the accent.
    std::optional<morphglass::Color> color{};
    // In a panel, when it is not the one of its kind.
    double height = 0;
    std::string value{};
    // In a circle at the start, which is colored while it is on. Wi-Fi has its strength instead.
    std::string symbol{};
    std::optional<int> strength{};
    // Of a command, whose row is lower: a symbol at the start without a circle.
    std::string icon{};
    // Of a form: the color of the tile that the symbol is on, white.
    std::optional<morphglass::Color> tile{};
    double tileSide = 22;
    // Optional color override for a switch's on-tint or a note's text.
    std::optional<morphglass::Color> tint{};
    // Of a form: a dot of this color before `detail`.
    std::optional<morphglass::Color> dot{};
    // Of a form: what the button at its end says, which is the one that does `action`.
    std::string button{};
    // Of a password: whether it is something else, which is seen as it is written.
    bool isReadable = false;
    // At the start, in place of a symbol.
    std::shared_ptr<const morphglass::Image> image{};
    // Whether there is only the room of that symbol, for its text to line up with the others.
    bool hidesIcon = false;
    // Whether it is a command without a symbol.
    bool isPlain = false;
    Mark mark = Mark::None;
    // Whether it opens a page of its own.
    bool isPage = false;
    bool isOn = false;
    bool isEnabled = true;
    std::function<void()> action{};
    // Of a button of its own at the end, that opens what there is to know. In a panel, which has none on a
    // Mac, it is what the other button of the mouse does.
    std::function<void()> details{};
    std::function<void(const std::string &)> enter{};
    std::function<void(const std::string &)> change{};
    // Of a field: what it has while nothing is written, and whether what is written cannot be.
    std::string placeholder{};
    bool isWrong = false;
    std::vector<std::string> options{};
    std::function<void(size_t option)> choose{};
    // Of a button in a form: others before it on its line.
    std::vector<MenuRow> beside{};
    // The first one of its row stays while the menu is open.
    std::shared_ptr<morphglass::View> view{};
    // Of a view in a form: whether it is on no card.
    bool isBare = false;
    // It begins where the others of its card with a box do.
    bool hasBoxRoom = false;
    // Mini 36pt switch and subtle secondary leading icon inside a panel.
    bool isCompact = false;
};

// A symbol in white on a tile of a color, as the settings of a Mac have them.
std::shared_ptr<morphglass::View>
makeTile(const std::string &symbol, const morphglass::Color &color, double side);

// After a first one with a row to go back, each is on a card.
struct MenuSection {
    // Over its rows, and unique in the menu. Without one there is a line before them, but for the first and
    // the cards.
    std::string title;
    std::vector<MenuRow> rows{};
    // Of a form: under the title.
    std::string detail{};
    // Optional stable identifier for untitled sections whose index may shift when sections expand/collapse.
    std::string id{};
};

// What an icon of the header opens, in a popover: a list of the kit. One that begins with its name is
// measured on those of macOS 27. In a navigation controller it is one of the pages, and the popover goes to
// the size of the one that is seen.
class MenuController final : public morphglass::ViewController, public morphglass::CollectionViewDelegate {
    public:
    // A form is a page of a window: as large as it, with every section on a card.
    enum class Style : uint8_t { Menu, Form };

    // The Control Center of macOS 26 and what opens from it.
    static constexpr double width = 308;
    // A context menu's, in the kit. Beyond it the rows are scrolled.
    static constexpr double maximumHeight = 520;
    // Of the popover, whose curve follows that of the cards and the rows in it.
    static constexpr double cornerRadius = 16;
    // Of what lies on the glass, which it lets through, as the kit's tiles.
    static constexpr float cardAlpha = 0.5F;

    // Of the cards of a form, and of what is like them, on the background of a window.
    static morphglass::Color formCardColor(bool isPressed);

    static morphglass::Color formBackground();

    // Of a button in it.
    static morphglass::Color buttonFill();

    static morphglass::ButtonConfiguration pushConfiguration(const std::string &title, bool isEnabled = true);

    explicit MenuController(double width = MenuController::width, Style style = Style::Menu)
        : width_(width), style_(style) {}

    // The rows that were there and still are stay as they are, but for what changed in them.
    void setSections(const std::vector<MenuSection> &given);

    // Of a form: over the rows, which are scrolled under it. Before the view is loaded.
    void setTop(std::shared_ptr<morphglass::View> top) {
        top_ = std::move(top);
    }

    // By their id.
    const std::map<std::string, MenuRow> &rows() const {
        return rows_;
    }

    // Brings a row of a form into view, and lights it for a moment.
    void reveal(const std::string &id);

    // Of the row, or null while it is not on the screen.
    std::shared_ptr<morphglass::CollectionViewCell> cell(const std::string &id) const;

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    void viewDidAppear(bool animated) override;

    private:
    class Cell;
    class FormCell;
    class PanelCell;
    class PanelHeader;
    class FormHeader;
    class PasswordField;
    class FieldView;
    class PopUp;
    // A section is known by its title, or by its place when it has none.
    using DataSource = morphglass::CollectionViewDiffableDataSource<std::string, std::string>;

    void configure(Cell &cell, const MenuRow &row);

    std::shared_ptr<morphglass::Switch> makeSwitch(const MenuRow &row);

    std::shared_ptr<morphglass::Button> makePopUp(const MenuRow &row);

    // Of a form: a button at the end of its row.
    std::shared_ptr<morphglass::Button>
    makePush(const MenuRow &row, std::function<MenuRow(const MenuController &)> now);

    void press(const MenuRow &row);

    std::shared_ptr<morphglass::View> makeField(const MenuRow &row);

    std::shared_ptr<morphglass::View> makeWritable(const MenuRow &row);

    // With what is written, if anything is.
    void enterPassword();

    // As tall as its rows.
    void resize();

    void scrollViewDidScroll(morphglass::ScrollView &) override {
        updateFade();
    }

    void updateFade();

    const MenuRow *rowAt(const morphglass::IndexPath &path) const;

    bool
    shouldHighlightItemAtIndexPath(morphglass::CollectionView &, const morphglass::IndexPath &path) override;

    bool
    shouldSelectItemAtIndexPath(morphglass::CollectionView &, const morphglass::IndexPath &path) override;

    void
    didSelectItemAtIndexPath(morphglass::CollectionView &list, const morphglass::IndexPath &path) override;

    bool isForm() const {
        return style_ == Style::Form;
    }

    // Whether it is one of those of a Mac with their name at the top, and not a list of commands.
    bool isPanel() const {
        return isPanel_ && !isForm();
    }

    // Whether its sections are on cards.
    bool hasCards() const {
        return isPage_ || isForm();
    }

    const double width_;
    const Style style_;
    std::map<std::string, MenuRow> rows_;
    // Those that are on no card, such as the ones of the sections that only have buttons.
    std::set<std::string> bare_;
    // By the identifier of their section.
    std::map<std::string, std::string> details_;
    // What is on no card.
    std::set<std::string> bareSections_;
    std::shared_ptr<morphglass::View> top_;
    // Whether it goes back to another one.
    bool isPage_ = false;
    bool isPanel_ = false;
    std::shared_ptr<morphglass::CollectionView> list_;
    EdgeFade fade_;
    std::shared_ptr<DataSource> data_;
    std::shared_ptr<morphglass::Timer> resizeTimer_;
    // They outlive the cells that show them: what is written, and the movement of the switches and the menus.
    std::map<std::string, std::shared_ptr<morphglass::Switch>> switches_;
    std::map<std::string, std::shared_ptr<morphglass::Button>> popUps_;
    std::map<std::string, std::shared_ptr<FieldView>> writables_;
    std::shared_ptr<PasswordField> field_;
};

} // namespace dewmorph
