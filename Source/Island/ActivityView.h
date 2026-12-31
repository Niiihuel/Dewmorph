//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Drives/DriveService.h"
#include "Island/RevealView.h"

namespace morphglass {
class Button;
class Label;
class ShapeView;
} // namespace morphglass

namespace dewmorph {

enum class ActivityKind : uint8_t { Timer, Recording, Drive, Install };

// What it is, in a square: the ring of what is left of a timer, the red dot of a video, a disk, or the
// ring of what is installed.
class ActivityMark final : public morphglass::View {
    public:
    static std::shared_ptr<ActivityMark> create(ActivityKind kind, double side);

    // From 0 to 1.
    void setPart(double part);

    private:
    std::shared_ptr<morphglass::ShapeView> arc_;
};

// "4:59", or "1:04:59".
std::string passingText(double seconds);

// What lasts a while and is seen meanwhile, as in a phone's island: a timer, a video of the screen, a disk
// that is plugged in, or applications that are installed. Its mark and its time are at the ends of the pill,
// and its card has the buttons. It fills the island.
class ActivityView final : public morphglass::View {
    public:
    // Idle when there is none: the card of the timer has the ones that can begin then.
    enum class State : uint8_t { Idle, Running, Paused, Done };
    enum class Mode : uint8_t { Hidden, Pill, Card };

    struct Handlers {
        // Without a time for the one that has ended, again.
        std::function<void(std::optional<double> seconds)> start{};
        // Or goes on with it.
        std::function<void()> pause{};
        std::function<void()> stop{};
        // The files of a disk.
        std::function<void()> open{};
    };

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
};

} // namespace dewmorph
