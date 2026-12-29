//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Island/IslandView.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include <algorithm>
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
static_assert(2 * margin + (1 + mostApplications) * rowHeight < IslandView::largestSize.height);
static_assert(MediaView::tallestCard < IslandView::largestSize.height);

// Of a notice, whose words end at the same distance from the edge.
constexpr double noticeInset = 20;
constexpr double noticeSymbol = 18;
constexpr double noticeSize = 13;

constexpr double closingDelay = 1.5;
// There is more to read.
constexpr double songDelay = 3;
// What the wheel moves before it counts.
constexpr double turnDistance = 12;

bool isOpen(IslandView::Stage stage) {
    return stage != IslandView::Stage::Rest && stage != IslandView::Stage::Media;
}

// Whether something in the view follows the pointer.
bool isHeld(const std::shared_ptr<View> &view) {
    const auto control = std::dynamic_pointer_cast<Control>(view);
    return (control && control->isTracking()) || std::ranges::any_of(view->subviews(), isHeld);
}

// Black, which lets the desktop through toward the bottom edge while it is open.
Gradient backgroundFor(IslandView::Stage stage, double height) {
    const bool open = isOpen(stage);
    const double fade = std::min(62 / height, 0.6);
    return Gradient::linear(
        {{Color::black(), open ? 1 - fade : 0}, {Color::black().withAlphaComponent(open ? 0.45 : 1), 1}}
    );
}

} // namespace

