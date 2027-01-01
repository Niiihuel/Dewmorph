//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Island/IslandView.h"
#include "Applications/ApplicationIcon.h"
#include "Battery/BatteryService.h"
#include "Status/StatusIcons.h"
#include "Language/Language.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr lightmorph::Size restingSize{124, 30};
constexpr double openWidth = VolumeRow::size.width;
constexpr double rowHeight = VolumeRow::size.height;
// Over the first row and under the last one.
constexpr double margin = 5;
constexpr double cornerRadius = 42;
// shortcut: the first five applications that sound; scroll the rows if more ever do at once.
constexpr size_t mostApplications = 5;
static_assert(IslandView::rowSize.height == 2 * margin + rowHeight);
static_assert(2 * margin + (1 + mostApplications) * rowHeight < IslandView::largestSize.height);
static_assert(MediaView::tallestCard < IslandView::largestSize.height);
static_assert(NewsView::size.width < IslandView::largestSize.width);

// As far from the pill as the iPhone has it.
constexpr double bubbleGap = 6;
constexpr double bubbleMark = 19;

constexpr double ringInterval = 7;
constexpr double longestRinging = 60;

// Of a notice, whose words end at the same distance from the edge.
constexpr double noticeInset = 20;
constexpr double noticeSymbol = 18;
constexpr double noticeSize = 13;

constexpr double closingDelay = 1.5;
// After the pointer leaves what it had opened.
constexpr double leavingDelay = 0.5;
// There is more to read.
constexpr double songDelay = 2.5;
// Its buttons are for a hand that comes from the plug.
constexpr double driveDelay = 6;
// It has a picture to look at.
constexpr double newsDelay = 3.5;
// A call that changes its microphone, or loses its network, is not over.
constexpr double callGrace = 4;
// Between the answer and the first sound.
constexpr double longestAnswering = 10;
// What the wheel moves before it counts.
constexpr double turnDistance = 12;
// How much larger it is under the pointer, for it to be seen that it opens.
constexpr double swollen = 1.06;

bool isOpen(IslandView::Stage stage) {
    return stage != IslandView::Stage::Rest && stage != IslandView::Stage::Media &&
           stage != IslandView::Stage::Activity;
}

// Whether something in the view follows the pointer.
bool isHeld(const std::shared_ptr<View> &view) {
    const auto control = std::dynamic_pointer_cast<Control>(view);
    return (control && control->isTracking()) || std::ranges::any_of(view->subviews(), isHeld);
}

} // namespace

std::shared_ptr<ShapeView> IslandView::makeRim(double cornerRadius) {
    const auto rim = ShapeView::create(Shape::roundedRectangle(cornerRadius), std::nullopt);
    // Only for it to end somewhere over what is as dark.
    rim->setStroke(Color::white().withAlphaComponent(0.12));
    StrokeStyle line;
    line.isInside = true;
    rim->setStrokeStyle(line);
    rim->setUserInteractionEnabled(false);
    return rim;
}

