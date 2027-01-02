//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Notifications/NotificationCard.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include "Windows/ScreenPicture.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double ringInset = 3;

constexpr double margin = 10;
constexpr double imageSide = 38;
constexpr double imageRadius = 8;
constexpr double fallbackSymbol = 20;
constexpr double textStart = margin + imageSide + margin;
constexpr double textWidth = NotificationCard::width - textStart - margin;
constexpr double textSize = 13;
constexpr size_t mostLines = 4;
constexpr double buttonHeight = 28;
// The others are in the notification center.
constexpr size_t mostButtons = 3;
constexpr double closeSide = 20;
constexpr double closeSymbol = 9;
constexpr double closeInset = 5;
// How much narrower each one of a pile is than the one before it, at each side.
constexpr double pileInset = 14;

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, Color color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    return label;
}

auto filled(Color color) {
    return [color](const std::shared_ptr<Button> &button) {
        auto configuration = *button->configuration();
        configuration.backgroundColor = button->isHighlighted() ? Color::tertiarySystemFill() : color;
        button->setConfiguration(configuration);
    };
}

// Its ring is inside of it, since what it is on cuts what goes out of its edges.
class Capsule final : public Button {
    public:
    std::optional<FocusEffect> focusEffect() const override {
        auto effect = Button::focusEffect();
        effect->rect = {
            ringInset, ringInset, bounds().size.width - 2 * ringInset, bounds().size.height - 2 * ringInset
        };
        effect->cornerRadius -= ringInset;
        return effect;
    }
};
} // namespace

std::shared_ptr<BackdropSourceView>
makeBackdrop(const std::string &group, const std::shared_ptr<const Image> &picture) {
    const auto image = makeLiveView(picture);
    const auto source = BackdropSourceView::create(group);
    const auto size = picture->size();
    source->setFrame({0, 0, size.width, size.height});
    image->setFrame(source->bounds());
    source->contentView()->addSubview(image);
    return source;
}

std::shared_ptr<Button> makeCapsule(std::optional<std::string> title, double radius, Color color) {
    const auto button = std::make_shared<Capsule>();
    ButtonConfiguration configuration;
    configuration.cornerRadius = radius;
    configuration.title = std::move(title);
    configuration.titleFont = Font::systemFont(textSize, FontWeight::Medium);
    configuration.foregroundColor = Color::label();
    configuration.contentInsets = {0, 8, 0, 8};
    button->setConfiguration(configuration);
    button->setConfigurationUpdateHandler(filled(color));
    return button;
}

void animateCards(
    const View &view, const std::function<void()> &changes, std::function<void()> completion, double duration
) {
    if (view.traitCollection().accessibilityReduceMotion) {
        View::performWithoutAnimation(changes);
        if (completion) {
            completion();
        }
        return;
    }
    const AnimationOptions options(AnimationCurve::EaseInOut, 1, false, false, false, true);
    View::animateSpring(duration, 0, 0, 0, options, changes, [completion = std::move(completion)](bool) {
        if (completion) {
            completion();
        }
    });
}

void NotificationCard::show(const Notification &notification) {
    notification_ = notification;
    if (!body_) {
        build();
    }
    title_->setText(notification.title);
    text_->setText(notification.text);
    text_->setNumberOfLines(mostLines);
    textHeight_ = notification.text.empty() ? 0 : std::ceil(text_->sizeThatFits({textWidth, 0}).height);
    image_->setImage(
        notification.image
            ? notification.image
            : Image::systemNamed("bell.fill", ImageSymbolConfiguration::withPointSize(fallbackSymbol))
    );
    image_->setContentGravity(
        notification.image ? lightmorph::ContentGravity::ResizeAspectFill : lightmorph::ContentGravity::Center
    );
    press_->setAccessibilityLabel(
        notification.application + ", " + notification.title + ", " + notification.text
    );
    for (const auto &button : buttons_) {
        button->removeFromSuperview();
    }
    buttons_.clear();
    for (const auto &action : notification.actions) {
        if (buttons_.size() == mostButtons) {
            break;
        }
        const auto button =
            makeCapsule(action.title, ButtonConfiguration::capsule, Color::secondarySystemFill());
        button->addAction(
            [this, key = action.key](const auto &) {
                // It takes this away.
                const auto invoke = this->invoke;
                invoke(key);
            },
            ControlEvent::TouchUpInside
        );
        body_->addSubview(button);
        buttons_.push_back(button);
    }
    View::performWithoutAnimation([this] { layoutContent(); });
    endLater();
}

