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
constexpr double cornerRadius = 36;
// shortcut: the first five applications that sound; scroll the rows if more ever do at once.
constexpr size_t mostApplications = 5;
static_assert(2 * margin + (1 + mostApplications) * rowHeight < IslandView::largestSize.height);

constexpr double closingDelay = 1.5;

// Black, which lets the desktop through toward the bottom edge while it is open.
Gradient backgroundFor(IslandView::Stage stage, double height) {
    const bool open = stage != IslandView::Stage::Rest;
    const double fade = std::min(62 / height, 0.6);
    return Gradient::linear(
        {{Color::black(), open ? 1 - fade : 0},
         {Color::black().withAlphaComponent(open ? 0.45 : 1), 1}}
    );
}

} // namespace

std::shared_ptr<IslandView> IslandView::create(std::function<void()> resize, VolumeHandler setVolume) {
    std::shared_ptr<IslandView> island(new IslandView());
    island->resize_ = std::move(resize);
    island->setVolume_ = std::move(setVolume);
    island->presentedSize_ = restingSize;
    island->setCornerConfiguration(CornerConfiguration::capsule(cornerRadius));
    island->setClipsToBounds(true);

    island->background_ = GradientView::create(backgroundFor(Stage::Rest, restingSize.height));
    island->addSubview(island->background_);

    island->content_ = std::make_shared<View>();
    island->content_->setBounds({0, 0, openWidth, largestSize.height});
    island->addSubview(island->content_);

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
    return island;
}

lightmorph::Size IslandView::size() const {
    if (stage_ == Stage::Rest) {
        return restingSize;
    }
    const size_t rows = 1 + (stage_ == Stage::Applications ? applications_.size() : 0);
    return {openWidth, 2 * margin + static_cast<double>(rows) * rowHeight};
}

void IslandView::setAudio(AudioState audio) {
    const AudioState previous = std::exchange(audio_, std::move(audio));
    updateRows();
    if (!audio_.output) {
        present(Stage::Rest);
        return;
    }
    // Another output has a volume of its own, which nobody changed.
    const bool changed = previous.output && previous.output->nodes == audio_.output->nodes &&
                         (previous.output->muted != audio_.output->muted ||
                          std::abs(previous.output->volume - audio_.output->volume) > 1e-3);
    if (changed) {
        present(pointerInside_ ? Stage::Applications : std::max(stage_, Stage::Volume));
        closeLater();
    } else {
        // There may be other applications.
        present(stage_);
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
        output_ = VolumeRow::create(*audio_.output, true, handler(audio_.output->nodes));
        output_->setFrame({0, margin, openWidth, rowHeight});
        content_->addSubview(output_);
        output_->setRevealed(stage_ != Stage::Rest);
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
            rows.push_back(VolumeRow::create(stream, false, handler(stream.nodes)));
            content_->addSubview(rows.back());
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
    if (stage != Stage::Rest && !audio_.output) {
        stage = Stage::Rest;
    }
    stage_ = stage;
    if (output_) {
        output_->setRevealed(stage != Stage::Rest);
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
        rim_->setAlpha(stage == Stage::Rest ? 0 : 1);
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
            if (stage_ != Stage::Rest) {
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
    if (stage_ == Stage::Rest) {
        present(Stage::Applications);
        closeLater();
    }
}

void IslandView::closeLater() {
    if (timer_) {
        timer_->invalidate();
        timer_.reset();
    }
    const auto window = this->window();
    if (stage_ == Stage::Rest || !window) {
        return;
    }
    timer_ = Timer::create(closingDelay, false, [weak = weak_from_this()](Timer &) {
        const auto self = std::static_pointer_cast<IslandView>(weak.lock());
        if (!self) {
            return;
        }
        const auto isHeld = [](const auto &row) { return row && row->slider()->isTracking(); };
        if (isHeld(self->output_) || std::ranges::any_of(self->applications_, isHeld)) {
            self->closeLater();
        } else if (!self->pointerInside_) {
            self->present(Stage::Rest);
        }
    });
    window->eventDispatcher()->addTimer(timer_);
}

void IslandView::layoutSubviews() {
    View::layoutSubviews();
    // In each step of its springs, with the size it has then.
    const lightmorph::Size size = bounds().size;
    background_->setFrame(bounds());
    rim_->setFrame(bounds());
    // What it shows grows and shrinks with it, from its top edge.
    const double scale = size.width / openWidth;
    content_->setTransform(lightmorph::Transform3D::scale(scale, scale));
    content_->setCenter({size.width / 2, largestSize.height * scale / 2});
}

} // namespace dewmorph
