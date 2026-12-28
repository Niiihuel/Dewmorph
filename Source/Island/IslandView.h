//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Island/MediaView.h"
#include "Island/VolumeRow.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Views/View/View.h"

namespace morphglass {
class GradientView;
class ShapeView;
class Timer;
} // namespace morphglass

namespace dewmorph {

// The island of the header. At rest it is a black pill, with the picture of the song while something plays.
// Pressed, it opens into the card of the song, or into the volume of each application when nothing plays; the
// wheel goes through both and the other players. When the volume changes it shows that, and it closes a
// moment after the pointer leaves.
class IslandView final : public morphglass::View {
    public:
    enum class Stage : uint8_t { Rest, Media, Volume, Applications, Card };

    // It does not grow past this, of which some is left for its spring.
    static constexpr lightmorph::Size largestSize{360, 310};

    using VolumeHandler = std::function<void(const std::vector<uint32_t> &nodes, double volume)>;

    // `resize` gives it the frame for its new size(), and runs inside the animation.
    static std::shared_ptr<IslandView>
    create(std::function<void()> resize, VolumeHandler setVolume, MediaActions media);

    Stage stage() const {
        return stage_;
    }

    // Of its stage, which it may still be on its way to.
    lightmorph::Size size() const;

    // It does not open for a change of what is shown somewhere else.
    void setAudio(AudioState audio, bool isShown = false);

    void setMedia(const std::vector<MediaItem> &items);

    const std::shared_ptr<VolumeRow> &output() const {
        return output_;
    }

    const std::vector<std::shared_ptr<VolumeRow>> &applications() const {
        return applications_;
    }

    // Of the song it shows, or null.
    const std::shared_ptr<MediaView> &media() const {
        return current_;
    }

    protected:
    void layoutSubviews() override;

    private:
    IslandView() = default;

    void hover(morphglass::HoverGestureRecognizer &recognizer);

    void press();

    void scroll(morphglass::PanGestureRecognizer &recognizer);

    // To the next player, and after the last one to the volumes.
    void turn(bool forward);

    // What it can show of what it is asked for.
    Stage available(Stage stage) const;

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
    std::shared_ptr<morphglass::View> volumes_;
    std::shared_ptr<morphglass::View> players_;
    std::shared_ptr<morphglass::ShapeView> rim_;
    std::shared_ptr<VolumeRow> output_;
    std::vector<std::shared_ptr<VolumeRow>> applications_;

    std::shared_ptr<MediaActions> actions_;
    // As the service orders them.
    std::vector<std::shared_ptr<MediaView>> media_;
    std::shared_ptr<MediaView> current_;
    bool turned_ = false;
};

} // namespace dewmorph
