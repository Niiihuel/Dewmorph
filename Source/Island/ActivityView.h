//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Drives/DriveService.h"
#include "Audio/SoundLevels.h"
#include "Island/RevealView.h"
#include "Island/ShelfItem.h"

namespace morphglass {
class Button;
class ImageView;
class Label;
class PanGestureRecognizer;
class ShapeView;
class Timer;
class WaveformView;
} // namespace morphglass

namespace dewmorph {

enum class ActivityKind : uint8_t { Call, Timer, Recording, Drive, Install, Shelf };

// Who is at the other end of a call, and what can be done about it.
struct CallDetails {
    std::string name;
    // Smaller, when it is not the same.
    std::string program{};
    // Of that person, or of the program.
    std::shared_ptr<const morphglass::Image> picture{};
    // Whether its program can be told that it is not taken. It is only silenced otherwise.
    bool canDecline = false;
    bool isMuted = false;
};

// What it is, in a square: the receiver of a call, the ring of what is left of a timer, the red dot of a
// video, a disk, or the ring of what is installed, or the last thing of the shelf.
class ActivityMark final : public morphglass::View {
    public:
    // Without a color it has that of its kind.
    static std::shared_ptr<ActivityMark>
    create(ActivityKind kind, double side, const std::optional<morphglass::Color> &color = {});

    // From 0 to 1.
    void setPart(double part);

    void setItem(const ShelfItem &item);

    private:
    std::shared_ptr<morphglass::ShapeView> arc_;
    std::shared_ptr<morphglass::ImageView> picture_;
};

// "4:59", or "1:04:59".
std::string passingText(double seconds);

// What lasts a while and is seen meanwhile, as in a phone's island: a call, a timer, a video of the screen, a
// disk that is plugged in, applications that are installed, or what was dropped on it. Its mark and its time
// are at the ends of the pill, and its card has the buttons. It fills the island.
class ActivityView final : public morphglass::View {
    public:
    // Idle when there is none: the card of the timer has the ones that can begin then.
    // A call rings until it is answered.
    enum class State : uint8_t { Idle, Running, Paused, Done, Ringing };
    enum class Mode : uint8_t { Hidden, Pill, Card };

    struct Handlers {
        // Without a time for the one that has ended, again.
        std::function<void(std::optional<double> seconds)> start{};
        // Or goes on with it.
        std::function<void()> pause{};
        std::function<void()> stop{};
        // The files of a disk.
        std::function<void()> open{};
        // One of the shelf, with a press that goes on, or without it.
        std::function<void(size_t index)> drag{};
        std::function<void(size_t index)> look{};
        // A call that rings.
        std::function<void(bool isTaken)> answer{};
        // The microphone, for everybody.
        std::function<void(bool isMuted)> mute{};
        // Of a call, for its waveform.
        std::function<SoundLevels::Levels()> levels{};
    };

    static constexpr size_t mostItems = 12;

    static constexpr lightmorph::Size cardSize{326, 84};

    static std::shared_ptr<ActivityView> create(ActivityKind kind, Handlers handlers);

    ActivityKind kind() const {
        return kind_;
    }

    State state() const {
        return state_;
    }

    void setState(State state);

    void show(double seconds, double part = 1);

    // It is paused while it is ejected.
    void setDrive(Drive drive);

    const Drive &drive() const {
        return drive_;
    }

    // What is being done, and how much of it is, from 0 to 1.
    void setStep(const std::string &title, const std::string &step, double progress);

    void setCall(const CallDetails &call, State state);

    const CallDetails &call() const {
        return call_;
    }

    // The last ones are seen in the pill, which says so for a moment when there is a new one.
    void setItems(const std::vector<ShelfItem> &items);

    // Of its card.
    lightmorph::Size size() const;

    void setMode(Mode mode);

    Mode mode() const {
        return mode_;
    }

    // As it is written in the card.
    const std::string &time() const;

    // The ones of its state, from the left.
    std::vector<std::shared_ptr<morphglass::Button>> buttons() const;

    protected:
    void layoutSubviews() override;

    private:
    ActivityView() = default;

    void drag(morphglass::PanGestureRecognizer &gesture);

    void addButton(
        const char *title,
        const char *symbol,
        const char *name,
        bool isColored,
        lightmorph::Rect frame,
        std::vector<State> states,
        std::function<void()> action
    );

    struct Item {
        std::shared_ptr<morphglass::Button> button;
        std::vector<State> states;
    };

    ActivityKind kind_ = ActivityKind::Timer;
    State state_ = State::Idle;
    Mode mode_ = Mode::Hidden;
    Drive drive_;
    std::string title_;
    std::shared_ptr<ActivityMark> pillMark_;
    std::shared_ptr<morphglass::Label> pillTime_;
    std::shared_ptr<RevealView> pillHolder_;
    std::shared_ptr<morphglass::View> card_;
    // Of what is installed.
    std::shared_ptr<ActivityMark> cardMark_;
    std::shared_ptr<morphglass::Label> name_;
    std::shared_ptr<morphglass::Label> time_;
    std::shared_ptr<RevealView> cardHolder_;
    std::vector<Item> items_;
    CallDetails call_;
    std::shared_ptr<morphglass::ImageView> face_;
    std::shared_ptr<morphglass::WaveformView> waveform_;
    Handlers shelf_;
    std::vector<std::shared_ptr<morphglass::Button>> tiles_;
    std::shared_ptr<morphglass::ImageView> check_;
    std::shared_ptr<morphglass::Timer> checking_;
};

} // namespace dewmorph
