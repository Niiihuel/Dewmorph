//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Island/VolumeRow.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/View/View.h"

namespace morphglass {
class GradientView;
class ShapeView;
class Timer;
} // namespace morphglass

namespace dewmorph {

// The island of the header. At rest it is a black pill. When the volume changes it opens to show it, and
// closes a moment later; under the pointer it shows the volume of each application too, and so it does when
// it is pressed.
class IslandView final : public morphglass::View {
    public:
    enum class Stage : uint8_t { Rest, Volume, Applications };

    // It does not grow past this, of which some is left for its spring.
    static constexpr lightmorph::Size largestSize{240, 310};

    using VolumeHandler = std::function<void(const std::vector<uint32_t> &nodes, double volume)>;

    // `resize` gives it the frame for its new size(), and runs inside the animation.
    static std::shared_ptr<IslandView> create(std::function<void()> resize, VolumeHandler setVolume);

    Stage stage() const {
        return stage_;
    }

    // Of its stage, which it may still be on its way to.
    lightmorph::Size size() const;

    void setAudio(AudioState audio);

    const std::shared_ptr<VolumeRow> &output() const {
        return output_;
    }

    const std::vector<std::shared_ptr<VolumeRow>> &applications() const {
        return applications_;
    }

    protected:
    void layoutSubviews() override;

    private:
    IslandView() = default;

    void hover(morphglass::HoverGestureRecognizer &recognizer);

    void press();

    void present(Stage stage);

    void updateRows();

    void closeLater();

    std::function<void()> resize_;
    VolumeHandler setVolume_;
    AudioState audio_;
    Stage stage_ = Stage::Rest;
    lightmorph::Size presentedSize_;
    bool pointerInside_ = false;
    std::shared_ptr<morphglass::Timer> timer_;

    std::shared_ptr<morphglass::GradientView> background_;
    std::shared_ptr<morphglass::View> content_;
    std::shared_ptr<morphglass::ShapeView> rim_;
    std::shared_ptr<VolumeRow> output_;
    std::vector<std::shared_ptr<VolumeRow>> applications_;
};

} // namespace dewmorph
