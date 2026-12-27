//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Morphglass/Views/View/View.h"

namespace morphglass {
class ImageView;
class Slider;
} // namespace morphglass

namespace lightmorph {
class BlurFilter;
}

namespace dewmorph {

// A line of the island with a volume and what it is of: the speaker for the output, or an application's icon.
class VolumeRow final : public morphglass::View {
    public:
    static constexpr lightmorph::Size size{228, 34};

    using Handler = std::function<void(double volume)>;

    // Hidden until it is revealed.
    static std::shared_ptr<VolumeRow> create(const AudioStream &stream, bool isOutput, Handler changed);

    void setStream(const AudioStream &stream);

    const std::vector<uint32_t> &nodes() const {
        return nodes_;
    }

    const std::string &name() const {
        return name_;
    }

    const std::shared_ptr<morphglass::Slider> &slider() const {
        return slider_;
    }

    // It comes out of a blur, and goes into it.
    void setRevealed(bool revealed, double delay = 0);

    protected:
    void animatableDataDidChange() override;

    private:
    VolumeRow() = default;

    std::vector<uint32_t> nodes_;
    std::string name_;
    bool isOutput_ = false;
    bool revealed_ = false;
    std::string symbol_;
    std::shared_ptr<morphglass::Slider> slider_;
    std::shared_ptr<morphglass::ImageView> icon_;
    std::shared_ptr<lightmorph::BlurFilter> blur_;
};

} // namespace dewmorph
