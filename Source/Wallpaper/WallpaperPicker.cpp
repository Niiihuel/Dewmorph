//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Wallpaper/WallpaperPicker.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/ContentUnavailable/ContentUnavailableView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Notifications/NotificationCard.h"
#include "Wallpaper/WallpaperView.h"
#include <algorithm>
#include <cmath>
#include <glib.h>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;
using lightmorph::Rect;
using lightmorph::Size;

// Of the screen, for the card in the middle, which is a little over the middle for the name to be under it.
constexpr double cardPart = 2.0 / 3;
constexpr double middle = 0.489;
// Of the one in the middle.
constexpr double sidePart = 0.783;
// In points.
constexpr double gap = 48;
constexpr double cardRadius = 32;
constexpr double edgeWidth = 1;
constexpr double shadeAlpha = 0.32;
constexpr double nameSize = 17;
constexpr double nameGap = 18;
constexpr double nameHeight = 28;
// A step of the wheel of a mouse.
constexpr double scrollStep = 48;
// How far a card that is thrown goes on, in seconds of its speed.
constexpr double throwTime = 0.12;
// In seconds.
constexpr double opening = 0.5;
constexpr double growing = 0.6;
constexpr double fading = 0.3;
constexpr double settlingTime = 0.3;
constexpr double longestWait = 0.25;
constexpr std::chrono::seconds typingPause{1};

} // namespace

std::shared_ptr<WallpaperPicker>
WallpaperPicker::create(const std::shared_ptr<const Image> &picture, Handlers handlers) {
    std::shared_ptr<WallpaperPicker> view(new WallpaperPicker());
    view->handlers_ = std::move(handlers);
    view->setClipsToBounds(true);
    view->behind_ = std::make_shared<ImageView>();
    view->behind_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    view->behind_->setBackgroundColor(Color::black());
    view->addSubview(view->behind_);

    view->name_ = std::make_shared<Label>();
    view->name_->setFont(Font::systemFont(nameSize, FontWeight::Semibold));
    view->name_->setTextColor(Color::white());
    view->name_->setTextAlignment(TextAlignment::Center);
    view->name_->setAlpha(0);
    view->addSubview(view->name_);
    view->nothing_ = std::make_shared<ContentUnavailableView>(ContentUnavailableConfiguration::loading());
    // What is behind it is always dark.
    view->nothing_->setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
    view->nothing_->setAlpha(0);
    view->addSubview(view->nothing_);
    if (picture) {
        view->behind_->setImage(blurred(*picture));
        view->desktop_ = view->makeCard(WallpaperView::create(picture, {}));
        view->addSubview(view->desktop_->view);
    } else {
        view->setAlpha(0);
    }

    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(view, &WallpaperPicker::tapped);
    view->addGestureRecognizer(tap);
    const auto drag = std::make_shared<PanGestureRecognizer>();
    drag->addTarget(view, &WallpaperPicker::dragged);
    view->addGestureRecognizer(drag);
    const auto scroll = std::make_shared<PanGestureRecognizer>();
    scroll->setAllowedScrollTypesMask(ScrollTypeMask::All);
    // It would take it from the distance.
    scroll->setHysteresis(0);
    scroll->setShouldReceive([](const PointerEvent &) { return false; });
    scroll->addTarget(view, &WallpaperPicker::scrolled);
    view->addGestureRecognizer(scroll);
    return view;
}

WallpaperPicker::~WallpaperPicker() {
    for (const auto &timer : {settling_, waiting_}) {
        if (timer) {
            timer->invalidate();
        }
    }
}

WallpaperPicker::Card WallpaperPicker::makeCard(const std::shared_ptr<WallpaperView> &picture) {
    Card card{
        .view = std::make_shared<View>(),
        .picture = picture,
        .edge = ShapeView::create(Shape::roundedRectangle(radius_), std::nullopt),
        .shade = std::make_shared<View>()
    };
    card.view->setClipsToBounds(true);
    card.view->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    card.view->layer()->setCornerRadius(radius_);
    card.shade->setBackgroundColor(Color::black());
    const auto light = [](double alpha) {
        return Color::white().withAlphaComponent(static_cast<float>(alpha));
    };
    auto &edge = static_cast<ShapeView &>(*card.edge);
    // It comes from above, and a little is left for the other end.
    edge.setStroke(
        Gradient::linear({{light(0.5), 0}, {light(0.12), 0.3}, {light(0.12), 0.7}, {light(0.34), 1}})
    );
    StrokeStyle line;
    line.lineWidth = edgeWidth;
    line.isInside = true;
    edge.setStrokeStyle(line);
    for (const auto &each : {std::static_pointer_cast<View>(card.picture), card.shade, card.edge}) {
        each->setUserInteractionEnabled(false);
        card.view->addSubview(each);
    }
    return card;
}

