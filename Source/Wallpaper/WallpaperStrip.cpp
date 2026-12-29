//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Wallpaper/WallpaperStrip.h"
#include "Appearance/Accent.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/ContentUnavailable/ContentUnavailableView.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include "Notifications/NotificationCard.h"
#include "Wallpaper/WallpaperView.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr const char *screenGroup = "Wallpapers";
// In points, as the user chose it among three.
constexpr double widest = 1180;
constexpr double partOfScreen = 0.94;
constexpr double footMargin = 26;
constexpr double padding = 16;
constexpr double cornerRadius = 34;
constexpr double headHeight = 32;
constexpr double headGap = 10;
constexpr double nameInset = 22;
constexpr double nameSize = 17;
constexpr double kindsWidth = 210;
constexpr double cardHeight = 216;
constexpr double narrow = 58;
constexpr double wide = 346;
constexpr double cardGap = 8;
constexpr double cardRadius = 20;
constexpr double pitch = narrow + cardGap;
constexpr double shadeAlpha = 0.28;
constexpr double ringWidth = 2.5;
// Around the cards, for the ring.
constexpr double rowInset = 4;
constexpr double rowHeight = cardHeight + 2 * rowInset;
constexpr double panelHeight = padding + headHeight + headGap - rowInset + rowHeight + padding - rowInset;
constexpr double fadeReach = 40;
constexpr lightmorph::Size badgeSize{38, 18};
constexpr double badgeInset = 10;
constexpr double badgeText = 10;
// A step of the wheel of a mouse.
constexpr double scrollStep = 48;
// In seconds.
constexpr double opening = 0.45;
constexpr double rise = 40;
constexpr double settlingTime = 0.3;
constexpr double loadingDelay = 0.4;
// As long as the desktop takes to change.
constexpr double repainting = 0.65;

enum Kind : size_t { All, Live, Photos };

// The ring of the selected one shows its focus.
class Row final : public View {
    public:
    std::function<void(bool)> focused;

    void focusDidChange(bool isFocused) override {
        focused(isFocused);
    }

    std::optional<FocusEffect> focusEffect() const override {
        return {};
    }
};

} // namespace

std::shared_ptr<WallpaperStrip> WallpaperStrip::create(
    const std::shared_ptr<const Image> &picture,
    const std::shared_ptr<View> &root,
    bool hasWindow,
    Handlers handlers
) {
    std::shared_ptr<WallpaperStrip> view(new WallpaperStrip());
    auto *self = view.get();
    view->handlers_ = std::move(handlers);
    view->screen_ = picture;
    view->hasWindow_ = hasWindow;
    if (picture) {
        view->source_ = makeBackdrop(screenGroup, picture);
        root->insertSubview(view->source_, 0);
    }
    view->panel_ = makeGlass(picture ? std::optional<std::string>(screenGroup) : std::nullopt);
    view->panel_->setContinuousCornerRadius(cornerRadius);
    view->addSubview(view->panel_);
    const auto &content = view->panel_->contentView();

    view->name_ = std::make_shared<Label>();
    view->name_->setFont(Font::systemFont(nameSize, FontWeight::Semibold));
    view->name_->setTextColor(Color::label());
    content->addSubview(view->name_);
    view->kinds_ = std::make_shared<SegmentedControl>();
    view->kinds_->setSegments({{.title = "All"}, {.title = "Live"}, {.title = "Photos"}});
    view->kinds_->setSelectedSegmentIndex(Kind::All);
    view->kinds_->setHidden(true);
    view->kinds_->addAction(
        [self](const auto &) {
            const auto *selected = self->selected();
            self->fill(selected ? std::filesystem::path(selected->file) : "");
        },
        ControlEvent::ValueChanged
    );
    content->addSubview(view->kinds_);

    // The arrows are for it, or for the kinds.
    const auto row = std::make_shared<Row>();
    row->setFocusable(true);
    row->focused = [self](bool isFocused) {
        self->ring_->setStroke(isFocused ? accentColor() : Color::white());
    };
    view->row_ = row;
    content->addSubview(view->row_);
    view->ring_ = ShapeView::create(Shape::roundedRectangle(cardRadius + ringWidth), std::nullopt);
    view->ring_->setStroke(Color::white());
    StrokeStyle line;
    line.lineWidth = ringWidth;
    line.isInside = true;
    view->ring_->setStrokeStyle(line);
    view->ring_->setUserInteractionEnabled(false);
    view->ring_->setHidden(true);
    view->row_->addSubview(view->ring_);
    const auto badge = std::make_shared<Label>();
    badge->setText("LIVE");
    badge->setFont(Font::systemFont(badgeText, FontWeight::Bold));
    badge->setTextColor(Color::white());
    badge->setTextAlignment(TextAlignment::Center);
    badge->setBackgroundColor(Color::black().withAlphaComponent(0.45));
    badge->setClipsToBounds(true);
    badge->layer()->setCornerRadius(badgeSize.height / 2);
    view->badge_ = badge;
    view->ring_->addSubview(badge);

    view->nothing_ = std::make_shared<ContentUnavailableView>(ContentUnavailableConfiguration::loading());
    view->nothing_->setAlpha(0);
    content->addSubview(view->nothing_);

    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(view, &WallpaperStrip::tapped);
    view->addGestureRecognizer(tap);
    const auto scroll = std::make_shared<PanGestureRecognizer>();
    scroll->setAllowedScrollTypesMask(ScrollTypeMask::All);
    // It would take it from the distance.
    scroll->setHysteresis(0);
    scroll->setShouldReceive([](const PointerEvent &) { return false; });
    scroll->addTarget(view, &WallpaperStrip::scrolled);
    view->addGestureRecognizer(scroll);
    view->setAlpha(0);
    return view;
}

