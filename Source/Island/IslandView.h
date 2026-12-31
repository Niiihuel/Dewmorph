//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Island/ActivityView.h"
#include "Island/MediaView.h"
#include "Island/VolumeRow.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Views/View/View.h"

namespace morphglass {
class ImageView;
class Label;
class ShapeView;
class Timer;
} // namespace morphglass

namespace dewmorph {

class BatteryIcon;
struct BatteryState;

// The island of the header. At rest it is a black pill, with the picture of the song while something plays.
// Pressed, it opens into the card of the song, or asks for the search when it has nothing; the wheel goes
// through both, the other players and the volume of each application. When the volume changes it shows that,
// and it closes a moment after the pointer leaves. When a song follows another it says which one it is,
// for a moment too, and so it does with the light of the screen and with what a key turns on or off.
// A timer and a video of the screen are in the pill while they last, or beside it in a circle of their own
// when something is there before them. A disk that is plugged in opens it for a moment, and is in the circle
// from then on. What is dropped on it stays there, seen in the pill or in the circle, until it is dragged to
// another place.
class IslandView final : public morphglass::View {
    public:
    enum class Stage : uint8_t {
        Rest,
        Media,
        Activity,
        Song,
        Volume,
        Light,
        Notice,
        Applications,
        Card,
        ActivityCard
    };

    // It does not grow past this, of which some is left for its spring.
    static constexpr lightmorph::Size largestSize{360, 310};

    // Of what it opens with one row.
    static constexpr lightmorph::Size rowSize{VolumeRow::size.width, VolumeRow::size.height + 10};

    // Around it while it is open.
    static std::shared_ptr<morphglass::ShapeView> makeRim(double cornerRadius);

    using VolumeHandler = std::function<void(const std::vector<uint32_t> &nodes, double volume)>;

    struct ActivityActions {
        // Once each time that it is on, and not on any longer when it is off.
        std::function<void(bool isOn)> ring;
        std::function<void()> stopRecording;
        // Whether it needs the keyboard.
        std::function<void(bool isSummoned)> summoned;
        // It was pressed with nothing in it.
        std::function<void()> search;
        std::function<void(const std::string &drive)> openDrive{};
        std::function<void(const std::string &drive)> ejectDrive{};
        // One of the shelf, from here to where the user lets go of it.
        std::function<void(const ShelfItem &item)> drag{};
        std::function<void(const ShelfItem &item)> look{};
    };

    // `resize` gives it the frame for its new size(), and runs inside the animation.
    static std::shared_ptr<IslandView> create(
        std::function<void()> resize,
        VolumeHandler setVolume,
        std::function<void(double level)> setLight,
        MediaActions media,
        ActivityActions activities
    );

    Stage stage() const {
        return stage_;
    }

    // Of its stage, which it may still be on its way to.
    lightmorph::Size size() const;

    // It does not open for a change of what is shown somewhere else.
    void setAudio(AudioState audio, bool isShown = false);

    // For a key too that asks for more than there is.
    void showVolume();

    void setMedia(const std::vector<MediaItem> &items, bool isShown = false);

    // Of the screen, from 0 to 1.
    void showLight(double level);

    // A symbol and a few words. What should be noticed has a color.
    void showNotice(const char *symbol, std::string text, std::optional<morphglass::Color> color = {});

    // The same with the battery of the header.
    void showBattery(const BatteryState &state, std::string text);

    // The words of the last one.
    const std::string &notice() const;

    // One at a time, which rings for a minute when it ends.
    void startTimer(double seconds);

    void setRecording(bool isRecording);

    // The first ones were already there.
    void setDrives(const std::vector<Drive> &drives);

    void showEjected(bool isSafe);

    // Applications, until it is given no title.
    void setInstalling(const std::string &title, const std::string &step = {}, double progress = 0);

    // It says that what is being dragged can be left in it, or nothing once it is not dragged.
    void setOffer(const std::string &text);

    bool isOffering() const {
        return isOffering_;
    }

    // Once, however many times it is dropped.
    void shelve(ShelfItem item);

    void unshelve(const ShelfItem &item);

    const std::vector<ShelfItem> &shelved() const {
        return shelved_;
    }

    // Opened at the timer, or at another one, with a key, and with the keyboard until something is chosen in
    // it.
    void setSummoned(bool isSummoned, const std::shared_ptr<ActivityView> &activity = nullptr);

    bool isSummoned() const {
        return isSummoned_;
    }