void NotificationCard::build() {
    setContinuousCornerRadius(cornerRadius);
    body_ = std::make_shared<View>();
    contentView()->addSubview(body_);
    // It may be lower than what it shows as it grows.
    contentView()->setClipsToBounds(true);
    press_ = makeCapsule({}, cornerRadius, Color::clear());
    press_->addAction(
        [this](const auto &) {
            const auto open = this->open;
            open();
        },
        ControlEvent::TouchUpInside
    );
    image_ = std::make_shared<ImageView>();
    image_->setTintColor(Color::secondaryLabel());
    image_->setClipsToBounds(true);
    image_->layer()->setCornerRadius(imageRadius);
    title_ = makeLabel(textSize, FontWeight::Semibold, Color::label());
    text_ = makeLabel(textSize, FontWeight::Regular, Color::label());
    // Only under the pointer.
    close_ = makeCapsule({}, ButtonConfiguration::capsule, Color::clear());
    auto closing = *close_->configuration();
    closing.contentInsets = {};
    closing.image = Image::systemNamed(
        "xmark", ImageSymbolConfiguration::withPointSize(closeSymbol, ImageSymbolWeight::Bold)
    );
    close_->setConfiguration(closing);
    // The cross is on the picture, which must not be seen through it.
    close_->setConfigurationUpdateHandler(filled(Color::systemGray3()));
    close_->setAccessibilityLabel(tr("Close"));
    close_->setAlpha(0);
    close_->addAction(
        [this](const auto &) {
            const auto close = this->close;
            close();
        },
        ControlEvent::TouchUpInside
    );
    for (const std::shared_ptr<View> &each :
         std::initializer_list<std::shared_ptr<View>>{press_, image_, title_, text_, close_}) {
        body_->addSubview(each);
    }
    for (const std::shared_ptr<View> &each :
         std::initializer_list<std::shared_ptr<View>>{image_, title_, text_}) {
        each->setUserInteractionEnabled(false);
    }
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(
        std::static_pointer_cast<NotificationCard>(shared_from_this()), &NotificationCard::hover
    );
    addGestureRecognizer(hover);
}

double NotificationCard::contentHeight() const {
    const double title = std::ceil(title_->font().lineHeight());
    return 2 * margin + std::max(imageSide, title + textHeight_);
}

double NotificationCard::height() const {
    return contentHeight() + (buttons_.empty() ? 0 : buttonHeight + margin);
}

double
NotificationCard::pile(std::span<const std::shared_ptr<NotificationCard>> cards, lightmorph::Point origin) {
    const double height = cards.front()->height();
    double deepest = 0;
    for (size_t index = 0; index < cards.size(); ++index) {
        deepest = static_cast<double>(std::min(index, mostInPile - 1));
        cards[index]->depth_ = index;
        cards[index]->goal_ = {
            origin.x + deepest * pileInset,
            origin.y + deepest * pileStep,
            width - 2 * deepest * pileInset,
            height
        };
    }
    return origin.y + height + deepest * pileStep;
}

void NotificationCard::settle() {
    setFrame(goal_);
    setAlpha(depth_ < mostInPile ? 1 : 0);
    body_->setAlpha(depth_ ? 0 : 1);
    setUserInteractionEnabled(depth_ == 0);
    layoutIfNeeded();
}

void NotificationCard::leave(std::optional<double> edge, std::function<void()> completion) {
    stop();
    setUserInteractionEnabled(false);
    animateCards(
        *this,
        [&] {
            if (depth_ || !edge) {
                setAlpha(0);
            } else {
                goal_.origin.x = *edge;
                setFrame(goal_);
            }
        },
        [self = shared_from_this(), completion = std::move(completion)] {
            self->removeFromSuperview();
            if (completion) {
                completion();
            }
        }
    );
}

bool NotificationCard::handleKeyEvent(const KeyEvent &event) {
    if (!event.pressed || event.repeats || (event.key != Key::Delete && event.key != Key::ForwardDelete)) {
        return VisualEffectView::handleKeyEvent(event);
    }
    // For the next one to be a key away.
    window()->focusSystem().moveFocus(FocusHeading::Next);
    const auto close = this->close;
    close();
    return true;
}

void NotificationCard::endLater() {
    stop();
    const auto window = this->window();
    if (!end || !window || isHovered_ || notification_.duration <= 0) {
        return;
    }
    timer_ = Timer::create(notification_.duration, false, [weak = weak_from_this()](Timer &) {
        if (const auto self = std::static_pointer_cast<NotificationCard>(weak.lock())) {
            self->end();
        }
    });
    window->eventDispatcher()->addTimer(timer_);
}

void NotificationCard::stop() {
    if (timer_) {
        timer_->invalidate();
        timer_.reset();
    }
}

void NotificationCard::hover(HoverGestureRecognizer &gesture) {
    const bool isOver = gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
    if (std::exchange(isHovered_, isOver) != isOver) {
        View::animate(0.15, [&] { close_->setAlpha(isOver ? 1 : 0); });
        endLater();
    }
}

void NotificationCard::layoutContent() {
    // It is as wide as ever behind another, or its text would wrap again on the way.
    const double content = contentHeight();
    body_->setFrame({0, 0, width, height()});
    press_->setFrame(body_->bounds());
    // By the first lines of a long text.
    image_->setFrame({margin, std::min((content - imageSide) / 2, 2 * margin), imageSide, imageSide});
    const double line = std::ceil(title_->font().lineHeight());
    const double top = (content - line - textHeight_) / 2;
    text_->setFrame({textStart, top + line, textWidth, textHeight_});
    close_->setFrame({closeInset, closeInset, closeSide, closeSide});
    title_->setFrame({textStart, top, textWidth, line});
    const auto count = static_cast<double>(buttons_.size());
    const double each = (width - 2 * margin - gap * (count - 1)) / count;
    for (size_t index = 0; index < buttons_.size(); ++index) {
        buttons_[index]->setFrame(
            {margin + static_cast<double>(index) * (each + gap), content, each, buttonHeight}
        );
    }
}

} // namespace dewmorph