WallpaperStrip::~WallpaperStrip() {
    if (source_) {
        source_->removeFromSuperview();
    }
    if (settling_) {
        settling_->invalidate();
    }
}

void WallpaperStrip::setWallpapers(std::vector<Wallpaper> wallpapers, const std::filesystem::path &current) {
    wallpapers_ = std::move(wallpapers);
    const auto known = std::ranges::find(wallpapers_, current, &Wallpaper::file);
    before_ = known != wallpapers_.end() ? known->small : nullptr;
    const auto live = std::ranges::count_if(wallpapers_, [](const auto &one) { return !one.video.empty(); });
    kinds_->setHidden(live == 0 || live == std::ssize(wallpapers_));
    fill(current);
    nothing_->setHidden(!wallpapers_.empty());
    if (wallpapers_.empty()) {
        auto why = ContentUnavailableConfiguration::empty();
        why.image = Image::systemNamed("photo");
        why.text = "No Wallpapers";
        why.secondaryText = "The pictures in " + wallpaperFolder().string() + " are here.";
        nothing_->setConfiguration(std::make_shared<ContentUnavailableConfiguration>(why));
        View::animate(settlingTime, [this] { nothing_->setAlpha(1); });
    }
}

void WallpaperStrip::fill(const std::filesystem::path &selected) {
    for (const Card &card : cards_) {
        card.view->removeFromSuperview();
    }
    cards_.clear();
    const size_t kind = kinds_->selectedSegmentIndex().value_or(Kind::All);
    size_t place = 0;
    for (size_t index = 0; index < wallpapers_.size(); ++index) {
        const Wallpaper &one = wallpapers_[index];
        if (kind != Kind::All && (kind == Kind::Live) == one.video.empty()) {
            continue;
        }
        if (one.file == selected) {
            place = cards_.size();
        }
        Card card{
            .wallpaper = index,
            .view = std::make_shared<View>(),
            .picture = WallpaperView::create(one.small, playerOf(one.video)),
            .shade = std::make_shared<View>()
        };
        card.view->setClipsToBounds(true);
        card.view->layer()->setCornerRadius(cardRadius);
        card.view->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        card.view->setAccessibilityLabel(one.name);
        card.view->addSubview(card.picture);
        card.shade->setBackgroundColor(Color::black());
        card.shade->setUserInteractionEnabled(false);
        card.view->addSubview(card.shade);
        row_->insertSubview(card.view, 0);
        cards_.push_back(std::move(card));
    }
    selected_ = place;
    position_ = static_cast<double>(place);
    View::performWithoutAnimation([this] { this->place(); });
    settle();
}