    // Where the seconds come from. Those of the tests are not real.
    void setTime(std::function<double()> now) {
        now_ = std::move(now);
    }

    const std::shared_ptr<ActivityView> &timer() const {
        return activities_[0];
    }

    const std::shared_ptr<ActivityView> &recording() const {
        return activities_[1];
    }

    const std::shared_ptr<ActivityView> &installation() const {
        return activities_[2];
    }

    const std::shared_ptr<ActivityView> &shelf() const {
        return activities_[3];
    }

    // From the last one that was plugged in.
    std::vector<std::shared_ptr<ActivityView>> drives() const {
        return {activities_.begin() + firstDrive, activities_.end()};
    }

    // The circle, which goes under the island in the same view.
    const std::shared_ptr<morphglass::View> &bubble() const {
        return bubble_;
    }

    // What the circle has, or null while it is hidden.
    std::shared_ptr<ActivityView> bubbleActivity() const;

    // With the island in `island`.
    lightmorph::Rect bubbleFrame(const lightmorph::Rect &island) const;

    const std::shared_ptr<VolumeRow> &light() const {
        return light_;
    }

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
    static constexpr std::ptrdiff_t firstDrive = 4;

    IslandView() = default;

    void hover(morphglass::HoverGestureRecognizer &recognizer);

    // Under the pointer, while it is a pill.
    void swell();

    void press();

    void pressBubble();

    void add(std::shared_ptr<ActivityView> activity);

    // Those that there are now.
    std::vector<std::shared_ptr<ActivityView>> lasting() const;

    void open(const std::shared_ptr<ActivityView> &activity);

    void updateShelf();

    void pauseTimer();

    void stopTimer();

    // What the time that has passed changes, and again when it will change something else.
    void count();

    // Once nothing else keeps it open.
    void settle();

    void scroll(morphglass::PanGestureRecognizer &recognizer);

    // To the next player, and then to the volumes and to what lasts a while.
    void turn(bool forward);

    // What it can show of what it is asked for.
    Stage available(Stage stage) const;

    void present(Stage stage);

    void updateRows();

    void closeLater(std::optional<double> delay = {});

    std::function<void()> resize_;
    VolumeHandler setVolume_;
    AudioState audio_;
    Stage stage_ = Stage::Rest;
    lightmorph::Size presentedSize_;
    bool pointerInside_ = false;
    std::shared_ptr<morphglass::Timer> closing_;

    std::shared_ptr<morphglass::View> volumes_;
    std::shared_ptr<morphglass::View> players_;
    std::shared_ptr<morphglass::ShapeView> rim_;
    std::shared_ptr<VolumeRow> output_;
    std::vector<std::shared_ptr<VolumeRow>> applications_;
    // Where there is none until the first time.
    std::shared_ptr<VolumeRow> light_;
    std::function<void(double level)> setLight_;
    std::shared_ptr<RevealView> notice_;
    std::shared_ptr<morphglass::ImageView> noticeIcon_;
    std::shared_ptr<morphglass::Label> noticeText_;
    std::shared_ptr<BatteryIcon> noticeBattery_;

    std::shared_ptr<MediaActions> actions_;
    // As the service orders them.
    std::vector<std::shared_ptr<MediaView>> media_;
    std::shared_ptr<MediaView> current_;
    // Another song began, and its name is not shown yet.
    bool isAnnouncing_ = false;
    bool turned_ = false;

    // The timer, the video, what is installed, the shelf and the disks.
    std::vector<std::shared_ptr<ActivityView>> activities_;
    bool knowsDrives_ = false;
    // shortcut: of this screen, and lost when the shell starts again. Keep it in a file if that is missed.
    std::vector<ShelfItem> shelved_;
    bool isOffering_ = false;
    std::shared_ptr<ActivityView> openActivity_;
    ActivityActions activityActions_;
    std::shared_ptr<morphglass::View> bubble_;
    std::vector<std::shared_ptr<ActivityMark>> bubbleMarks_;
    std::shared_ptr<ActivityView> presentedBubble_;
    std::function<double()> now_;
    std::shared_ptr<morphglass::Timer> counting_;
    // shortcut: in seconds, and only here: a timer is lost when the shell starts again. Keep its end with the
    // settings if that is ever missed.
    double timerLength_ = 0;
    double timerEnd_ = 0;
    // While it is paused.
    double timerLeft_ = 0;
    double lastRing_ = 0;
    double recordingStart_ = 0;
    bool isSummoned_ = false;
};

} // namespace dewmorph
