//
//  Created by niihuel on 2027/01/02.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Button/Button.h"
#include <functional>
#include <optional>

// What the two ways to show the applications have in common.
namespace dewmorph {

// Of what is selected.
inline morphglass::Color markColor() {
    using namespace morphglass;
    return Color::dynamic([](const TraitCollection &traits) {
        return Color::withWhite(traits.userInterfaceStyle == UserInterfaceStyle::Dark ? 1 : 0, 0.14F);
    });
}

// The one that has the focus is the selected one, which is seen without a ring.
class TileButton final : public morphglass::Button {
    public:
    std::function<void()> focused;

    void focusDidChange(bool isFocused) override {
        Button::focusDidChange(isFocused);
        if (isFocused) {
            focused();
        }
    }

    std::optional<morphglass::FocusEffect> focusEffect() const override {
        return {};
    }
};

// The arrows go through the applications, and not through what is typed.
template <class Base> class KeyedField : public Base {
    public:
    std::function<bool(const morphglass::KeyEvent &event)> press;

    bool handleKeyEvent(const morphglass::KeyEvent &event) override {
        // Those of an input method are its own.
        return (event.pressed && !this->hasMarkedText() && press(event)) || Base::handleKeyEvent(event);
    }
};

} // namespace dewmorph
