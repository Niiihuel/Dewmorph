//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Island/RevealView.h"

namespace morphglass {
class ImageView;
class Slider;
} // namespace morphglass

namespace dewmorph {

// A line of the island with a level and what it is of: the speaker for the output, an application's icon, or
// the sun for the light of the screen.
class VolumeRow final : public RevealView {
    public:
    static constexpr lightmorph::Size size{228, 34};

    enum class Kind : uint8_t { Output, Application, Light };

    using Handler = std::function<void(double volume)>;

    static std::shared_ptr<VolumeRow> create(const AudioStream &stream, Kind kind, Handler changed);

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

    private:
    VolumeRow() = default;

    std::vector<uint32_t> nodes_;
    std::string name_;
    Kind kind_ = Kind::Output;
    std::string symbol_;
    std::shared_ptr<morphglass::Slider> slider_;
    std::shared_ptr<morphglass::ImageView> icon_;
};

} // namespace dewmorph
