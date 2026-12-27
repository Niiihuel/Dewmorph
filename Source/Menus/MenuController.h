//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class BlurEffect;
class GradientView;
} // namespace morphglass

namespace dewmorph {

// A line of a menu.
struct MenuItem {
    enum class Kind : uint8_t {
        // The name of the menu, with a switch when it has an action, or with `detail`.
        Title,
        // Small text over other lines.
        Header,
        Line,
        // Something to press.
        Row,
        // `title` is what it asks for, and Return enters it.
        Password
    };

    enum class Mark : uint8_t { None, Check, Lock, Progress };

    Kind kind = Kind::Row;
    // Tells it from the others of its menu while they change, so it must be unique there.
    std::string id{};
    std::string title{};
    // At the other side of a title, and under the title of a row.
    std::string detail{};
    // In a circle at the start of a row, which is colored while it is on. Wi-Fi has its strength instead.
    std::string symbol{};
    std::optional<int> strength{};
    Mark mark = Mark::None;
    bool isOn = false;
    bool isEnabled = true;
    std::function<void()> action{};
    std::function<void(const std::string &)> enter{};
};

// What an icon of the header opens, in a popover: its measures are those of the kit's list of outputs.
class MenuController final : public morphglass::ViewController, public morphglass::ScrollViewDelegate {
    public:
    // The kit's list of outputs on a Mac.
    static constexpr double width = 280;
    // A context menu's, in the kit. Beyond it the lines are scrolled.
    static constexpr double maximumHeight = 520;

    // Its text and its symbols are made for a popover of glass, or for one of the material.
    explicit MenuController(bool isOnGlass) : isOnGlass_(isOnGlass) {}

    // For where there is no glass.
    static const std::shared_ptr<const morphglass::BlurEffect> &material();

    // The lines that were there and still are stay as they are, but for what changed in them.
    void setItems(std::vector<MenuItem> items);

    const std::vector<MenuItem> &items() const {
        return items_;
    }

    // Of the item, or null.
    std::shared_ptr<morphglass::View> line(const std::string &id) const;

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    void viewDidAppear(bool animated) override;

    private:
    class Line;
    class TextLine;
    class RowLine;
    class PasswordLine;

    std::shared_ptr<Line> make(MenuItem::Kind kind) const;

    void scrollViewDidScroll(morphglass::ScrollView &) override {
        fadeEdges();
    }

    // The lines go out softly at the edge that has more of them beyond.
    void fadeEdges();

    bool isOnGlass_;
    std::vector<MenuItem> items_;
    std::vector<std::shared_ptr<Line>> lines_;
    std::shared_ptr<morphglass::ScrollView> scroll_;
    // Has the lines, and not the scroll indicator, for the mask.
    std::shared_ptr<morphglass::View> content_;
    std::shared_ptr<morphglass::GradientView> fade_;
};

} // namespace dewmorph
