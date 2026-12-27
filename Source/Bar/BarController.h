//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"

namespace dewmorph {

// The header of the desktop. For now, only the island at rest, in its middle.
class BarController final : public morphglass::ViewController {
    public:
    // As tall as the menu bar of a Mac with a notch.
    static constexpr int height = 38;

    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    const std::shared_ptr<morphglass::View> &island() const {
        return island_;
    }

    private:
    std::shared_ptr<morphglass::View> island_;
};

} // namespace dewmorph
