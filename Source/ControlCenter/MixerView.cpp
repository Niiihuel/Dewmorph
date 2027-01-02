//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "ControlCenter/MixerView.h"
#include "Appearance/Accent.h"
#include "Applications/ApplicationIcon.h"
#include "Language/Language.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Slider/Slider.h"
#include <algorithm>

namespace dewmorph {
namespace {

using namespace morphglass;

constexpr double lineHeight = 46;
// As far from the edges as the other rows of the menu.
constexpr double inset = 14;
constexpr double iconSide = 26;
constexpr double iconSymbol = 15;
constexpr double muteSide = 26;
constexpr double muteSymbol = 12;
constexpr double gap = 10;
constexpr double nameSize = 11;
constexpr double nameHeight = 15;
constexpr double nameTop = 4;
constexpr double sliderTop = 19;
constexpr double sliderHeight = 24;
constexpr double fade = 0.25;

constexpr const char *outputId = "output";
constexpr const char *inputId = "input";

} // namespace

std::shared_ptr<MixerView> MixerView::create(SetVolume setVolume, SetMuted setMuted) {
    const auto mixer = std::make_shared<MixerView>();
    mixer->setVolume_ = std::move(setVolume);
    mixer->setMuted_ = std::move(setMuted);
    return mixer;
}

const MixerView::Line *MixerView::line(const std::string &id) const {
    const auto found = std::ranges::find(lines_, id, &Line::id);
    return found == lines_.end() ? nullptr : &*found;
}

std::shared_ptr<Slider> MixerView::slider(const std::string &id) const {
    const Line *found = line(id);
    return found ? found->slider : nullptr;
}

std::shared_ptr<Button> MixerView::muteButton(const std::string &id) const {
    const Line *found = line(id);
    return found ? found->mute : nullptr;
}

void MixerView::setAudio(const AudioState &audio) {
    std::vector<std::pair<std::string, AudioStream>> wanted;
    if (audio.output) {
        wanted.emplace_back(outputId, *audio.output);
        wanted.back().second.name = tr("Output");
    }
    for (const AudioStream &each : audio.applications) {
        wanted.emplace_back("application " + each.name, each);
    }
    if (audio.input) {
        wanted.emplace_back(inputId, *audio.input);
    }
    std::vector<Line> lines;
    for (const auto &[id, stream] : wanted) {
        const auto before = std::ranges::find(lines_, id, &Line::id);
        lines.push_back(before != lines_.end() ? std::move(*before) : makeLine(id, stream));
        update(lines.back(), stream);
    }
    // Those that stay were taken out of it.
    for (const Line &gone : lines_) {
        if (gone.slider) {
            for (const std::shared_ptr<View> &part :
                 std::initializer_list<std::shared_ptr<View>>{gone.icon, gone.slider, gone.mute, gone.name}) {
                part->removeFromSuperview();
            }
        }
    }
    const bool isOther = lines.size() != lines_.size();
    lines_ = std::move(lines);
    if (isOther) {
        invalidateIntrinsicContentSize();
    }
    setNeedsLayout();
}

MixerView::Line MixerView::makeLine(const std::string &id, const AudioStream &stream) {
    Line line{.id = id, .stream = stream};
    const bool isInput = id == inputId;
    line.icon = std::make_shared<ImageView>();
    line.icon->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    line.icon->setTintColor(Color::label());
    line.icon->setUserInteractionEnabled(false);
    const auto icon = id == outputId || isInput ? nullptr : applicationIcon(stream.iconNames);
    line.icon->setImage(
        icon ? icon
             : Image::systemNamed(
                   isInput          ? "mic.fill"
                   : id == outputId ? "speaker.wave.3.fill"
                                    : "waveform",
                   ImageSymbolConfiguration::withPointSize(iconSymbol)
               )
    );
    line.hasPicture = icon != nullptr;
    line.slider = std::make_shared<Slider>();
    const auto self = [weak = std::weak_ptr(std::static_pointer_cast<MixerView>(shared_from_this()))] {
        return weak.lock();
    };
    line.slider->addAction(
        [self, id, weak = std::weak_ptr(line.slider)](const auto &) {
            const auto mixer = self();
            const auto slider = weak.lock();
            if (const Line *changed = mixer && slider ? mixer->line(id) : nullptr) {
                mixer->setVolume_(changed->stream.nodes, slider->value());
            }
        },
        ControlEvent::ValueChanged
    );
    line.mute = std::make_shared<Button>();
    line.mute->addAction(
        [self, id](const auto &) {
            const auto mixer = self();
            if (const Line *changed = mixer ? mixer->line(id) : nullptr) {
                mixer->setMuted_(changed->stream.nodes, !changed->stream.muted);
            }
        },
        ControlEvent::TouchUpInside
    );
    line.name = std::make_shared<Label>();
    line.name->setFont(Font::systemFont(nameSize));
    line.name->setTextColor(Color::secondaryLabel());
    line.name->setUserInteractionEnabled(false);
    for (const std::shared_ptr<View> &part :
         std::initializer_list<std::shared_ptr<View>>{line.icon, line.slider, line.mute, line.name}) {
        part->setAlpha(0);
        addSubview(part);
        View::animate(window() ? fade : 0, [&] { part->setAlpha(1); });
    }
    return line;
}

void MixerView::update(Line &line, const AudioStream &stream) {
    line.stream = stream;
    line.slider->setAccessibilityLabel(tr("Volume of ") + stream.name);
    line.slider->setMinimumTrackTintColor(accentColor());
    // The one that is dragged stays under the pointer.
    if (!line.slider->isTracking()) {
        line.slider->setValue(static_cast<float>(heardVolume(stream)), window() != nullptr);
    }
    line.name->setText(stream.name);
    ButtonConfiguration mute;
    mute.image = Image::systemNamed(
        line.id == inputId ? "mic.fill"
        : stream.muted       ? "speaker.slash.fill"
                             : "speaker.wave.3.fill",
        ImageSymbolConfiguration::withPointSize(muteSymbol)
    );
    mute.foregroundColor = stream.muted ? Color::white() : Color::secondaryLabel();
    mute.backgroundColor = stream.muted ? Color::systemRed() : Color::label().withAlphaComponent(0.1F);
    mute.cornerRadius = muteSide / 2;
    mute.contentInsets = {};
    line.mute->setConfiguration(mute);
    line.mute->setAccessibilityLabel((stream.muted ? tr("Unmute ") : tr("Mute ")) + stream.name);
}

lightmorph::Size MixerView::sizeThatFits(lightmorph::Size available) const {
    return {available.width, static_cast<double>(lines_.size()) * lineHeight};
}

void MixerView::layoutSubviews() {
    View::layoutSubviews();
    const double width = bounds().size.width;
    const double left = inset + iconSide + gap;
    const double right = width - inset - muteSide;
    double top = 0;
    for (const Line &each : lines_) {
        const double icon = each.hasPicture ? iconSide : iconSide - 4;
        each.icon->setFrame(
            {inset + (iconSide - icon) / 2, top + (lineHeight - icon) / 2, icon, icon}
        );
        each.name->setFrame({left, top + nameTop, std::max(0.0, right - gap - left), nameHeight});
        each.slider->setFrame({left, top + sliderTop, std::max(0.0, right - gap - left), sliderHeight});
        each.mute->setFrame({right, top + (lineHeight - muteSide) / 2, muteSide, muteSide});
        top += lineHeight;
    }
}

} // namespace dewmorph
