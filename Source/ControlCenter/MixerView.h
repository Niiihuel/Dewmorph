//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace morphglass {
class Button;
class ControlSlider;
class Label;
class ScrollView;
} // namespace morphglass

namespace dewmorph {

// A tall slider for the output, one for each application that sounds and one for the microphone, side by
// side, as a phone has that of its volume. Under each is what mutes it. Those that do not fit are scrolled.
class MixerView final : public morphglass::View {
    public:
    using SetVolume = std::function<void(const std::vector<uint32_t> &nodes, double volume)>;
    using SetMuted = std::function<void(const std::vector<uint32_t> &nodes, bool isMuted)>;

    static std::shared_ptr<MixerView> create(SetVolume setVolume, SetMuted setMuted);

    void setAudio(const AudioState &audio);

    // By "output", "input" or the name of an application. Null when there is none.
    std::shared_ptr<morphglass::ControlSlider> slider(const std::string &id) const;

    std::shared_ptr<morphglass::Button> muteButton(const std::string &id) const;

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    struct Column {
        std::string id;
        AudioStream stream{};
        std::shared_ptr<morphglass::ControlSlider> slider{};
        std::shared_ptr<morphglass::Button> mute{};
        std::shared_ptr<morphglass::Label> name{};
    };

    const Column *column(const std::string &id) const;

    Column makeColumn(const std::string &id, const AudioStream &stream);

    void update(Column &column, const AudioStream &stream);

    SetVolume setVolume_;
    SetMuted setMuted_;
    std::shared_ptr<morphglass::ScrollView> scroll_;
    std::vector<Column> columns_;
};

} // namespace dewmorph
