//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Island/RevealView.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class GradientView;
class ScrollView;
class ShapeView;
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

// What an icon of the header opens: a menu of the island's material, with rows of its own size.
class MenuPanel final : public RevealView {
    public:
    static constexpr double width = 280;

    static std::shared_ptr<MenuPanel> create();

    // From its top right corner, and not taller than `room`.
    void setPlace(lightmorph::Point corner, double room);

    // The lines that were there and still are stay as they are, but for what changed in them.
    void setItems(std::vector<MenuItem> items);

    const std::vector<MenuItem> &items() const {
        return items_;
    }

    // Of the item, or null.
    std::shared_ptr<morphglass::View> line(const std::string &id) const;

    protected:
    void layoutSubviews() override;

    private:
    class Line;
    class TextLine;
    class RowLine;
    class PasswordLine;

    static std::shared_ptr<Line> make(MenuItem::Kind kind);

    void place();

    std::vector<MenuItem> items_;
    std::vector<std::shared_ptr<Line>> lines_;
    lightmorph::Point corner_;
    double room_ = 0;
    double contentHeight_ = 0;
    std::shared_ptr<morphglass::View> surface_;
    std::shared_ptr<morphglass::GradientView> background_;
    std::shared_ptr<morphglass::ScrollView> scroll_;
    std::shared_ptr<morphglass::ShapeView> rim_;
};

} // namespace dewmorph