std::shared_ptr<IslandView> IslandView::create(
    std::function<void()> resize,
    VolumeHandler setVolume,
    std::function<void(double level)> setLight,
    MediaActions media,
    ActivityActions activities
) {
    std::shared_ptr<IslandView> island(new IslandView());
    island->resize_ = std::move(resize);
    island->setVolume_ = std::move(setVolume);
    island->setLight_ = std::move(setLight);
    island->presentedSize_ = restingSize;
    island->activityActions_ = std::move(activities);
    // One that goes on while the computer sleeps.
    island->now_ = [] {
        return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    };
    island->actions_ = std::make_shared<MediaActions>(std::move(media));
    island->actions_->setVolume = [weak = std::weak_ptr(island)](double volume) {
        if (const auto self = weak.lock(); self && self->audio_.output) {
            self->setVolume_(self->audio_.output->nodes, volume);
        }
    };
    island->setCornerConfiguration(CornerConfiguration::capsule(cornerRadius));
    island->setClipsToBounds(true);

    island->setBackgroundColor(Color::black());

    island->volumes_ = std::make_shared<View>();
    island->volumes_->setBounds({0, 0, openWidth, largestSize.height});
    island->addSubview(island->volumes_);
    const auto notice = std::make_shared<View>();
    island->noticeIcon_ = std::make_shared<ImageView>();
    island->noticeIcon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    island->noticeIcon_->setFrame({noticeInset, (rowHeight - noticeSymbol) / 2, noticeSymbol, noticeSymbol});
    island->noticeText_ = std::make_shared<Label>();
    island->noticeText_->setFont(Font::systemFont(noticeSize, FontWeight::Semibold));
    island->noticeText_->setTextAlignment(TextAlignment::Right);
    const double textStart = noticeInset + noticeSymbol + 8;
    island->noticeText_->setFrame({textStart, 0, openWidth - textStart - noticeInset, rowHeight});
    notice->addSubview(island->noticeIcon_);
    notice->addSubview(island->noticeText_);
    island->noticeValue_ = std::make_shared<Label>();
    island->noticeValue_->setFont(island->noticeText_->font());
    island->noticeValue_->setTextAlignment(TextAlignment::Right);
    notice->addSubview(island->noticeValue_);
    island->noticeBattery_ = BatteryIcon::create();
    island->noticeBattery_->setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
    island->noticeBattery_->setFrame(
        {openWidth - noticeInset - BatteryIcon::size.width,
         (rowHeight - BatteryIcon::size.height) / 2,
         BatteryIcon::size.width,
         BatteryIcon::size.height}
    );
    island->noticeBattery_->setHidden(true);
    notice->addSubview(island->noticeBattery_);
    island->notice_ = RevealView::create(notice);
    notice->setFrame({0, 0, openWidth, rowHeight});
    island->notice_->setFrame({0, margin, openWidth, rowHeight});
    island->notice_->setUserInteractionEnabled(false);
    island->volumes_->addSubview(island->notice_);
    island->news_ = NewsView::create();
    island->addSubview(island->news_);
    island->players_ = std::make_shared<View>();
    island->addSubview(island->players_);

    // They are its own.
    auto *self = island.get();
    const std::array usual{
        ActivityView::create(
            ActivityKind::Call,
            {.open =
                 [self] {
                     const auto call = self->heardCall_;
                     self->setSummoned(false);
                     self->present(Stage::Rest);
                     if (call) {
                         self->activityActions_.showCall(*call);
                     }
                 },
             .answer = [self](bool isTaken) { self->answer(isTaken); },
             .mute =
                 [self](bool isMuted) {
                     if (self->audio_.input) {
                         self->activityActions_.setMuted(self->audio_.input->nodes, isMuted);
                     }
                 },
             .levels = island->actions_->levels}
        ),
        ActivityView::create(
            ActivityKind::Timer,
            {.start = [self](
                          std::optional<double> seconds
                      ) { self->startTimer(seconds.value_or(self->timerLength_)); },
             .pause = [self] { self->pauseTimer(); },
             .stop = [self] { self->stopTimer(); }}
        ),
        ActivityView::create(
            ActivityKind::Recording, {.stop = [self] { self->activityActions_.stopRecording(); }}
        ),
        ActivityView::create(ActivityKind::Install, {}),
        ActivityView::create(
            ActivityKind::Shelf,
            {.stop =
                 [self] {
                     self->shelved_.clear();
                     self->updateShelf();
                 },
             .drag =
                 [self](size_t index) {
                     // It may be changed meanwhile.
                     const ShelfItem item = self->shelved_[index];
                     self->activityActions_.drag(item);
                 },
             .look =
                 [self](size_t index) {
                     const ShelfItem item = self->shelved_[index];
                     self->setSummoned(false);
                     self->present(Stage::Rest);
                     self->activityActions_.look(item);
                 }}
        )
    };
    island->bubble_ = std::make_shared<View>();
    island->bubble_->setBackgroundColor(Color::black());
    island->bubble_->setCornerConfiguration(CornerConfiguration::capsule());
    island->bubble_->setAlpha(0);
    const auto bubbleTap = std::make_shared<TapGestureRecognizer>();
    bubbleTap->addTarget(island, &IslandView::pressBubble);
    island->bubble_->addGestureRecognizer(bubbleTap);

    island->rim_ = makeRim(cornerRadius);
    island->rim_->setAlpha(0);
    island->addSubview(island->rim_);
    for (const auto &activity : usual) {
        island->add(activity);
    }

    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(island, &IslandView::hover);
    island->addGestureRecognizer(hover);
    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(island, &IslandView::press);
    island->addGestureRecognizer(tap);
    const auto wheel = std::make_shared<PanGestureRecognizer>();
    wheel->setAllowedScrollTypesMask(ScrollTypeMask::All);
    // It would take it from the distance.
    wheel->setHysteresis(0);
    // What drags is for the bars.
    wheel->setShouldReceive([](const PointerEvent &) { return false; });
    wheel->addTarget(island, &IslandView::scroll);
    island->addGestureRecognizer(wheel);
    return island;
}

void IslandView::add(std::shared_ptr<ActivityView> activity) {
    constexpr double inset = (restingSize.height - bubbleMark) / 2;
    const auto mark = ActivityMark::create(activity->kind(), bubbleMark);
    mark->setFrame({inset, inset, bubbleMark, bubbleMark});
    mark->setAlpha(0);
    bubble_->addSubview(mark);
    // The last disk is the one that the user has at hand.
    const auto place = std::min(firstDrive, std::ssize(activities_));
    bubbleMarks_.insert(bubbleMarks_.begin() + place, mark);
    activity->setFrame(bounds());
    // Under the rim.
    insertSubview(activity, subviews().size() - 1);
    activities_.insert(activities_.begin() + place, std::move(activity));
}

lightmorph::Size IslandView::size() const {
    if (stage_ == Stage::Rest) {
        return restingSize;
    }
    if (stage_ == Stage::Media || stage_ == Stage::Activity) {
        return MediaView::pillSize;
    }
    if (stage_ == Stage::ActivityCard) {
        return openActivity_->size();
    }
    if (stage_ == Stage::Song) {
        return MediaView::songSize;
    }
    if (stage_ == Stage::News) {
        return NewsView::size;
    }
    if (stage_ == Stage::Card) {
        return {MediaView::cardWidth, current_->cardHeight()};
    }
    const size_t rows = 1 + (stage_ == Stage::Applications ? applications_.size() : 0);
    return {openWidth, 2 * margin + static_cast<double>(rows) * rowHeight};
}

