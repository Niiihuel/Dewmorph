//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Island/RevealView.h"
#include "Scene/BlurFilter.h"
#include <utility>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double hiddenBlur = 8;

} // namespace

std::shared_ptr<RevealView> RevealView::create(std::shared_ptr<View> content) {
    const auto view = std::make_shared<RevealView>();
    view->content_ = std::move(content);
    view->install();
    return view;
}

void RevealView::install() {
    setAlpha(0);
    setAnimatableData({hiddenBlur});
}

void RevealView::setRevealed(bool revealed, double delay, std::function<void()> completion) {
    if (std::exchange(revealed_, revealed) == revealed) {
        return;
    }
    if (revealed && content_) {
        addSubview(content_);
    }
    const AnimationOptions options(
        revealed ? AnimationCurve::EaseOut : AnimationCurve::EaseIn, 1, false, false, false, true
    );
    View::animate(
        revealed ? 0.3 : 0.2,
        delay,
        options,
        [&] {
            setAlpha(revealed ? 1 : 0);
            setAnimatableData({revealed ? 0 : hiddenBlur});
        },
        [weak = weak_from_this(), completion = std::move(completion)](bool finished) {
            const auto self = std::static_pointer_cast<RevealView>(weak.lock());
            if (!self || !finished || self->revealed_) {
                return;
            }
            if (self->content_) {
                self->content_->removeFromSuperview();
            }
            if (completion) {
                completion();
            }
        }
    );
}

void RevealView::animatableDataDidChange() {
    const double radius = animatableData().front();
    if (radius <= 0.01) {
        layer()->setFilters({});
        blur_.reset();
        return;
    }
    if (!blur_) {
        blur_ = std::make_shared<lightmorph::BlurFilter>();
        layer()->setFilters({blur_});
    }
    blur_->setRadius(radius);
}

} // namespace dewmorph
