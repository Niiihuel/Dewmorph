//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"

namespace morphglass {
class Button;
class ImageView;
class Label;
class Menu;
} // namespace morphglass

namespace dewmorph {

// The top of a window that has a document and no toolbar, as in the TextEdit of a Mac: its name, which opens
// what there is to do with it, after the buttons of the window.
class TitleBar final : public morphglass::View {
    public:
    static constexpr double height = 32;

    static std::shared_ptr<TitleBar> create();

    void setTitle(const std::string &title);

    void setMenu(std::shared_ptr<morphglass::Menu> menu);

    const std::shared_ptr<morphglass::Button> &button() const {
        return button_;
    }

    protected:
    void layoutSubviews() override;

    private:
    TitleBar() = default;

    std::shared_ptr<morphglass::Button> button_;
    std::shared_ptr<morphglass::ImageView> icon_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::ImageView> sign_;
    std::shared_ptr<morphglass::View> line_;
};

} // namespace dewmorph