void WallpaperPicker::setWallpapers(std::vector<Wallpaper> wallpapers, const std::filesystem::path &current) {
    for (const Card &card : cards_) {
        card.view->removeFromSuperview();
    }
    cards_.clear();
    wallpapers_ = std::move(wallpapers);
    for (const Wallpaper &one : wallpapers_) {
        cards_.push_back(makeCard(WallpaperView::create(one.small, playerOf(one.video))));
        cards_.back().view->setAccessibilityLabel(one.name);
        // Under what the screen showed.
        insertSubview(cards_.back().view, 1);
    }
    const auto known = std::ranges::find(wallpapers_, current, &Wallpaper::file);
    current_ = known == wallpapers_.end() ? std::nullopt
                                          : std::optional(static_cast<size_t>(known - wallpapers_.begin()));
    selected_ = current_.value_or(0);
    position_ = static_cast<double>(selected_);
    isFound_ = true;
    nothing_->setHidden(!wallpapers_.empty());
    if (wallpapers_.empty()) {
        auto why = ContentUnavailableConfiguration::empty();
        why.image = Image::systemNamed("photo");
        why.text = tr("No Wallpapers");
        why.secondaryText = tr("The pictures in ") + wallpaperFolder().string() + tr(" are here.");
        nothing_->setConfiguration(std::make_shared<ContentUnavailableConfiguration>(why));
    }
    View::performWithoutAnimation([this] { place(); });
    if (isOpen_) {
        // They come late.
        View::performWithoutAnimation([this] {
            for (const Card &card : cards_) {
                card.view->setAlpha(0);
            }
        });
        View::animate(fading, [this] {
            for (const Card &card : cards_) {
                card.view->setAlpha(1);
            }
            if (desktop_) {
                desktop_->view->setAlpha(0);
            }
        });
    }
    begin();
    settle();
}

void WallpaperPicker::begin() {
    if (!isIn_ || isOpen_) {
        return;
    }
    isOpen_ = true;
    roundTo(cardRadius);
    if (desktop_) {
        View::performWithoutAnimation([this] { handlers_.showHeader(false); });
    }
    animateCards(
        *this,
        [this] {
            handlers_.showHeader(true);
            setAlpha(1);
            place();
            nothing_->setAlpha(1);
            if (desktop_ && isFound_) {
                desktop_->view->setAlpha(0);
            }
        },
        {},
        opening
    );
}

const Wallpaper *WallpaperPicker::selected() const {
    return wallpapers_.empty() ? nullptr : &wallpapers_[selected_];
}

Rect WallpaperPicker::cardFrame(size_t index) {
    const auto &card = cards_.at(index).view;
    const auto size = card->bounds().size;
    const auto from = card->convertPointToView({}, shared_from_this()).value_or(Point{});
    const auto to = card->convertPointToView({size.width, size.height}, shared_from_this()).value_or(Point{});
    return {from.x, from.y, to.x - from.x, to.y - from.y};
}

void WallpaperPicker::placeCard(const Card &card, double distance) {
    const auto room = bounds().size;
    const Size size{room.width * cardPart, room.height * cardPart};
    const double zoom = isOpen_ ? 1 : 1 / cardPart;
    // From one to the next, and from there on.
    const double first = size.width * (1 + sidePart) / 2 + gap;
    const double next = size.width * sidePart + gap;
    const double away = std::abs(distance);
    const double beside = std::min(away, 1.0);
    const double way = std::copysign(beside * first + (away - beside) * next, distance);
    const double scale = std::lerp(1, sidePart, beside) * zoom;
    card.view->setBounds({0, 0, size.width, size.height});
    card.view->setCenter({room.width / 2 + way * zoom, room.height * (isOpen_ ? middle : 0.5)});
    card.view->setTransform(lightmorph::Transform3D::scale(scale, scale));
    card.edge->setAlpha(isOpen_ ? 1 : 0);
    card.shade->setAlpha(shadeAlpha * beside);
    for (const auto &each : {std::static_pointer_cast<View>(card.picture), card.edge, card.shade}) {
        each->setFrame(card.view->bounds());
    }
    card.picture->layoutIfNeeded();
}

void WallpaperPicker::place() {
    const auto room = bounds().size;
    // The wallpapers can be read before there is room for them, and enter() does this again.
    if (room.width <= 0) {
        return;
    }
    for (size_t index = 0; index < cards_.size(); ++index) {
        placeCard(cards_[index], static_cast<double>(index) - position_);
    }
    if (desktop_) {
        placeCard(*desktop_, 0);
    }
    name_->setText(cards_.empty() ? "" : selected()->name);
    name_->setFrame({0, room.height * (middle + cardPart / 2) + nameGap, room.width, nameHeight});
    name_->setAlpha(isOpen_ ? 1 : 0);
}

