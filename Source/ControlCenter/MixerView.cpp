//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "ControlCenter/MixerView.h"
#include "Applications/ApplicationIcon.h"
#include "Language/Language.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ControlTile/ControlSlider.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>

namespace dewmorph {
namespace {

using namespace morphglass;

constexpr lightmorph::Size sliderSize{58, 150};
constexpr double gap = 14;
// A slider grows a little at its ends, and nothing may cut it.
constexpr double room = 8;
constexpr double muteSide = 26;
constexpr double muteGap = 8;
constexpr double muteSymbol = 12;
constexpr double nameSize = 11;
constexpr double nameHeight = 15;
constexpr double nameGap = 3;
constexpr double fade = 0.25;

constexpr const char *outputId = "output";
constexpr const char *inputId = "input";

} // namespace

std::shared_ptr<MixerView> MixerView::create(SetVolume setVolume, SetMuted setMuted) {
    const auto mixer = std::make_shared<MixerView>();
    mixer->setVolume_ = std::move(setVolume);
    mixer->setMuted_ = std::move(setMuted);
    mixer->scroll_ = std::make_shared<ScrollView>();
    mixer->scroll_->setShowsHorizontalScrollIndicator(false);
    mixer->addSubview(mixer->scroll_);
    return mixer;
}

const MixerView::Column *MixerView::column(const std::string &id) const {
    const auto found = std::ranges::find(columns_, id, &Column::id);
    return found == columns_.end() ? nullptr : &*found;
}

std::shared_ptr<ControlSlider> MixerView::slider(const std::string &id) const {
    const Column *found = column(id);
    return found ? found->slider : nullptr;
}

std::shared_ptr<Button> MixerView::muteButton(const std::string &id) const {
    const Column *found = column(id);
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
    std::vector<Column> columns;
    for (const auto &[id, stream] : wanted) {
        const auto before = std::ranges::find(columns_, id, &Column::id);
        columns.push_back(before != columns_.end() ? std::move(*before) : makeColumn(id, stream));
        update(columns.back(), stream);
    }
    // Those that stay were taken out of it.
    for (const Column &gone : columns_) {
        if (gone.slider) {
            for (const std::shared_ptr<View> &part :
                 std::initializer_list<std::shared_ptr<View>>{gone.slider, gone.mute, gone.name}) {
                part->removeFromSuperview();
            }
        }
    }
    columns_ = std::move(columns);
    setNeedsLayout();
}

MixerView::Column MixerView::makeColumn(const std::string &id, const AudioStream &stream) {
    Column column{.id = id, .stream = stream};
    const bool isInput = id == inputId;
    column.slider = ControlSlider::create(isInput ? "mic.fill" : "speaker.fill", stream.name);
    if (id != outputId && !isInput) {
        const auto icon = applicationIcon(stream.iconNames);
        if (icon) {
            column.slider->setImage(icon);
        } else {
            column.slider->setSymbol("waveform");
        }
    }
    const auto self = [weak = std::weak_ptr(std::static_pointer_cast<MixerView>(shared_from_this()))] {
        return weak.lock();
    };
    column.slider->addAction(
        [self, id, weak = std::weak_ptr(column.slider)](const auto &) {
            const auto mixer = self();
            const auto slider = weak.lock();
            if (const Column *changed = mixer && slider ? mixer->column(id) : nullptr) {
                mixer->setVolume_(changed->stream.nodes, slider->value());
            }
        },
        ControlEvent::ValueChanged
    );
    column.mute = std::make_shared<Button>();
    column.mute->addAction(
        [self, id](const auto &) {
            const auto mixer = self();
            if (const Column *changed = mixer ? mixer->column(id) : nullptr) {
                mixer->setMuted_(changed->stream.nodes, !changed->stream.muted);
            }
        },
        ControlEvent::TouchUpInside
    );
    column.name = std::make_shared<Label>();
    column.name->setFont(Font::systemFont(nameSize));
    column.name->setTextColor(Color::secondaryLabel());
    column.name->setTextAlignment(TextAlignment::Center);
    column.name->setUserInteractionEnabled(false);
    for (const std::shared_ptr<View> &part :
         std::initializer_list<std::shared_ptr<View>>{column.slider, column.mute, column.name}) {
        part->setAlpha(0);
        scroll_->addSubview(part);
        View::animate(window() ? fade : 0, [&] { part->setAlpha(1); });
    }
    return column;
}

void MixerView::update(Column &column, const AudioStream &stream) {
    column.stream = stream;
    column.slider->setTitle(tr("Volume of ") + stream.name);
    column.slider->setValue(static_cast<float>(heardVolume(stream)), true);
    column.name->setText(stream.name);
    ButtonConfiguration mute;
    mute.image = Image::systemNamed(
        column.id == inputId ? "mic.fill"
        : stream.muted       ? "speaker.slash.fill"
                             : "speaker.wave.3.fill",
        ImageSymbolConfiguration::withPointSize(muteSymbol)
    );
    mute.foregroundColor = stream.muted ? Color::white() : Color::secondaryLabel();
    mute.backgroundColor = stream.muted ? Color::systemRed() : Color::label().withAlphaComponent(0.1F);
    mute.cornerRadius = muteSide / 2;
    mute.contentInsets = {};
    column.mute->setConfiguration(mute);
    column.mute->setAccessibilityLabel((stream.muted ? tr("Unmute ") : tr("Mute ")) + stream.name);
}

lightmorph::Size MixerView::sizeThatFits(lightmorph::Size available) const {
    return {available.width, 2 * room + sliderSize.height + muteGap + muteSide + nameGap + nameHeight};
}

void MixerView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    scroll_->setFrame({0, 0, size.width, size.height});
    const auto count = static_cast<double>(columns_.size());
    const double whole = count * sliderSize.width + std::max(0.0, count - 1) * gap;
    scroll_->setContentSize({std::max(size.width, whole + 2 * gap), size.height});
    double left = std::max(gap, (size.width - whole) / 2);
    for (const Column &each : columns_) {
        // Its frame is not its own while it is pulled.
        each.slider->setBounds({0, 0, sliderSize.width, sliderSize.height});
        each.slider->setCenter({left + sliderSize.width / 2, room + sliderSize.height / 2});
        const double mute = room + sliderSize.height + muteGap;
        each.mute->setFrame({left + (sliderSize.width - muteSide) / 2, mute, muteSide, muteSide});
        each.name->setFrame(
            {left - gap / 2 + 1, mute + muteSide + nameGap, sliderSize.width + gap - 2, nameHeight}
        );
        left += sliderSize.width + gap;
    }
}

} // namespace dewmorph