void IslandView::setAudio(AudioState audio, bool isShown) {
    const AudioState previous = std::exchange(audio_, std::move(audio));
    updateRows();
    updateCall();
    if (audio_.output) {
        for (const auto &media : media_) {
            media->setVolume(audio_.output->volume, audio_.output->muted);
        }
    }
    // Another output has a volume of its own, which nobody changed.
    const bool changed = previous.output && audio_.output && previous.output->nodes == audio_.output->nodes &&
                         (previous.output->muted != audio_.output->muted ||
                          std::abs(previous.output->volume - audio_.output->volume) > 1e-3);
    if (previous.input && audio_.input && previous.input->nodes == audio_.input->nodes &&
        previous.input->muted != audio_.input->muted &&
        // Its button says it.
        !(stage_ == Stage::ActivityCard && openActivity_ == call())) {
        const bool isMuted = audio_.input->muted;
        showNotice(
            "mic.fill",
            isMuted ? tr("Microphone Off") : tr("Microphone On"),
            isMuted ? std::optional(Color::systemRed()) : std::nullopt
        );
        return;
    }
    if (!changed || isShown) {
        // There may be other applications.
        present(stage_);
        return;
    }
    showVolume();
}

void IslandView::showVolume() {
    if (stage_ == Stage::Card) {
        current_->showVolume();
        present(Stage::Card);
    } else {
        present(pointerInside_ || stage_ == Stage::Applications ? Stage::Applications : Stage::Volume);
    }
    closeLater();
}

void IslandView::setMedia(const std::vector<MediaItem> &items, bool isShown) {
    const auto playing = [](const std::shared_ptr<MediaView> &media) { return media->item().playing; };
    const auto shown = current_;
    const std::string title = shown ? shown->item().title : "";
    const auto before = std::exchange(media_, {});
    bool starts = false;
    for (const MediaItem &item : items) {
        const auto known = std::ranges::find_if(before, [&](const auto &media) {
            return media->item().player == item.player;
        });
        const bool isNew = known == before.end();
        starts = starts || (media_.empty() && item.playing && (isNew || !playing(*known)));
        media_.push_back(isNew ? MediaView::create(item, actions_) : *known);
        if (isNew) {
            media_.back()->setFrame(bounds());
            players_->addSubview(media_.back());
            if (audio_.output) {
                media_.back()->setVolume(audio_.output->volume, audio_.output->muted);
            }
        } else {
            (*known)->setItem(item);
        }
    }
    for (const auto &media : before) {
        if (std::ranges::find(media_, media) == media_.end()) {
            media->removeFromSuperview();
        }
    }
    const bool isGone = std::ranges::find(media_, current_) == media_.end();
    // The one that starts takes the island, unless another is open.
    if (isGone || (stage_ != Stage::Card && (starts || !current_->item().recent))) {
        current_ = media_.empty() ? nullptr : media_.front();
    }
    // Not over what the user opened, nor for a player that takes the place of another.
    const bool isNext = current_ && current_ == shown && playing(current_) && !title.empty() &&
                        !current_->item().title.empty() && current_->item().title != title;
    // With its picture.
    isAnnouncing_ = isNext || (isAnnouncing_ && current_ && current_ == shown && playing(current_));
    if (isAnnouncing_ && !current_->item().awaitsArtwork) {
        isAnnouncing_ = false;
        if (isShown || (isOpen(stage_) && stage_ != Stage::Song)) {
            present(stage_);
            return;
        }
        present(Stage::Song);
        closeLater();
        return;
    }
    present(stage_);
}

void IslandView::showLight(double level) {
    const AudioStream stream{.name = tr("Brightness"), .volume = level};
    if (light_) {
        light_->setStream(stream);
    } else {
        light_ =
            VolumeRow::create(stream, VolumeRow::Kind::Light, [this](double level) { setLight_(level); });
        light_->setFrame({0, margin, openWidth, rowHeight});
        volumes_->addSubview(light_);
    }
    if (stage_ != Stage::Card) {
        present(Stage::Light);
        closeLater();
    }
}

void IslandView::showNotice(
    const char *symbol, std::string text, std::optional<Color> color, std::string value
) {
    if (isOffering_) {
        return;
    }
    noticeIcon_->setHidden(false);
    noticeBattery_->setHidden(true);
    noticeIcon_->setImage(Image::systemNamed(symbol));
    const bool hasValue = !value.empty();
    noticeIcon_->setTintColor(color.value_or(Color::white().withAlphaComponent(0.65)));
    noticeText_->setText(std::move(text));
    noticeText_->setTextColor(hasValue ? Color::white() : color.value_or(Color::white()));
    noticeText_->setTextAlignment(hasValue ? TextAlignment::Left : TextAlignment::Right);
    noticeValue_->setText(std::move(value));
    noticeValue_->setTextColor(color.value_or(Color::white().withAlphaComponent(0.65)));
    const double start = noticeInset + noticeSymbol + 8;
    const lightmorph::Rect words{start, 0, openWidth - start - noticeInset, rowHeight};
    noticeText_->setFrame(words);
    noticeValue_->setFrame(words);
    if (stage_ != Stage::Card) {
        present(Stage::Notice);
        closeLater();
    }
}

