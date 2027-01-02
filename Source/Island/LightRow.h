//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Island/RevealView.h"
#include <functional>

namespace morphglass {
class ImageView;
class Slider;
} // namespace morphglass

namespace dewmorph {

// The line of the island with the light of the screen.
class LightRow final : public RevealView {
    public:
    static constexpr lightmorph::Size size{228, 34};

    static std::shared_ptr<LightRow> create(std::function<void(double level)> changed);

    void setLevel(double level);

    const std::shared_ptr<morphglass::Slider> &slider() const {
        return slider_;
    }

    private:
    LightRow() = default;

    const char *symbol_ = nullptr;
    std::shared_ptr<morphglass::Slider> slider_;
    std::shared_ptr<morphglass::ImageView> icon_;
};

} // namespace dewmorph
