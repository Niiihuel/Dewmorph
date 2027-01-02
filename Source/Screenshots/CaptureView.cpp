//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/CaptureView.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include "Notifications/NotificationCard.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;
using lightmorph::Rect;

constexpr const char *screenGroup = "Capture";
constexpr double fade = 0.2;
constexpr double barMargin = 72;
constexpr double menuWidth = 232;
// From its button, which has the edge of the bar in between.
constexpr double menuGap = 13;

// shortcut: the shade, the dashes and the circles are as people remember them, since no picture of a Mac had
// them; measure them when there is one.
constexpr float shadeAlpha = 0.4F;
constexpr double handleSide = 9;
constexpr double handleReach = 9;
constexpr double shortestSide = 20;
// Of the cross: under it a part is a press.
constexpr double shortestDrawn = 3;
constexpr double sizeText = 10;

// Sampled from Apple's picture of a window that is about to be taken.
const Color windowTint(128 / 255.F, 181 / 255.F, 219 / 255.F, 0.53F);

double right(const Rect &rect) {
    return rect.origin.x + rect.size.width;
}

double bottom(const Rect &rect) {
    return rect.origin.y + rect.size.height;
}

bool contains(const Rect &rect, Point point, double around = 0) {
    return point.x >= rect.origin.x - around && point.x < right(rect) + around &&
           point.y >= rect.origin.y - around && point.y < bottom(rect) + around;
}

Rect between(Point one, Point other) {
    return {
        std::min(one.x, other.x),
        std::min(one.y, other.y),
        std::abs(one.x - other.x),
        std::abs(one.y - other.y)
    };
}

Rect rounded(const Rect &rect) {
    const Point origin{std::round(rect.origin.x), std::round(rect.origin.y)};
    return {origin.x, origin.y, std::round(right(rect)) - origin.x, std::round(bottom(rect)) - origin.y};
}

bool isIn(const Rect &rect, lightmorph::Size room) {
    return rect.size.width >= shortestSide && rect.size.height >= shortestSide && rect.origin.x >= 0 &&
           rect.origin.y >= 0 && right(rect) <= room.width && bottom(rect) <= room.height;
}

} // namespace

