//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "ControlCenter/PanelContent.h"
#include "Applications/ApplicationIcon.h"
#include "ControlCenter/SliderRow.h"
#include "Language/Language.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"

namespace dewmorph {
namespace {

using namespace morphglass;

// Measured on macOS 27, from where the rows of the menu begin.
constexpr double sliderHeight = 22;
constexpr double sliderMiddle = 9;
// The ends of a slider are told from the edge of the menu.
constexpr double edge = 7;

constexpr double displayHeight = 106.5;
constexpr double togglesTop = 32.5;
constexpr lightmorph::Size toggleSize{138, 69};
constexpr double toggleStart = 2;
constexpr double toggleStep = 152;
constexpr double discSide = 36;
constexpr double discMiddle = 17;
constexpr double discSymbol = 17;
constexpr double toggleTitle = 47;
constexpr double toggleState = 61;
constexpr double smallText = 12;
constexpr double lineHeight = 16;
constexpr float offAlpha = 0.12F;

constexpr double mediaHeight = 65;
constexpr double pictureSide = 40;
constexpr double pictureRadius = 7;
constexpr double mediaText = 61;
constexpr double buttonSide = 30;
constexpr double playSymbol = 20;
constexpr double nextSymbol = 15;

std::shared_ptr<Label> makeLabel(FontWeight weight, Color color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(smallText, weight));
    label->setTextColor(std::move(color));
    label->setUserInteractionEnabled(false);
    return label;
}

} // namespace

std::shared_ptr<SliderContent> SliderContent::create(std::shared_ptr<SliderRow> slider) {
    const auto content = std::make_shared<SliderContent>();
    slider->setForForm({});
    content->addSubview(slider);
    content->slider_ = std::move(slider);
    return content;
}

lightmorph::Size SliderContent::sizeThatFits(lightmorph::Size available) const {
    return {available.width, sliderHeight};
}

void SliderContent::layoutSubviews() {
    View::layoutSubviews();
    const double height = slider_->sizeThatFits({}).height;
    slider_->setFrame({-edge, sliderMiddle - height / 2, bounds().size.width + 2 * edge, height});
}

std::shared_ptr<DisplayContent> DisplayContent::create(
    std::shared_ptr<SliderRow> slider,
    std::function<void(bool)> setDark,
    std::function<void(bool)> setNightShift
) {
    const auto content = std::make_shared<DisplayContent>();
    slider->setForForm({});
    content->addSubview(slider);
    content->slider_ = std::move(slider);
    content->dark_ = content->makeToggle(tr("Dark Mode"), "circle.righthalf.filled", std::move(setDark));
    content->night_ = content->makeToggle(tr("Night Shift"), "sun.horizon.fill", std::move(setNightShift));
    return content;
}

DisplayContent::Toggle
DisplayContent::makeToggle(const char *title, const char *symbol, std::function<void(bool)> changed) {
    Toggle toggle{
        .button = std::make_shared<Button>(),
        .disc = std::make_shared<View>(),
        .symbol = std::make_shared<ImageView>(
            Image::systemNamed(symbol, ImageSymbolConfiguration::withPointSize(discSymbol))
        ),
        .title = makeLabel(FontWeight::Semibold, Color::label()),
        .state = makeLabel(FontWeight::Regular, Color::secondaryLabel()),
        .isOn = std::make_shared<bool>(false)
    };
    toggle.button->setAccessibilityLabel(title);
    toggle.button->addAction(
        [changed = std::move(changed), isOn = toggle.isOn](const auto &) { changed(!*isOn); },
        ControlEvent::TouchUpInside
    );
    toggle.disc->layer()->setCornerRadius(discSide / 2);
    toggle.disc->setUserInteractionEnabled(false);
    toggle.symbol->setContentGravity(lightmorph::ContentGravity::Center);
    toggle.symbol->setFrame({0, 0, discSide, discSide});
    toggle.disc->addSubview(toggle.symbol);
    toggle.title->setText(title);
    for (const auto &label : {toggle.title, toggle.state}) {
        label->setTextAlignment(TextAlignment::Center);
    }
    toggle.button->addSubview(toggle.disc);
    toggle.button->addSubview(toggle.title);
    toggle.button->addSubview(toggle.state);
    addSubview(toggle.button);
    return toggle;
}

void DisplayContent::set(const Toggle &toggle, std::optional<bool> isOn) {
    *toggle.isOn = isOn.value_or(false);
    toggle.button->setEnabled(isOn.has_value());
    toggle.button->setAlpha(isOn ? 1 : 0.4F);
    toggle.disc->setBackgroundColor(
        *toggle.isOn ? Color::label() : Color::label().withAlphaComponent(offAlpha)
    );
    toggle.symbol->setTintColor(*toggle.isOn ? Color::systemBackground() : Color::label());
    toggle.state->setText(*toggle.isOn ? tr("On") : tr("Off"));
    toggle.button->setAccessibilityValue(toggle.state->text());
}

