//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"

namespace lightmorph {
class BlurFilter;
}

namespace dewmorph {

// What the island shows comes out of a blur, and goes back into it. Hidden until it is revealed.
class RevealView : public morphglass::View {
    public:
    // What it shows is only in the window while it is seen, so that nothing moves in vain.
    static std::shared_ptr<RevealView> create(std::shared_ptr<morphglass::View> content);

    bool isRevealed() const {
        return revealed_;
    }

    // `completion` is for when nothing of it is seen any more.
    void setRevealed(bool revealed, double delay = 0, std::function<void()> completion = {});

    protected:
    // For the ones made of it, once they have an owner.
    void install();

    void animatableDataDidChange() override;

    private:
    bool revealed_ = false;
    std::shared_ptr<morphglass::View> content_;
    std::shared_ptr<lightmorph::BlurFilter> blur_;
};

} // namespace dewmorph