void IslandView::showBattery(const BatteryState &state, std::string text) {
    if (isOffering_) {
        return;
    }
    showNotice(
        "battery.100percent",
        std::move(text),
        batteryColor(state),
        std::to_string(std::lround(state.level * 100)) + "%"
    );
    noticeBattery_->setState(state);
    noticeIcon_->setHidden(true);
    noticeBattery_->setHidden(false);
    // It is after the number, and the words begin at the edge.
    const double end = noticeBattery_->frame().origin.x - 6;
    noticeText_->setFrame({noticeInset, 0, end - noticeInset, rowHeight});
    noticeValue_->setFrame({noticeInset, 0, end - noticeInset, rowHeight});
}

std::string IslandView::notice() const {
    const std::string &value = noticeValue_->text();
    return noticeText_->text() + (value.empty() ? "" : " " + value);
}

void IslandView::showNews(News news) {
    // Not over what the user opened, nor over a call.
    if (isOffering_ || stage_ == Stage::Card || stage_ == Stage::Applications ||
        stage_ == Stage::ActivityCard) {
        return;
    }
    news_->setNews(std::move(news));
    present(Stage::News);
    closeLater(newsDelay);
}

void IslandView::updateCall() {
    const auto found = callOf(audio_, heardCall_);
    if (!found) {
        if (heardCall_ && !callLost_) {
            callLost_ = now_();
        }
    } else {
        callLost_.reset();
        if (!heardCall_ || heardCall_->program != found->program) {
            callStart_ = now_();
            if (incoming_) {
                endRinging(true);
            } else if (taken_ && callStart_ - ringEnd_ > longestAnswering) {
                taken_.reset();
            }
        }
        heardCall_ = found;
    }
    showCall();
}

void IslandView::setIncoming(std::optional<IncomingCall> call) {
    if (!call) {
        if (incoming_) {
            // By its program, where it may have been answered.
            endRinging(true);
            settle();
        }
        return;
    }
    if (call == incoming_ || (!incoming_ && call->arrival == lastRingArrival_)) {
        return;
    }
    const bool isNew = !incoming_ || incoming_->arrival != call->arrival;
    if (isNew) {
        ringStart_ = now_();
        lastRingArrival_ = call->arrival;
    }
    incoming_ = std::move(call);
    showCall();
    settle();
}

void IslandView::endRinging(bool isTaken) {
    const auto call = std::exchange(incoming_, {});
    ringEnd_ = now_();
    // Another one may be going on since before.
    if (!heardCall_ || callStart_ >= ringStart_) {
        taken_ = isTaken ? call : std::nullopt;
    }
    showCall();
}

void IslandView::answer(bool isTaken) {
    if (const auto call = incoming_) {
        endRinging(isTaken);
        setSummoned(false);
        present(Stage::Rest);
        activityActions_.answer(*call, isTaken);
    }
}

void IslandView::showCall() {
    const auto &view = call();
    const auto before = view->state();
    if (incoming_) {
        const auto icon =
            incoming_->picture ? incoming_->picture : applicationIcon({incoming_->entry, incoming_->program});
        view->setCall(
            {.name = incoming_->caller,
             .program = incoming_->program,
             .picture = icon,
             .canDecline = !incoming_->decline.empty()},
            ActivityView::State::Ringing
        );
    } else if (heardCall_) {
        const std::string program = heardCall_->program.empty() ? tr("Call") : heardCall_->program;
        view->setCall(
            {.name = taken_ ? taken_->caller : program,
             .program = program,
             .picture = taken_ && taken_->picture ? taken_->picture : applicationIcon(heardCall_->names),
             .isMuted = audio_.input && audio_.input->muted},
            ActivityView::State::Running
        );
    } else if (before != ActivityView::State::Idle) {
        view->setState(ActivityView::State::Idle);
        if (openActivity_ == view) {
            const bool wasOpen = stage_ == Stage::ActivityCard;
            openActivity_ = timer();
            setSummoned(false);
            present(wasOpen ? Stage::Rest : stage_);
        } else {
            present(stage_);
        }
    }
    // Its time, which is not in what it was given.
    if (view->state() != ActivityView::State::Idle) {
        count();
    }
}

std::vector<std::shared_ptr<ActivityView>> IslandView::lasting() const {
    std::vector<std::shared_ptr<ActivityView>> all;
    std::ranges::copy_if(activities_, std::back_inserter(all), [](const auto &each) {
        return each->state() != ActivityView::State::Idle;
    });
    return all;
}

std::shared_ptr<ActivityView> IslandView::bubbleActivity() const {
    const auto all = lasting();
    // The pill has the first one when there is no song.
    const size_t index = stage_ == Stage::Activity ? 1 : 0;
    return !isOpen(stage_) && index < all.size() ? all[index] : nullptr;
}

lightmorph::Rect IslandView::bubbleFrame(const lightmorph::Rect &island) const {
    const double side = restingSize.height;
    // It comes out from under the end of the pill.
    const double out = bubbleActivity() ? bubbleGap : -side;
    return {island.origin.x + island.size.width + out, island.origin.y, side, side};
}