void DisplayContent::setDark(std::optional<bool> isOn) {
    set(dark_, isOn);
}

void DisplayContent::setNightShift(std::optional<bool> isOn) {
    set(night_, isOn);
}

lightmorph::Size DisplayContent::sizeThatFits(lightmorph::Size available) const {
    return {available.width, displayHeight};
}

void DisplayContent::layoutSubviews() {
    SliderContent::layoutSubviews();
    double x = toggleStart;
    for (const Toggle *toggle : {&dark_, &night_}) {
        toggle->button->setFrame({x, togglesTop, toggleSize.width, toggleSize.height});
        toggle->disc->setFrame(
            {(toggleSize.width - discSide) / 2, discMiddle - discSide / 2, discSide, discSide}
        );
        toggle->title->setFrame({0, toggleTitle - lineHeight / 2, toggleSize.width, lineHeight});
        toggle->state->setFrame({0, toggleState - lineHeight / 2, toggleSize.width, lineHeight});
        x += toggleStep;
    }
}

std::shared_ptr<MediaContent> MediaContent::create(std::shared_ptr<const MediaActions> actions) {
    const auto content = std::make_shared<MediaContent>();
    content->actions_ = std::move(actions);
    content->picture_ = std::make_shared<ImageView>();
    content->picture_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    content->picture_->setClipsToBounds(true);
    content->picture_->layer()->setCornerRadius(pictureRadius);
    content->addSubview(content->picture_);
    content->title_ = makeLabel(FontWeight::Semibold, Color::label());
    content->artist_ = makeLabel(FontWeight::Regular, Color::secondaryLabel());
    content->addSubview(content->title_);
    content->addSubview(content->artist_);
    const auto button = [&](auto act) {
        const auto button = std::make_shared<Button>();
        button->setTintColor(Color::label());
        button->addAction(
            [weak = std::weak_ptr(content), act](const auto &) {
                if (const auto content = weak.lock(); content && content->item_) {
                    act(*content->actions_, *content->item_);
                }
            },
            ControlEvent::TouchUpInside
        );
        content->addSubview(button);
        return button;
    };
    content->play_ = button([](const MediaActions &actions, const MediaItem &item) {
        actions.setPlaying(item.player, !item.playing);
    });
    content->next_ =
        button([](const MediaActions &actions, const MediaItem &item) { actions.skip(item.player, true); });
    content->next_->setImage(
        Image::systemNamed("forward.fill", ImageSymbolConfiguration::withPointSize(nextSymbol))
    );
    content->next_->setAccessibilityLabel(tr("Next"));
    content->setItem({});
    return content;
}

void MediaContent::setItem(const std::optional<MediaItem> &item) {
    item_ = item;
    const bool isPlaying = item && item->playing;
    picture_->setImage(
        !item           ? nullptr
        : item->artwork ? item->artwork->image
                        : applicationIcon(item->iconNames)
    );
    picture_->setBackgroundColor(
        picture_->image() ? Color::clear() : Color::label().withAlphaComponent(offAlpha / 2)
    );
    title_->setText(item ? item->title : tr("Not Playing"));
    artist_->setText(item ? item->artist : "");
    play_->setImage(
        Image::systemNamed(
            isPlaying ? "pause.fill" : "play.fill", ImageSymbolConfiguration::withPointSize(playSymbol)
        )
    );
    play_->setAccessibilityLabel(isPlaying ? tr("Pause") : tr("Play"));
    // The kit's own look of one that is off is lost on dark glass.
    const auto set = [](Button &button, bool isOn) {
        button.setUserInteractionEnabled(isOn);
        button.setAlpha(isOn ? 1 : 0.45F);
    };
    set(*play_, item.has_value());
    set(*next_, item && item->canGoNext);
    setNeedsLayout();
}

lightmorph::Size MediaContent::sizeThatFits(lightmorph::Size available) const {
    return {available.width, mediaHeight};
}

void MediaContent::layoutSubviews() {
    View::layoutSubviews();
    const double middle = mediaHeight / 2;
    const double width = bounds().size.width;
    picture_->setFrame({edge, middle - pictureSide / 2, pictureSide, pictureSide});
    next_->setFrame({width - edge - buttonSide, middle - buttonSide / 2, buttonSide, buttonSide});
    play_->setFrame({width - edge - 2 * buttonSide, middle - buttonSide / 2, buttonSide, buttonSide});
    const double room = play_->frame().origin.x - edge - mediaText;
    const bool isAlone = artist_->text().empty();
    title_->setFrame({mediaText, isAlone ? middle - lineHeight / 2 : middle - lineHeight, room, lineHeight});
    artist_->setFrame({mediaText, middle, room, lineHeight});
}

} // namespace dewmorph
