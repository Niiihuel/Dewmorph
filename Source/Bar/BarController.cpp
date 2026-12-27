//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Bar/BarController.h"

namespace dewmorph {
namespace {
constexpr lightmorph::Size restingIsland{124, 30};
} // namespace

void BarController::viewDidLoad() {
    ViewController::viewDidLoad();
    island_ = std::make_shared<morphglass::View>();
    island_->setBackgroundColor(morphglass::Color::black());
    island_->setCornerConfiguration(morphglass::CornerConfiguration::capsule());
    view()->addSubview(island_);
}

void BarController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const lightmorph::Size bar = view()->bounds().size;
    island_->setFrame(
        {(bar.width - restingIsland.width) / 2,
         (bar.height - restingIsland.height) / 2,
         restingIsland.width,
         restingIsland.height}
    );
}

} // namespace dewmorph