void IslandView::open(const std::shared_ptr<ActivityView> &activity) {
    openActivity_ = activity;
    present(Stage::ActivityCard);
    closeLater();
}

void IslandView::startTimer(double seconds) {
    stopTimer();
    timerLength_ = seconds;
    timerEnd_ = now_() + seconds;
    timer()->setState(ActivityView::State::Running);
    count();
    present(stage_);
}

void IslandView::pauseTimer() {
    const bool isPaused = timer()->state() == ActivityView::State::Paused;
    if (isPaused) {
        timerEnd_ = now_() + timerLeft_;
    } else {
        timerLeft_ = timerEnd_ - now_();
    }
    timer()->setState(isPaused ? ActivityView::State::Running : ActivityView::State::Paused);
    setSummoned(false);
    count();
}

void IslandView::stopTimer() {
    if (timer()->state() == ActivityView::State::Done) {
        activityActions_.ring(false);
    }
    timer()->setState(ActivityView::State::Idle);
    setSummoned(false);
    present(openActivity_ == timer() && stage_ == Stage::ActivityCard ? Stage::Rest : stage_);
}

void IslandView::showRecorded(std::shared_ptr<const Image> picture) {
    showNews(
        {.line = "● " + passingText(recorded_),
         .title = tr("Recording Saved"),
         .color = Color::systemRed(),
         .result = std::move(picture)}
    );
}

void IslandView::setRecording(bool isRecording) {
    if (!isRecording) {
        recorded_ = std::floor(now_() - recordingStart_);
    }
    recording()->setState(isRecording ? ActivityView::State::Running : ActivityView::State::Idle);
    recordingStart_ = now_();
    count();
    present(
        !isRecording && openActivity_ == recording() && stage_ == Stage::ActivityCard ? Stage::Rest : stage_
    );
}

void IslandView::setDrives(const std::vector<Drive> &drives) {
    const bool isFirst = !std::exchange(knowsDrives_, true);
    bool isOpenGone = false;
    for (size_t index = activities_.size(); index-- > size_t{firstDrive};) {
        const auto view = activities_[index];
        if (std::ranges::find(drives, view->drive().path, &Drive::path) != drives.end()) {
            continue;
        }
        isOpenGone = isOpenGone || view == openActivity_;
        view->removeFromSuperview();
        bubbleMarks_[index]->removeFromSuperview();
        activities_.erase(activities_.begin() + static_cast<std::ptrdiff_t>(index));
        bubbleMarks_.erase(bubbleMarks_.begin() + static_cast<std::ptrdiff_t>(index));
    }
    std::shared_ptr<ActivityView> added;
    for (const Drive &drive : drives) {
        const auto all = this->drives();
        const auto known =
            std::ranges::find(all, drive.path, [](const auto &view) { return view->drive().path; });
        if (known != all.end()) {
            (*known)->setDrive(drive);
            continue;
        }
        added = ActivityView::create(
            ActivityKind::Drive,
            {.stop = [this, path = drive.path] { activityActions_.ejectDrive(path); },
             .open =
                 [this, path = drive.path] {
                     activityActions_.openDrive(path);
                     setSummoned(false);
                     present(Stage::Rest);
                 }}
        );
        added->setDrive(drive);
        add(added);
    }
    if (isOpenGone) {
        openActivity_ = timer();
        setSummoned(false);
        if (stage_ == Stage::ActivityCard) {
            settle();
        }
    }
    // Not over what the user opened.
    if (added && !isFirst && stage_ != Stage::Card && stage_ != Stage::Applications &&
        stage_ != Stage::ActivityCard) {
        openActivity_ = added;
        present(Stage::ActivityCard);
        closeLater(driveDelay);
        return;
    }
    present(stage_);
}

void IslandView::setInstalling(const std::string &title, const std::string &step, double progress) {
    const auto &view = installation();
    if (title.empty()) {
        const bool wasOpen = openActivity_ == view && stage_ == Stage::ActivityCard;
        view->setState(ActivityView::State::Idle);
        openActivity_ = openActivity_ == view ? timer() : openActivity_;
        present(wasOpen ? Stage::Rest : stage_);
        return;
    }
    const bool isNew = view->state() == ActivityView::State::Idle;
    view->setStep(title, step, progress);
    bubbleMarks_[installationPlace]->setPart(progress);
    if (isNew && !isOpen(stage_)) {
        open(view);
    } else {
        present(stage_);
    }
}

void IslandView::setOffer(const std::string &text) {
    const bool wasOffering = std::exchange(isOffering_, !text.empty());
    if (isOffering_) {
        noticeIcon_->setHidden(false);
        noticeBattery_->setHidden(true);
        noticeIcon_->setImage(Image::systemNamed("plus.circle.fill"));
        noticeIcon_->setTintColor(Color::white());
        noticeText_->setText(text);
        noticeText_->setTextColor(Color::white());
        present(Stage::Notice);
    } else if (wasOffering) {
        settle();
    }
}