std::shared_ptr<IslandView> IslandView::create(
    std::function<void()> resize,
    VolumeHandler setVolume,
    std::function<void(double level)> setLight,
    MediaActions media
) {
    std::shared_ptr<IslandView> island(new IslandView());
    island->resize_ = std::move(resize);
    island->setVolume_ = std::move(setVolume);
    island->setLight_ = std::move(setLight);
    island->presentedSize_ = restingSize;
    island->actions_ = std::make_shared<MediaActions>(std::move(media));
    island->actions_->setVolume = [weak = std::weak_ptr(island)](double volume) {
        if (const auto self = weak.lock(); self && self->audio_.output) {
            self->setVolume_(self->audio_.output->nodes, volume);
        }
    };
    island->setCornerConfiguration(CornerConfiguration::capsule(cornerRadius));
    island->setClipsToBounds(true);

    island->background_ = GradientView::create(backgroundFor(Stage::Rest, restingSize.height));
    island->addSubview(island->background_);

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
    island->noticeText_->setFrame({noticeInset, 0, openWidth - 2 * noticeInset, rowHeight});
    notice->addSubview(island->noticeIcon_);
    notice->addSubview(island->noticeText_);
    island->notice_ = RevealView::create(notice);
    notice->setFrame({0, 0, openWidth, rowHeight});
    island->notice_->setFrame({0, margin, openWidth, rowHeight});
    island->notice_->setUserInteractionEnabled(false);
    island->volumes_->addSubview(island->notice_);
    island->players_ = std::make_shared<View>();
    island->addSubview(island->players_);

    island->rim_ = ShapeView::create(Shape::roundedRectangle(cornerRadius), std::nullopt);
    island->rim_->setStroke(
        Gradient::linear(
            {{Color::white().withAlphaComponent(0.06), 0},
             {Color::white().withAlphaComponent(0.1), 0.6},
             {Color::white().withAlphaComponent(0.55), 1}}
        )
    );
    StrokeStyle line;
    line.isInside = true;
    island->rim_->setStrokeStyle(line);
    island->rim_->setUserInteractionEnabled(false);
    island->rim_->setAlpha(0);
    island->addSubview(island->rim_);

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

lightmorph::Size IslandView::size() const {
    if (stage_ == Stage::Rest) {
        return restingSize;
    }
    if (stage_ == Stage::Media) {
        return MediaView::pillSize;
    }
    if (stage_ == Stage::Song) {
        return MediaView::songSize;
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
        previous.input->muted != audio_.input->muted) {
        const bool isMuted = audio_.input->muted;
        showNotice("mic.fill", isMuted ? "Microphone Off" : "Microphone On", isMuted);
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
    if (isNext && !isShown && (!isOpen(stage_) || stage_ == Stage::Song)) {
        present(Stage::Song);
        closeLater();
        return;
    }
    present(stage_);
}

void IslandView::showLight(double level) {
    const AudioStream stream{.name = "Brightness", .volume = level};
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

void IslandView::showNotice(const char *symbol, std::string text, bool isRed) {
    const auto color = isRed ? Color::systemRed() : Color::white();
    noticeIcon_->setImage(Image::systemNamed(symbol));
    noticeIcon_->setTintColor(isRed ? color : color.withAlphaComponent(0.65));
    noticeText_->setText(std::move(text));
    noticeText_->setTextColor(color);
    if (stage_ != Stage::Card) {
        present(Stage::Notice);
        closeLater();
    }
}

const std::string &IslandView::notice() const {
    return noticeText_->text();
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
    stage = available(stage);
    stage_ = stage;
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
    const lightmorph::Size size = this->size();
    if (size == presentedSize_) {
        return;
    }
    presentedSize_ = size;
    const auto change = [&] {
        resize_();
        background_->setGradient(backgroundFor(stage, size.height));
        rim_->setAlpha(isOpen(stage) ? 1 : 0);
        if (current_) {
            current_->morph();
        }
    };
    if (traitCollection().accessibilityReduceMotion) {
        change();
        return;
    }
    const AnimationOptions options(AnimationCurve::EaseInOut, 1, false, false, false, true);
    View::animateSpring(0.45, 0.2, 0, 0, options, change);
}

void IslandView::hover(HoverGestureRecognizer &recognizer) {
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
            closeLater();
            break;
        default:
            break;
    }
}

void IslandView::press() {
    if (!isOpen(stage_) || stage_ == Stage::Song) {
        present(current_ ? Stage::Card : Stage::Applications);
        closeLater();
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
    const size_t pages = media_.size() + (isOpen(stage_) && audio_.output ? 1 : 0);
    if (pages < 2 || (isOpen(stage_) && stage_ != Stage::Card && stage_ != Stage::Applications)) {
        return;
    }
    const auto shown = std::ranges::find(media_, current_) - media_.begin();
    const size_t page = stage_ == Stage::Applications ? media_.size() : static_cast<size_t>(shown);
    const size_t next = (page + (forward ? 1 : pages - 1)) % pages;
    if (next < media_.size()) {
        current_ = media_[next];
    }
    present(next == media_.size() ? Stage::Applications : isOpen(stage_) ? Stage::Card : Stage::Media);
    closeLater();
}

IslandView::Stage IslandView::available(Stage stage) const {
    const bool can = stage == Stage::Card                              ? current_ != nullptr
                     : stage == Stage::Song                            ? current_ && current_->item().recent
                     : stage == Stage::Light || stage == Stage::Notice ? true
                                                                       : isOpen(stage) && audio_.output;
    if (can) {
        return stage;
    }
    return current_ && current_->item().recent ? Stage::Media : Stage::Rest;
}

void IslandView::closeLater() {
    if (closing_) {
        closing_->invalidate();
        closing_.reset();
    }
    const auto window = this->window();
    if (!isOpen(stage_) || !window) {
        return;
    }
    closing_ = Timer::create(
        stage_ == Stage::Song ? songDelay : closingDelay, false, [weak = weak_from_this()](Timer &) {
            const auto self = std::static_pointer_cast<IslandView>(weak.lock());
            if (!self) {
                return;
            }
            if (isHeld(self)) {
                self->closeLater();
            } else if (!self->pointerInside_) {
                self->present(Stage::Rest);
            }
        }
    );
    window->eventDispatcher()->addTimer(closing_);
}

void IslandView::layoutSubviews() {
    View::layoutSubviews();
    // In each step of its springs, with the size it has then.
    const lightmorph::Size size = bounds().size;
    background_->setFrame(bounds());
    rim_->setFrame(bounds());
    players_->setFrame(bounds());
    for (const auto &media : media_) {
        media->setFrame(bounds());
    }
    // What it shows grows and shrinks with it, from its top edge.
    const double scale = size.width / openWidth;
    volumes_->setTransform(lightmorph::Transform3D::scale(scale, scale));
    volumes_->setCenter({size.width / 2, largestSize.height * scale / 2});
}

} // namespace dewmorph