void WallpaperPicker::roundTo(double radius) {
    if (traitCollection().accessibilityReduceMotion) {
        setRadius(radius);
        return;
    }
    radiusBefore_ = radius_;
    radiusGoal_ = radius;
    roundingStart_.reset();
    setNeedsAnimationUpdate();
}

void WallpaperPicker::setRadius(double radius) {
    radius_ = radiusGoal_ = radius;
    const auto round = [radius](const Card &card) {
        card.view->layer()->setCornerRadius(radius);
        static_cast<ShapeView &>(*card.edge).setShape(Shape::roundedRectangle(radius));
    };
    std::ranges::for_each(cards_, round);
    if (desktop_) {
        round(*desktop_);
    }
}

bool WallpaperPicker::advanceAnimations(double timestamp) {
    const bool pending = Overlay::advanceAnimations(timestamp);
    if (radius_ == radiusGoal_) {
        return pending;
    }
    roundingStart_ = roundingStart_.value_or(timestamp);
    const double part = std::min((timestamp - *roundingStart_) / opening, 1.0);
    const double goal = radiusGoal_;
    // As fast at first as the cards.
    setRadius(std::lerp(radiusBefore_, goal, 1 - std::pow(1 - part, 3)));
    radiusGoal_ = goal;
    return true;
}

void WallpaperPicker::select(size_t index) {
    if (index != selected_) {
        cards_[selected_].picture->pause();
        selected_ = index;
    }
    position_ = static_cast<double>(index);
    animateCards(*this, [this] { place(); }, {}, opening);
    settle();
}

void WallpaperPicker::settle() {
    if (settling_) {
        settling_->invalidate();
        settling_.reset();
    }
    if (!window() || cards_.empty() || !isIn_) {
        return;
    }
    settling_ = Timer::create(settlingTime, false, [this](auto &) {
        handlers_.prepare(selected()->file);
        paint();
        loadAround();
        cards_[selected_].picture->play();
    });
    window()->eventDispatcher()->addTimer(settling_);
}

void WallpaperPicker::loadAround() {
    const auto room = bounds().size;
    const double side = std::max(room.width, room.height) * std::max(1.0, traitCollection().displayScale);
    // The one in the middle first. The rest go back to the small one, as each is as large as the screen.
    std::vector<size_t> near{selected_};
    if (selected_ + 1 < cards_.size()) {
        near.push_back(selected_ + 1);
    }
    if (selected_ > 0) {
        near.push_back(selected_ - 1);
    }
    for (size_t index = 0; index < cards_.size(); ++index) {
        if (cards_[index].isWhole && std::ranges::find(near, index) == near.end()) {
            cards_[index].isWhole = false;
            cards_[index].picture->setPicture(wallpapers_[index].small);
        }
    }
    for (const size_t index : near) {
        if (cards_[index].isWhole) {
            continue;
        }
        cards_[index].isWhole = true;
        handlers_.load(
            wallpapers_[index].file,
            side,
            // It may not be near any more, nor be there.
            [self = weak_from_this(), this, view = cards_[index].picture, index](const auto &picture) {
                if (picture && !self.expired() && index < cards_.size() && cards_[index].picture == view &&
                    cards_[index].isWhole) {
                    view->setPicture(picture);
                }
            }
        );
    }
}

void WallpaperPicker::paint() {
    const auto fresh = std::make_shared<ImageView>(blurred(*selected()->small));
    fresh->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    fresh->setFrame(bounds());
    fresh->setAlpha(0);
    // One that is still coming is over the one before it.
    const auto all = subviews();
    insertSubview(fresh, static_cast<size_t>(std::ranges::find(all, behind_) - all.begin()) + 1);
    View::animate(
        opening,
        [&fresh] { fresh->setAlpha(1); },
        [old = std::exchange(behind_, fresh)](bool) { old->removeFromSuperview(); }
    );
}

void WallpaperPicker::choose() {
    if (cards_.empty() || !isOpen_ || isChosen_) {
        return;
    }
    isChosen_ = true;
    isOpen_ = false;
    position_ = static_cast<double>(selected_);
    roundTo(0);
    // Those at its sides are under it, whichever came last.
    addSubview(cards_[selected_].view);
    handlers_.show(selected()->file);
    animateCards(
        *this,
        [this] { place(); },
        [self = weak_from_this(), this] {
            if (!self.expired()) {
                handlers_.close();
            }
        },
        growing
    );
}