void IslandView::shelve(ShelfItem item) {
    const bool isThere =
        std::ranges::any_of(shelved_, [&](const ShelfItem &each) { return each.isSame(item); });
    if (isThere) {
        return;
    }
    if (shelved_.size() == ActivityView::mostItems) {
        showNotice("tray", tr("The Shelf Is Full"));
        return;
    }
    shelved_.push_back(std::move(item));
    updateShelf();
}

void IslandView::unshelve(const ShelfItem &item) {
    std::erase_if(shelved_, [&](const ShelfItem &each) { return each.isSame(item); });
    updateShelf();
}

void IslandView::updateShelf() {
    const auto &view = shelf();
    view->setItems(shelved_);
    if (!shelved_.empty()) {
        bubbleMarks_[shelfPlace]->setItem(shelved_.back());
        present(stage_);
        return;
    }
    if (openActivity_ == view) {
        const bool wasOpen = stage_ == Stage::ActivityCard;
        openActivity_ = timer();
        setSummoned(false);
        present(wasOpen ? Stage::Rest : stage_);
    } else {
        present(stage_);
    }
}

void IslandView::showEjected(bool isSafe) {
    // Whatever is open: the user waits for it with the disk in the hand.
    if (stage_ == Stage::Card) {
        present(Stage::Rest);
    }
    showNotice(
        "eject.fill",
        isSafe ? tr("Safe to Remove") : tr("Disk in Use"),
        isSafe ? std::nullopt : std::optional(Color::systemRed())
    );
}

void IslandView::setSummoned(bool isSummoned, const std::shared_ptr<ActivityView> &activity) {
    if (std::exchange(isSummoned_, isSummoned) == isSummoned) {
        return;
    }
    activityActions_.summoned(isSummoned);
    if (!isSummoned) {
        settle();
        return;
    }
    open(activity ? activity : timer());
    // One that is being ejected has none.
    if (const auto buttons = openActivity_->buttons(); !buttons.empty()) {
        window()->focusSystem().focus(buttons.front());
    }
}

void IslandView::count() {
    if (counting_) {
        counting_->invalidate();
        counting_.reset();
    }
    const double now = now_();
    std::optional<double> next;
    if (timer()->state() == ActivityView::State::Running && timerEnd_ <= now) {
        // From now, when the computer slept meanwhile.
        timerEnd_ = lastRing_ = now;
        timer()->setState(ActivityView::State::Done);
        timer()->show(0, 0);
        activityActions_.ring(true);
        settle();
    }
    if (timer()->state() == ActivityView::State::Running) {
        const double left = timerEnd_ - now;
        timer()->show(std::ceil(left), left / timerLength_);
        bubbleMarks_[timerPlace]->setPart(left / timerLength_);
        next = left - std::ceil(left) + 1;
    } else if (timer()->state() == ActivityView::State::Done) {
        if (now - timerEnd_ >= longestRinging) {
            stopTimer();
        } else {
            if (now - lastRing_ >= ringInterval) {
                lastRing_ = now;
                activityActions_.ring(true);
            }
            next = 1;
        }
    }
    if (incoming_) {
        if (now - ringStart_ >= longestCalling.count()) {
            endRinging(false);
            settle();
            // Which counted again.
            return;
        }
        next = std::min(next.value_or(1), 1.0);
    } else if (heardCall_) {
        if (callLost_ && now - *callLost_ >= callGrace) {
            heardCall_.reset();
            taken_.reset();
            callLost_.reset();
            showCall();
        } else {
            const double passed = std::max(0.0, now - callStart_);
            call()->show(std::floor(passed));
            next = std::min(next.value_or(1), std::floor(passed) + 1 - passed);
        }
    }
    if (recording()->state() == ActivityView::State::Running) {
        const double passed = std::max(0.0, now - recordingStart_);
        recording()->show(std::floor(passed));
        next = std::min(next.value_or(1), std::floor(passed) + 1 - passed);
    }
    const auto window = this->window();
    if (!next || !window) {
        return;
    }
    // A little later, not to find the same second.
    counting_ = Timer::create(*next + 0.005, false, [weak = weak_from_this()](Timer &) {
        if (const auto self = std::static_pointer_cast<IslandView>(weak.lock())) {
            self->count();
        }
    });
    window->eventDispatcher()->addTimer(counting_);
}

void IslandView::settle() {
    if (incoming_ || isSummoned_ || timer()->state() == ActivityView::State::Done) {
        if (incoming_) {
            openActivity_ = call();
        } else if (!isSummoned_) {
            openActivity_ = timer();
        }
        present(Stage::ActivityCard);
    } else {
        present(Stage::Rest);
    }
}