const Wallpaper *WallpaperStrip::selected() const {
    return cards_.empty() ? nullptr : &wallpapers_[cards_[selected_].wallpaper];
}

lightmorph::Rect WallpaperStrip::openCard() {
    const auto &card = cards_[selected_].view;
    const auto origin = card->convertPointToView({}, shared_from_this()).value_or(lightmorph::Point{});
    const auto size = card->bounds().size;
    return {origin.x, origin.y, size.width, size.height};
}

void WallpaperStrip::place() {
    const double width = row_->bounds().size.width;
    // The wallpapers can be read before there is room for them, and enter() does this again.
    if (width <= 0) {
        return;
    }
    const double whole = 2 * padding + static_cast<double>(cards_.size()) * pitch - cardGap + wide - narrow;
    const double middle = padding + position_ * pitch + wide / 2;
    // The open one is in the middle, but for the first and the last ones.
    const double shift =
        whole <= width ? (whole - width) / 2 : std::clamp(middle - width / 2, 0.0, whole - width);
    double x = padding - shift;
    for (size_t index = 0; index < cards_.size(); ++index) {
        const double open = std::max(1 - std::abs(static_cast<double>(index) - position_), 0.0);
        const double own = narrow + open * (wide - narrow);
        const Card &card = cards_[index];
        card.view->setFrame({x, rowInset, own, cardHeight});
        card.picture->setFrame(card.view->bounds());
        card.picture->layoutIfNeeded();
        card.shade->setFrame(card.view->bounds());
        card.shade->setAlpha(shadeAlpha * (1 - open));
        x += own + cardGap;
    }
    ring_->setHidden(cards_.empty());
    name_->setText(cards_.empty() ? "" : selected()->name);
    if (cards_.empty()) {
        row_->setMask(nullptr);
        return;
    }
    placeRing();
    badge_->setFrame({badgeInset + ringWidth, badgeInset + ringWidth, badgeSize.width, badgeSize.height});
    const bool isOpen = position_ == static_cast<double>(selected_);
    badge_->setAlpha(isOpen && !selected()->video.empty() ? 1 : 0);

    const double before = std::clamp(shift, 0.0, fadeReach);
    const double after = std::clamp(whole - width - shift, 0.0, fadeReach);
    const auto edge = [](double beyond) { return Color::black().withAlphaComponent(beyond > 0 ? 0 : 1); };
    auto gradient = Gradient::linear(
        {{edge(before), 0},
         {Color::black(), before / width},
         {Color::black(), 1 - after / width},
         {edge(after), 1}},
        {0, 0.5},
        {1, 0.5}
    );
    if (fade_) {
        fade_->setGradient(std::move(gradient));
    } else {
        fade_ = GradientView::create(std::move(gradient));
    }
    fade_->setFrame(row_->bounds());
    if (row_->mask() != fade_) {
        row_->setMask(fade_);
    }
}

void WallpaperStrip::placeRing() {
    const auto frame = cards_[selected_].view->frame();
    ring_->setFrame(
        {frame.origin.x - ringWidth,
         frame.origin.y - ringWidth,
         frame.size.width + 2 * ringWidth,
         frame.size.height + 2 * ringWidth}
    );
}

void WallpaperStrip::select(size_t place) {
    if (place != selected_) {
        cards_[selected_].picture->pause();
        selected_ = place;
        // It opens with its card, and does not come from the other one.
        View::performWithoutAnimation([this] {
            badge_->setAlpha(0);
            placeRing();
        });
    }
    position_ = static_cast<double>(place);
    animateCards(*this, [this] { this->place(); }, {}, opening);
    settle();
}

void WallpaperStrip::settle() {
    if (settling_) {
        settling_->invalidate();
        settling_.reset();
    }
    if (!window() || cards_.empty() || !isIn_) {
        return;
    }
    settling_ = Timer::create(settlingTime, false, [this](auto &) {
        handlers_.prepare(selected()->file);
        cards_[selected_].picture->play();
    });
    window()->eventDispatcher()->addTimer(settling_);
}