void WallpaperPicker::find(const std::string &letters) {
    const auto now = std::chrono::steady_clock::now();
    typed_ = now - typedAt_ > typingPause ? letters : typed_ + letters;
    typedAt_ = now;
    const auto found = std::ranges::find_if(wallpapers_, [this](const Wallpaper &one) {
        return g_str_match_string(typed_.c_str(), one.name.c_str(), true);
    });
    if (found != wallpapers_.end()) {
        select(static_cast<size_t>(found - wallpapers_.begin()));
    }
}

bool WallpaperPicker::handleKeyEvent(const KeyEvent &event) {
    if (!event.pressed || cards_.empty() || isChosen_ ||
        (event.modifiers & ~uint32_t{CapsLock} & ~uint32_t{Shift})) {
        return Overlay::handleKeyEvent(event);
    }
    const size_t last = cards_.size() - 1;
    switch (event.key) {
        case Key::Left:
            select(selected_ - std::min<size_t>(selected_, 1));
            return true;
        case Key::Right:
            select(std::min(selected_ + 1, last));
            return true;
        case Key::Home:
            select(0);
            return true;
        case Key::End:
            select(last);
            return true;
        case Key::Return:
            // One that is held from before is not for this.
            if (!event.repeats) {
                choose();
            }
            return true;
        default:
            if (event.characters.empty() || static_cast<unsigned char>(event.characters.front()) < ' ') {
                return Overlay::handleKeyEvent(event);
            }
            find(event.characters);
            return true;
    }
}

void WallpaperPicker::follow(PanGestureRecognizer &gesture, double way, double step) {
    if (cards_.empty() || isChosen_) {
        return;
    }
    if (gesture.state() == GestureState::Began) {
        moveStart_ = position_;
    }
    const double last = static_cast<double>(cards_.size() - 1);
    const double position = std::clamp(moveStart_ - way / step, 0.0, last);
    const auto nearest = static_cast<size_t>(std::lround(position));
    if (gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed) {
        if (nearest != selected_) {
            cards_[selected_].picture->pause();
            selected_ = nearest;
        }
        position_ = position;
        place();
    } else {
        select(nearest);
    }
}

void WallpaperPicker::scrolled(PanGestureRecognizer &gesture) {
    const auto way = gesture.translation();
    follow(gesture, way.x + way.y, scrollStep);
}

void WallpaperPicker::dragged(PanGestureRecognizer &gesture) {
    const bool isThrown = gesture.state() == GestureState::Ended;
    follow(
        gesture,
        gesture.translation().x + (isThrown ? gesture.velocity().x * throwTime : 0),
        bounds().size.width * cardPart * (1 + sidePart) / 2 + gap
    );
}

void WallpaperPicker::tapped(TapGestureRecognizer &gesture) {
    const auto point = gesture.locationInView(shared_from_this());
    if (gesture.state() != GestureState::Ended || !point || isChosen_) {
        return;
    }
    for (size_t index = 0; index < cards_.size(); ++index) {
        const auto [origin, size] = cardFrame(index);
        if (point->x >= origin.x && point->x < origin.x + size.width && point->y >= origin.y &&
            point->y < origin.y + size.height) {
            index == selected_ ? choose() : select(index);
            return;
        }
    }
    handlers_.close();
}

void WallpaperPicker::enter(Size room) {
    View::performWithoutAnimation([&] {
        setFrame({0, 0, room.width, room.height});
        behind_->setFrame(bounds());
        nothing_->setFrame(bounds());
        place();
    });
    if (isIn_ || isChosen_) {
        return;
    }
    isIn_ = true;
    becomeFirstResponder();
    if (isFound_) {
        begin();
        settle();
        return;
    }
    // Most times they are there before it is seen, and then the desktop is one of them as it draws back.
    waiting_ = Timer::create(longestWait, false, [this](auto &) { begin(); });
    window()->eventDispatcher()->addTimer(waiting_);
}

void WallpaperPicker::leave(std::function<void()> completion) {
    isIn_ = false;
    settle();
    setUserInteractionEnabled(false);
    resignFirstResponder();
    // The desktop comes back from the card that it went into.
    const bool returns = !isChosen_ && desktop_ && (cards_.empty() || selected_ == current_);
    if (!returns) {
        View::animate(
            fading, [this] { setAlpha(0); }, [completion = std::move(completion)](bool) { completion(); }
        );
        return;
    }
    isOpen_ = false;
    roundTo(0);
    animateCards(
        *this,
        [this] {
            handlers_.showHeader(false);
            nothing_->setAlpha(0);
            desktop_->view->setAlpha(1);
            place();
        },
        std::move(completion),
        opening
    );
}

void WallpaperPicker::cancel() {
    if (!isChosen_) {
        handlers_.close();
    }
}

} // namespace dewmorph