void IslandView::updateRows() {
    const auto handler = [this](std::vector<uint32_t> nodes) {
        return [this, nodes = std::move(nodes)](double volume) { setVolume_(nodes, volume); };
    };
    if (!audio_.output) {
        // The one there was goes on to close.
    } else if (output_ && output_->nodes() == audio_.output->nodes) {
        output_->setStream(*audio_.output);
    } else {
        if (output_) {
            output_->removeFromSuperview();
        }
        output_ = VolumeRow::create(*audio_.output, VolumeRow::Kind::Output, handler(audio_.output->nodes));
        output_->setFrame({0, margin, openWidth, rowHeight});
        volumes_->addSubview(output_);
        output_->setRevealed(stage_ == Stage::Volume || stage_ == Stage::Applications);
    }

    std::vector<std::shared_ptr<VolumeRow>> rows;
    for (const AudioStream &stream : audio_.applications) {
        if (rows.size() == mostApplications) {
            break;
        }
        const auto known = std::ranges::find_if(applications_, [&](const auto &row) {
            return row->name() == stream.name && row->nodes() == stream.nodes;
        });
        if (known != applications_.end()) {
            (*known)->setStream(stream);
            rows.push_back(*known);
        } else {
            rows.push_back(VolumeRow::create(stream, VolumeRow::Kind::Application, handler(stream.nodes)));
            volumes_->addSubview(rows.back());
        }
        rows.back()->setFrame(
            {0, margin + static_cast<double>(rows.size()) * rowHeight, openWidth, rowHeight}
        );
    }
    for (const auto &row : applications_) {
        if (std::ranges::find(rows, row) == rows.end()) {
            row->removeFromSuperview();
        }
    }
    applications_ = std::move(rows);
}

void IslandView::present(Stage stage) {
    // What is dragged has to know where it can go.
    stage = available(isOffering_ ? Stage::Notice : stage);
    stage_ = stage;
    if (actions_->listen) {
        actions_->listen(current_ && current_->item().playing ? current_->item().player : "");
    }
    if (actions_->hearCall) {
        const bool isSeen = stage == Stage::Activity && heardCall_ && !incoming_;
        actions_->hearCall(isSeen ? std::optional(heardCall_->node) : std::nullopt);
    }
    const bool showsVolumes = stage == Stage::Volume || stage == Stage::Applications;
    volumes_->setUserInteractionEnabled(showsVolumes || stage == Stage::Light);
    players_->setUserInteractionEnabled(stage == Stage::Card);
    if (output_) {
        output_->setRevealed(showsVolumes);
    }
    if (light_) {
        light_->setRevealed(stage == Stage::Light);
    }
    notice_->setRevealed(stage == Stage::Notice);
    news_->setRevealed(stage == Stage::News);
    const bool showsMedia = stage == Stage::Media || stage == Stage::Song || stage == Stage::Card;
    for (const auto &media : media_) {
        const bool isShown = media == current_ && showsMedia;
        media->setMode(
            !isShown               ? MediaView::Mode::Hidden
            : stage == Stage::Card ? MediaView::Mode::Card
            : stage == Stage::Song ? MediaView::Mode::Song
                                   : MediaView::Mode::Pill
        );
    }
    for (size_t index = 0; index < applications_.size(); ++index) {
        applications_[index]->setRevealed(
            stage == Stage::Applications,
            stage == Stage::Applications ? 0.05 * static_cast<double>(index + 1) : 0
        );
    }
    const auto beside = bubbleActivity();
    const auto all = lasting();
    for (const auto &activity : activities_) {
        const bool isOpened = stage == Stage::ActivityCard && activity == openActivity_;
        const bool isInPill = stage == Stage::Activity && activity == all.front();
        activity->setMode(
            isOpened   ? ActivityView::Mode::Card
            : isInPill ? ActivityView::Mode::Pill
                       : ActivityView::Mode::Hidden
        );
    }
    const lightmorph::Size size = this->size();
    if (size == presentedSize_ && beside == presentedBubble_) {
        return;
    }
    presentedSize_ = size;
    presentedBubble_ = beside;
    bubble_->setUserInteractionEnabled(beside != nullptr);
    const auto change = [&] {
        resize_();
        swell();
        rim_->setAlpha(isOpen(stage) ? 1 : 0);
        bubble_->setAlpha(beside ? 1 : 0);
        for (size_t index = 0; index < activities_.size(); ++index) {
            bubbleMarks_[index]->setAlpha(activities_[index] == beside ? 1 : 0);
        }
        if (current_) {
            current_->morph();
        }
    };
    if (traitCollection().accessibilityReduceMotion) {
        change();
        return;
    }
    const AnimationOptions options(AnimationCurve::EaseInOut, 1, false, false, false, true);
    // It opens with a bounce, and goes back to its place without one.
    isOpen(stage) ? View::animateSpring(0.45, 0.2, 0, 0, options, change)
                  : View::animateSpring(0.38, 0.05, 0, 0, options, change);
}

void IslandView::swell() {
    const bool isLarger = pointerInside_ && !isOpen(stage_) && !traitCollection().accessibilityReduceMotion;
    const double scale = isLarger ? swollen : 1;
    setTransform(lightmorph::Transform3D::scale(scale, scale));
}

void IslandView::hover(HoverGestureRecognizer &recognizer) {
    const bool wasInside = pointerInside_;
    switch (recognizer.state()) {
        case GestureState::Began:
            pointerInside_ = true;
            if (stage_ == Stage::Volume) {
                present(Stage::Applications);
            }
            break;
        case GestureState::Ended:
        case GestureState::Cancelled:
            pointerInside_ = false;
            closeLater(
                stage_ == Stage::Card || stage_ == Stage::Applications || stage_ == Stage::ActivityCard
                    ? std::optional(leavingDelay)
                    : std::nullopt
            );
            break;
        default:
            break;
    }
    if (pointerInside_ != wasInside) {
        const AnimationOptions options(AnimationCurve::EaseInOut, 1, false, false, false, true);
        View::animateSpring(0.35, 0.3, 0, 0, options, [this] { swell(); });
    }
}