void WallpaperStrip::choose() {
    if (cards_.empty()) {
        return;
    }
    handlers_.show(selected()->file, openCard());
    // Of a wallpaper that is not known, nothing tells it from a window.
    if (!source_ || (!before_ && hasWindow_)) {
        return;
    }
    const auto fresh = std::make_shared<ImageView>(repainted(*screen_, before_, *selected()->small));
    fresh->setFrame(source_->bounds());
    fresh->setAlpha(0);
    source_->contentView()->addSubview(fresh);
    View::animate(
        repainting,
        [&fresh] { fresh->setAlpha(1); },
        [old = std::exchange(behind_, fresh)](bool) {
            if (old) {
                old->removeFromSuperview();
            }
        }
    );
}

bool WallpaperStrip::handleKeyEvent(const KeyEvent &event) {
    if (!event.pressed || cards_.empty() || (event.modifiers & ~uint32_t{CapsLock})) {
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
            return Overlay::handleKeyEvent(event);
    }
}

void WallpaperStrip::scrolled(PanGestureRecognizer &gesture) {
    if (cards_.empty()) {
        return;
    }
    if (gesture.state() == GestureState::Began) {
        scrollStart_ = position_;
    }
    const auto way = gesture.translation();
    const double last = static_cast<double>(cards_.size() - 1);
    const double position = std::clamp(scrollStart_ - (way.x + way.y) / scrollStep, 0.0, last);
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

void WallpaperStrip::tapped(TapGestureRecognizer &gesture) {
    const auto point = gesture.locationInView(shared_from_this());
    if (gesture.state() != GestureState::Ended || !point) {
        return;
    }
    if (hitTest(*point).get() == this) {
        handlers_.close();
        return;
    }
    const auto place = convertPointToView(*point, row_);
    for (size_t index = 0; place && index < cards_.size(); ++index) {
        const auto frame = cards_[index].view->frame();
        if (place->x >= frame.origin.x && place->x < frame.origin.x + frame.size.width &&
            place->y >= frame.origin.y && place->y < frame.origin.y + frame.size.height) {
            index == selected_ ? choose() : select(index);
            return;
        }
    }
}

void WallpaperStrip::enter(lightmorph::Size room) {
    setFrame({0, 0, room.width, room.height});
    const double width = std::min(widest, std::round(room.width * partOfScreen));
    const lightmorph::Rect frame{
        std::round((room.width - width) / 2), room.height - footMargin - panelHeight, width, panelHeight
    };
    View::performWithoutAnimation([&] {
        panel_->setFrame({frame.origin.x, frame.origin.y + (isIn_ ? 0 : rise), width, panelHeight});
        kinds_->setFrame({width - padding - kindsWidth, padding, kindsWidth, headHeight});
        name_->setFrame({nameInset, padding, width - padding - kindsWidth - 2 * nameInset, headHeight});
        row_->setFrame({0, padding + headHeight + headGap - rowInset, width, rowHeight});
        nothing_->setFrame({0, 0, width, panelHeight});
        place();
    });
    if (isIn_) {
        return;
    }
    isIn_ = true;
    becomeFirstResponder();
    animateCards(*this, [&] {
        setAlpha(1);
        panel_->setFrame(frame);
    });
    // Most times they are there before it is read.
    View::animate(settlingTime, loadingDelay, AnimationOptions(), [this] { nothing_->setAlpha(1); });
    settle();
}

void WallpaperStrip::leave(std::function<void()> completion) {
    isIn_ = false;
    settle();
    setUserInteractionEnabled(false);
    resignFirstResponder();
    auto frame = panel_->frame();
    frame.origin.y += rise;
    animateCards(
        *this,
        [&] {
            setAlpha(0);
            panel_->setFrame(frame);
        },
        std::move(completion)
    );
}

void WallpaperStrip::cancel() {
    handlers_.close();
}

} // namespace dewmorph