std::shared_ptr<CaptureView> CaptureView::create(
    Kind kind,
    CaptureOptions options,
    const CaptureActions &actions,
    bool canRecord,
    std::vector<AudioInput> microphones,
    const std::shared_ptr<const Image> &picture,
    const std::shared_ptr<const Image> &behind,
    const std::shared_ptr<ViewController> &presenter,
    Handlers handlers
) {
    std::shared_ptr<CaptureView> view(new CaptureView());
    view->kind_ = kind;
    view->options_ = std::move(options);
    view->actions_ = actions;
    view->microphones_ = std::move(microphones);
    view->presenter_ = presenter;
    view->handlers_ = std::move(handlers);
    if (kind == Kind::Cross) {
        view->options_.mode = CaptureMode::Part;
    } else if (view->options_.mode == CaptureMode::Window && !actions.findWindows) {
        view->options_.mode = CaptureMode::Screen;
    }
    if (kind == Kind::Cross || !canRecord) {
        view->options_.records = false;
    }
    if (picture && kind == Kind::Bar) {
        // Under all that the panel has, since it hides it.
        view->source_ = makeBackdrop(screenGroup, behind ? behind : picture);
        presenter->view()->insertSubview(view->source_, 0);
    }

    view->picture_ = picture;
    view->frozen_ = std::make_shared<ImageView>(picture);
    view->frozen_->setUserInteractionEnabled(false);
    view->addSubview(view->frozen_);
    for (int index = 0; index < 4; ++index) {
        const auto shade = std::make_shared<View>();
        shade->setBackgroundColor(Color::black().withAlphaComponent(shadeAlpha));
        view->shades_.push_back(shade);
        shade->setUserInteractionEnabled(false);
        view->addSubview(shade);
    }
    view->outline_ = ShapeView::create(Shape::rectangle(), std::nullopt);
    view->outline_->setStroke(Color::white());
    if (kind == Kind::Bar) {
        StrokeStyle style;
        style.dash = {4, 4};
        view->outline_->setStrokeStyle(style);
    } else {
        view->outline_->setFill(Color::withWhite(0.5F, 0.2F));
    }
    view->outline_->setUserInteractionEnabled(false);
    view->addSubview(view->outline_);
    for (int index = 0; index < 8; ++index) {
        const auto handle = std::make_shared<View>();
        handle->setBounds({0, 0, handleSide, handleSide});
        handle->setBackgroundColor(Color::white());
        handle->layer()->setCornerRadius(handleSide / 2);
        handle->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
        handle->layer()->setShadowRadius(1.5);
        handle->layer()->setShadowOffset({0, 0.5});
        handle->layer()->setShadowOpacity(0.5F);
        view->handles_.push_back(handle);
        handle->setUserInteractionEnabled(false);
        view->addSubview(handle);
    }
    view->tint_ = std::make_shared<View>();
    view->tint_->setBackgroundColor(windowTint);
    view->tint_->setUserInteractionEnabled(false);
    view->addSubview(view->tint_);
    // Black over white ones that are a little to each side, to be read over anything.
    for (const Point offset : {Point{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {0, 0}}) {
        const auto size = std::make_shared<Label>();
        size->setFont(Font::systemFont(sizeText, FontWeight::Medium));
        size->setTextColor(offset == Point{} ? Color::black() : Color::white());
        size->setNumberOfLines(2);
        size->setUserInteractionEnabled(false);
        view->sizes_.emplace_back(size, offset);
        view->addSubview(size);
    }

    // They run while the bar is there, which this has.
    auto *self = view.get();
    if (kind == Kind::Bar) {
        view->bar_ = CaptureBar::create(
            view->source_ ? std::optional<std::string>(screenGroup) : std::nullopt,
            {.choose =
                 [self](CaptureMode mode, bool records) {
                     auto options = self->options_;
                     options.mode = mode;
                     options.records = records;
                     self->setOptions(std::move(options));
                 },
             .openOptions = [self] { self->openOptions(); },
             .take = [self] { self->take(); },
             .close = [self] { self->cancel(); }},
            actions.findWindows != nullptr,
            canRecord
        );
        const auto pan = std::make_shared<PanGestureRecognizer>();
        pan->addTarget(view, &CaptureView::moveBar);
        view->bar_->addGestureRecognizer(pan);
        view->addSubview(view->bar_);
    }
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(view, &CaptureView::hover);
    view->addGestureRecognizer(hover);
    view->setAlpha(0);
    return view;
}

CaptureView::~CaptureView() {
    if (source_) {
        source_->removeFromSuperview();
    }
}

void CaptureView::enter(lightmorph::Size room) {
    setFrame({0, 0, room.width, room.height});
    if (kind_ == Kind::Bar && (!options_.remembersPart || !dewmorph::isIn(options_.part, room))) {
        options_.part = rounded({room.width / 4, room.height / 4, room.width / 2, room.height / 2});
    } else if (kind_ == Kind::Cross) {
        options_.part = {};
    }
    if (!isIn_) {
        isIn_ = true;
        if (actions_.findWindows) {
            actions_.findWindows(picture_, [weak = weak_from_this()](std::vector<DesktopWindow> windows) {
                if (const auto self = std::static_pointer_cast<CaptureView>(weak.lock())) {
                    self->over_ = nullptr;
                    self->windows_ = std::move(windows);
                    self->follow(self->pointer_);
                }
            });
        }
        View::performWithoutAnimation([this] { update(); });
        // What moves would be seen until the end of it.
        View::animate(isFrozen() ? 0 : fade, [this] { setAlpha(1); });
        return;
    }
    update();
}

void CaptureView::setOptions(CaptureOptions options) {
    options_ = std::move(options);
    update();
    handlers_.changed(options_);
}

bool CaptureView::isFrozen() const {
    return options_.freezes && picture_ && !options_.records && !isWaiting();
}

void CaptureView::update() {
    frozen_->setFrame(bounds());
    frozen_->setHidden(!isFrozen());
    const bool isPart = options_.mode == CaptureMode::Part && !isWaiting();
    for (const auto &shade : shades_) {
        shade->setHidden(!isPart || kind_ == Kind::Cross);
    }
    for (const auto &handle : handles_) {
        handle->setHidden(!isPart || kind_ == Kind::Cross);
    }
    outline_->setHidden(!isPart);
    for (const auto &[size, offset] : sizes_) {
        size->setHidden(!isPart || kind_ == Kind::Bar);
    }
    if (bar_ && !isWaiting()) {
        bar_->setMode(options_.mode, options_.records);
    }
    layoutPart();
    placeBar(false);
    follow(pointer_);
}

void CaptureView::layoutPart() {
    const auto room = bounds().size;
    const Rect &part = options_.part;
    const double end = right(part);
    const double below = bottom(part);
    shades_[0]->setFrame({0, 0, room.width, part.origin.y});
    shades_[1]->setFrame({0, below, room.width, std::max(room.height - below, 0.0)});
    shades_[2]->setFrame({0, part.origin.y, part.origin.x, part.size.height});
    shades_[3]->setFrame({end, part.origin.y, std::max(room.width - end, 0.0), part.size.height});
    outline_->setFrame(part);
    size_t index = 0;
    for (const double x : {0.0, 0.5, 1.0}) {
        for (const double y : {0.0, 0.5, 1.0}) {
            if (x != 0.5 || y != 0.5) {
                handles_[index++]->setCenter(
                    {part.origin.x + x * part.size.width, part.origin.y + y * part.size.height}
                );
            }
        }
    }
}

void CaptureView::placeBar(bool isSlow) {
    if (!bar_) {
        return;
    }
    const auto room = bounds().size;
    const double width = bar_->width();
    const auto place = [&] {
        bar_->setFrame(
            {std::round((room.width - width) / 2 + barOffset_.x),
             std::round(room.height - barMargin - CaptureBar::height + barOffset_.y),
             width,
             CaptureBar::height}
        );
    };
    if (isSlow) {
        View::animate(fade, place);
    } else {
        place();
    }
    if (isWaiting()) {
        handlers_.moved();
    }
}

lightmorph::Rect CaptureView::takenRect() const {
    return isWaiting() ? bar_->frame() : Rect{};
}

lightmorph::Rect CaptureView::part() const {
    return options_.mode == CaptureMode::Part ? options_.part : Rect{};
}

std::shared_ptr<View> CaptureView::hitTest(Point point) {
    const auto hit = View::hitTest(point);
    return isWaiting() && hit.get() == this ? nullptr : hit;
}

std::optional<CaptureView::Sides> CaptureView::sidesAt(Point point) const {
    const Rect &part = options_.part;
    if (kind_ == Kind::Cross || !contains(part, point, handleReach)) {
        return {};
    }
    // A small one has its middle too.
    const double reachX = std::min(handleReach, part.size.width / 4);
    const double reachY = std::min(handleReach, part.size.height / 4);
    return Sides{
        .left = point.x < part.origin.x + reachX,
        .right = point.x >= right(part) - reachX,
        .top = point.y < part.origin.y + reachY,
        .bottom = point.y >= bottom(part) - reachY
    };
}

void CaptureView::hover(HoverGestureRecognizer &gesture) {
    if (gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed) {
        follow(gesture.locationInView(weak_from_this().lock()).value_or(pointer_));
    }
}

void CaptureView::follow(Point point) {
    pointer_ = point;
    const bool isOverBar = bar_ && contains(bar_->frame(), point);
    over_ = nullptr;
    if (options_.mode == CaptureMode::Window && !isWaiting() && !isOverBar && !menu()) {
        const auto found = std::ranges::find_if(windows_, [&](const DesktopWindow &each) {
            return contains(each.frame, point);
        });
        over_ = found == windows_.end() ? nullptr : &*found;
    }
    tint_->setHidden(!over_);
    if (over_) {
        tint_->setFrame(over_->frame);
        tint_->layer()->setCornerRadius(over_->cornerRadius);
    }
    if (kind_ == Kind::Cross) {
        const auto drawn = options_.part.size;
        const Point told = drag_ ? Point{drawn.width, drawn.height} : point;
        for (const auto &[size, offset] : sizes_) {
            size->setText(std::to_string(std::lround(told.x)) + "\n" + std::to_string(std::lround(told.y)));
            const auto fitting = size->sizeThatFits({100, 100});
            size->setFrame(
                {point.x + 8 + offset.x,
                 point.y + 4 + offset.y,
                 std::ceil(fitting.width),
                 std::ceil(fitting.height)}
            );
        }
    }

    if (isWaiting() || isOverBar || menu()) {
        actions_.point(Pointer::Arrow);
        return;
    }
    if (options_.mode != CaptureMode::Part) {
        actions_.point(Pointer::Camera);
        return;
    }
    const auto sides = drag_ ? drag_->sides : sidesAt(point);
    if (!sides) {
        actions_.point(Pointer::Cross);
    } else if (*sides == Sides{}) {
        actions_.point(Pointer::Move);
    } else if (!sides->top && !sides->bottom) {
        actions_.point(Pointer::LeftRight);
    } else if (!sides->left && !sides->right) {
        actions_.point(Pointer::UpDown);
    } else {
        actions_.point(sides->left == sides->top ? Pointer::Falling : Pointer::Rising);
    }
}

void CaptureView::touchesBegan(const Touches &touches, const Event &) {
    // Those of the bar come here too when nothing there wants them, and those that close the menu, which is
    // still leaving then.
    isPressed_ = !touches.empty() && touches.front()->view().get() == this && !isWaiting() && !menu();
    if (!isPressed_) {
        return;
    }
    const Point point = *touches.front()->locationInView(weak_from_this().lock());
    if (options_.mode == CaptureMode::Part) {
        drag_ = Drag{.start = point, .part = options_.part, .sides = sidesAt(point)};
    }
    follow(point);
}

void CaptureView::touchesMoved(const Touches &touches, const Event &) {
    if (drag_) {
        drag(*touches.front()->locationInView(weak_from_this().lock()));
    }
}

void CaptureView::drag(Point point) {
    const auto room = bounds().size;
    point = {std::clamp(point.x, 0.0, room.width), std::clamp(point.y, 0.0, room.height)};
    Rect part = drag_->part;
    if (!drag_->sides) {
        part = between(drag_->start, point);
    } else {
        const Sides &sides = *drag_->sides;
        const Point moved{point.x - drag_->start.x, point.y - drag_->start.y};
        if (sides == Sides{}) {
            part.origin.x = std::clamp(part.origin.x + moved.x, 0.0, room.width - part.size.width);
            part.origin.y = std::clamp(part.origin.y + moved.y, 0.0, room.height - part.size.height);
        }
        if (sides.left) {
            const double x = std::clamp(part.origin.x + moved.x, 0.0, right(part) - shortestSide);
            part.size.width += part.origin.x - x;
            part.origin.x = x;
        } else if (sides.right) {
            part.size.width = std::clamp(part.size.width + moved.x, shortestSide, room.width - part.origin.x);
        }
        if (sides.top) {
            const double y = std::clamp(part.origin.y + moved.y, 0.0, bottom(part) - shortestSide);
            part.size.height += part.origin.y - y;
            part.origin.y = y;
        } else if (sides.bottom) {
            part.size.height =
                std::clamp(part.size.height + moved.y, shortestSide, room.height - part.origin.y);
        }
    }
    options_.part = rounded(part);
    layoutPart();
    follow(point);
}

void CaptureView::touchesEnded(const Touches &touches, const Event &event) {
    if (!std::exchange(isPressed_, false) || touches.empty()) {
        return;
    }
    const Point point = *touches.front()->locationInView(weak_from_this().lock());
    if (const auto drag = std::exchange(drag_, {})) {
        if (kind_ == Kind::Cross) {
            if (options_.part.size.width >= shortestDrawn && options_.part.size.height >= shortestDrawn) {
                take();
            } else {
                options_.part = {};
                update();
            }
            return;
        }
        // A press beside it does not lose the one there was.
        if (!dewmorph::isIn(options_.part, bounds().size)) {
            options_.part = drag->part;
        }
        setOptions(options_);
        return;
    }
    follow(point);
    if (options_.mode == CaptureMode::Screen) {
        take();
    } else if (options_.mode == CaptureMode::Window && over_) {
        const bool hasShadow = (static_cast<uint64_t>(event.modifierFlags()) &
                                static_cast<uint64_t>(KeyModifierFlags::Alternate)) == 0;
        end(
            {.mode = CaptureMode::Window,
             .part = over_->frame,
             .window = over_->identifier,
             .cornerRadius = over_->cornerRadius,
             .hasShadow = hasShadow}
        );
    }
}

void CaptureView::touchesCancelled(const Touches &, const Event &) {
    isPressed_ = false;
    if (const auto drag = std::exchange(drag_, {})) {
        options_.part = drag->part;
        update();
    }
}

void CaptureView::take() {
    // A window is taken with a press on it.
    if (!isIn_ || isWaiting() || drag_ || options_.mode == CaptureMode::Window) {
        return;
    }
    const bool isPart = options_.mode == CaptureMode::Part;
    if (isPart && options_.part.size.width <= 0) {
        return;
    }
    end({.mode = options_.mode, .part = isPart ? options_.part : Rect{}});
}

void CaptureView::cancel() {
    if (timer_) {
        timer_->invalidate();
    }
    const auto end = handlers_.end;
    end({});
}

void CaptureView::changeCross() {
    if (kind_ == Kind::Cross && !drag_ && actions_.findWindows) {
        options_.mode = options_.mode == CaptureMode::Part ? CaptureMode::Window : CaptureMode::Part;
        update();
    }
}

void CaptureView::end(CaptureTarget target) {
    target_ = std::move(target);
    if (kind_ == Kind::Cross || options_.delay == 0) {
        // After some seconds it is what there is then.
        target_.screen = isFrozen() ? picture_ : nullptr;
        const auto end = handlers_.end;
        end(target_);
        return;
    }
    seconds_ = options_.delay;
    bar_->setSeconds(seconds_);
    update();
    timer_ = Timer::create(1, true, [weak = weak_from_this()](Timer &) {
        if (const auto self = std::static_pointer_cast<CaptureView>(weak.lock())) {
            self->tick();
        }
    });
    window()->eventDispatcher()->addTimer(timer_);
}

void CaptureView::tick() {
    if (seconds_ > 1) {
        bar_->setSeconds(--seconds_);
        return;
    }
    timer_->invalidate();
    const auto end = handlers_.end;
    end(target_);
}

void CaptureView::moveBar(PanGestureRecognizer &gesture) {
    const auto moved = gesture.translationInView(weak_from_this().lock()).value_or(Point{});
    gesture.setTranslation({});
    const auto room = bounds().size;
    // All of it stays on the screen.
    const double mostX = std::max((room.width - bar_->width()) / 2, 0.0);
    barOffset_.x = std::clamp(barOffset_.x + moved.x, -mostX, mostX);
    barOffset_.y =
        std::clamp(barOffset_.y + moved.y, -(room.height - barMargin - CaptureBar::height), barMargin);
    placeBar(false);
}

void CaptureView::openOptions() {
    const auto presenter = presenter_.lock();
    if (!presenter || menu()) {
        return;
    }
    const auto menu = std::make_shared<MenuController>(menuWidth);
    const auto close = [weak = weak_from_this()](const std::function<void(CaptureView &)> &then) {
        const auto self = std::static_pointer_cast<CaptureView>(weak.lock());
        if (const auto menu = self ? self->menu() : nullptr) {
            menu->dismiss(true, {});
            self->menu_.reset();
            then(*self);
        }
    };
    menu->setSections(captureMenu(
        options_,
        microphones_,
        [close](const CaptureOptions &options) {
            close([&](CaptureView &self) { self.setOptions(options); });
        },
        [close] {
            close([](CaptureView &self) {
                const auto choose = self.handlers_.chooseFolder;
                choose();
            });
        }
    ));
    menu->setModalPresentationStyle(PresentationStyle::Popover);
    const auto popover = menu->popoverPresentationController();
    const auto &source = bar_->optionsButton();
    popover->setSourceView(source);
    const auto button = source->bounds().size;
    popover->setSourceRect(Rect{0, -menuGap, button.width, button.height + 2 * menuGap});
    popover->setPanelAlignment(PopoverPanelAlignment::Leading);
    popover->setAdaptsToSheet(false);
    if (source_) {
        popover->setBackdropGroupName(screenGroup);
    } else {
        popover->setBackgroundEffect(BlurEffect::effectWithStyle(BlurEffectStyle::SystemThickMaterial));
    }
    popover->setCornerRadius(MenuController::cornerRadius);
    menu_ = menu;
    presenter->present(menu, true);
    follow(pointer_);
}

} // namespace dewmorph