void IslandView::press() {
    if (stage_ == Stage::Activity) {
        open(lasting().front());
    } else if (!isOpen(stage_) || stage_ == Stage::Song) {
        if (current_) {
            present(Stage::Card);
            closeLater();
        } else {
            activityActions_.search();
        }
    }
}

void IslandView::pressBubble() {
    if (const auto activity = bubbleActivity()) {
        open(activity);
    }
}

void IslandView::scroll(PanGestureRecognizer &recognizer) {
    if (recognizer.state() == GestureState::Began) {
        turned_ = false;
    }
    const auto moved = recognizer.translationInView(shared_from_this()).value_or(lightmorph::Point{});
    const double distance = std::abs(moved.x) > std::abs(moved.y) ? moved.x : moved.y;
    // One at a time, however far it goes.
    if (!turned_ && std::abs(distance) >= turnDistance) {
        turned_ = true;
        turn(distance < 0);
    }
}

void IslandView::turn(bool forward) {
    const bool wasOpen = isOpen(stage_);
    if (wasOpen && stage_ != Stage::Card && stage_ != Stage::Applications && stage_ != Stage::ActivityCard) {
        return;
    }
    std::vector<std::shared_ptr<View>> pages(media_.begin(), media_.end());
    if (wasOpen) {
        if (audio_.output) {
            pages.push_back(volumes_);
        }
        if (call()->state() != ActivityView::State::Idle) {
            pages.push_back(call());
        }
        pages.push_back(timer());
        if (recording()->state() != ActivityView::State::Idle) {
            pages.push_back(recording());
        }
        if (!shelved_.empty()) {
            pages.push_back(shelf());
        }
        std::ranges::copy(drives(), std::back_inserter(pages));
    }
    if (pages.size() < 2) {
        return;
    }
    const std::shared_ptr<View> shown = stage_ == Stage::Applications   ? volumes_
                                        : stage_ == Stage::ActivityCard ? std::shared_ptr<View>(openActivity_)
                                                                        : current_;
    const auto page = static_cast<size_t>(std::ranges::find(pages, shown) - pages.begin());
    const auto next = pages[(page + (forward ? 1 : pages.size() - 1)) % pages.size()];
    if (const auto activity = std::dynamic_pointer_cast<ActivityView>(next)) {
        open(activity);
        return;
    }
    if (next != volumes_) {
        current_ = std::static_pointer_cast<MediaView>(next);
    }
    present(next == volumes_ ? Stage::Applications : wasOpen ? Stage::Card : Stage::Media);
    closeLater();
}

IslandView::Stage IslandView::available(Stage stage) const {
    const bool isTold = stage == Stage::Light || stage == Stage::Notice || stage == Stage::News;
    const bool can = stage == Stage::Card           ? current_ != nullptr
                     : stage == Stage::ActivityCard ? openActivity_ != nullptr
                     : stage == Stage::Song         ? current_ && current_->item().recent
                     : isTold                       ? true
                                                    : isOpen(stage) && audio_.output;
    if (can) {
        return stage;
    }
    // A song that plays stays in the pill during a call, which has the circle then.
    const bool isHeard = current_ && current_->item().recent &&
                         (current_->item().playing || call()->state() == ActivityView::State::Idle);
    return isHeard ? Stage::Media
           // A disk may stay for days, and has only the circle.
           : lasting().empty() || lasting().front()->kind() == ActivityKind::Drive ? Stage::Rest
                                                                                   : Stage::Activity;
}

void IslandView::closeLater(std::optional<double> delay) {
    if (closing_) {
        closing_->invalidate();
        closing_.reset();
    }
    const auto window = this->window();
    if (!isOpen(stage_) || !window) {
        return;
    }
    closing_ = Timer::create(
        delay.value_or(stage_ == Stage::Song ? songDelay : closingDelay),
        false,
        [weak = weak_from_this()](Timer &) {
            const auto self = std::static_pointer_cast<IslandView>(weak.lock());
            if (!self) {
                return;
            }
            if (isHeld(self) || self->isOffering_) {
                self->closeLater();
            } else if (!self->pointerInside_) {
                self->settle();
            }
        }
    );
    window->eventDispatcher()->addTimer(closing_);
}

void IslandView::layoutSubviews() {
    View::layoutSubviews();
    // In each step of its springs, with the size it has then.
    const lightmorph::Size size = bounds().size;
    rim_->setFrame(bounds());
    news_->setFrame(bounds());
    players_->setFrame(bounds());
    for (const auto &media : media_) {
        media->setFrame(bounds());
    }
    for (const auto &activity : activities_) {
        activity->setFrame(bounds());
    }
    // What it shows grows and shrinks with it, from its top edge.
    const double scale = size.width / openWidth;
    volumes_->setTransform(lightmorph::Transform3D::scale(scale, scale));
    volumes_->setCenter({size.width / 2, largestSize.height * scale / 2});
}

} // namespace dewmorph
