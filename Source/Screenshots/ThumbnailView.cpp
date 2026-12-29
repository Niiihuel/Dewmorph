//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/ThumbnailView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Notifications/NotificationCard.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

// As the thumbnail of a Mac.
constexpr double shortestSide = 40;
constexpr double margin = 16;
constexpr double cornerRadius = 12;
constexpr double border = 3;
// Longer than there, for its tools.
constexpr double duration = 8;
constexpr double toolHeight = 30;
constexpr double toolWidth = 36;
constexpr double toolSymbol = 14;
// Of its width, for a drag to send it away.
constexpr double farEnough = 0.25;

} // namespace

std::shared_ptr<ThumbnailView> ThumbnailView::create(
    const std::shared_ptr<const Image> &picture,
    std::function<void()> open,
    const std::vector<Tool> &tools,
    std::function<void()> end
) {
    std::shared_ptr<ThumbnailView> view(new ThumbnailView());
    view->end_ = std::move(end);
    const auto whole = picture->pixelSize();
    const double scale = longestSide / std::max(whole.width, whole.height);
    const lightmorph::Size size{
        std::max(std::round(whole.width * scale), std::max(shortestSide, toolWidth * double(tools.size()))),
        std::max(std::round(whole.height * scale), shortestSide)
    };
    const double foot = tools.empty() ? 0 : toolHeight;
    view->setBounds({0, 0, size.width + 2 * border, size.height + 2 * border + foot});
    view->setBackgroundColor(Color::white());
    const auto &layer = view->layer();
    layer->setCornerRadius(cornerRadius);
    layer->setCornerCurve(lightmorph::CornerCurve::Continuous);
    layer->setShadowPathIsBounds(true);
    layer->setShadowColor(lightmorph::Color{0, 0, 0, 1});
    layer->setShadowRadius(12);
    layer->setShadowOffset({0, 4});
    layer->setShadowOpacity(0.35F);
    const auto image = std::make_shared<ImageView>(picture);
    image->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    image->setFrame({border, border, size.width, size.height});
    image->setClipsToBounds(true);
    image->layer()->setCornerRadius(cornerRadius - border);
    image->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    view->addSubview(image);
    const auto button = std::make_shared<Button>();
    button->setFrame({0, 0, size.width + 2 * border, size.height + border});
    button->setAccessibilityLabel("Open Screenshot");
    view->add(button, std::move(open));
    const double width = size.width / static_cast<double>(std::max<size_t>(tools.size(), 1));
    for (size_t index = 0; index < tools.size(); ++index) {
        const auto &tool = tools[index];
        const auto one = std::make_shared<Button>();
        ButtonConfiguration configuration;
        configuration.image = Image::systemNamed(
            tool.symbol, ImageSymbolConfiguration::withPointSize(toolSymbol, ImageSymbolWeight::Medium)
        );
        // On white in both appearances, as the border is.
        configuration.foregroundColor = Color::withWhite(0.25F);
        configuration.cornerRadius = cornerRadius - border;
        configuration.contentInsets = {};
        one->setConfiguration(configuration);
        one->setConfigurationUpdateHandler([](const std::shared_ptr<Button> &button) {
            auto configuration = *button->configuration();
            configuration.backgroundColor = Color::withWhite(0, button->isHighlighted() ? 0.12F : 0);
            button->setConfiguration(configuration);
        });
        one->setFrame(
            {border + width * static_cast<double>(index),
             size.height + 2 * border,
             width,
             toolHeight - border}
        );
        one->setAccessibilityLabel(tool.label);
        view->add(one, tool.act);
    }
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(view, &ThumbnailView::hover);
    view->addGestureRecognizer(hover);
    const auto pan = std::make_shared<PanGestureRecognizer>();
    pan->addTarget(view, &ThumbnailView::drag);
    view->addGestureRecognizer(pan);
    return view;
}

void ThumbnailView::add(const std::shared_ptr<Button> &button, std::function<void()> act) {
    button->addAction(
        [this, act = std::move(act)](const auto &) {
            act();
            // It may take this away.
            const auto end = end_;
            end();
        },
        ControlEvent::TouchUpInside
    );
    addSubview(button);
}

void ThumbnailView::enter(lightmorph::Size room) {
    const auto size = bounds().size;
    const lightmorph::Rect corner{
        room.width - margin - size.width, room.height - margin - size.height, size.width, size.height
    };
    const bool isNew = std::exchange(corner_, corner).size.width == 0;
    if (!isNew) {
        setFrame(corner);
        return;
    }
    View::performWithoutAnimation([&] {
        auto outside = corner;
        outside.origin.x = room.width + margin;
        setFrame(outside);
    });
    animateCards(*this, [&] { setFrame(corner); });
    endLater();
}

void ThumbnailView::leave(std::function<void()> completion) {
    if (timer_) {
        timer_->invalidate();
        timer_.reset();
    }
    setUserInteractionEnabled(false);
    auto outside = std::exchange(corner_, {});
    outside.origin.x += outside.size.width + 2 * margin;
    animateCards(*this, [&] { setFrame(outside); }, std::move(completion));
}

void ThumbnailView::endLater() {
    timer_ = Timer::create(duration, false, [weak = weak_from_this()](Timer &) {
        if (const auto self = std::static_pointer_cast<ThumbnailView>(weak.lock())) {
            const auto end = self->end_;
            end();
        }
    });
    window()->eventDispatcher()->addTimer(timer_);
}

void ThumbnailView::drag(PanGestureRecognizer &gesture) {
    // Its place does not move with it.
    const double moved =
        std::max(gesture.translationInView(superview()).value_or(lightmorph::Point{}).x, 0.0);
    auto frame = corner_;
    if (gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed) {
        frame.origin.x += moved;
        setFrame(frame);
    } else if (gesture.state() == GestureState::Ended && moved > frame.size.width * farEnough) {
        const auto end = end_;
        end();
    } else {
        animateCards(*this, [&] { setFrame(frame); });
    }
}

void ThumbnailView::hover(HoverGestureRecognizer &gesture) {
    if (timer_) {
        timer_->invalidate();
        timer_.reset();
    }
    const bool isOver = gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
    if (!isOver && window() && isUserInteractionEnabled()) {
        endLater();
    }
}

} // namespace dewmorph
