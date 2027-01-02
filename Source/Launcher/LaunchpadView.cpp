//
//  Created by niihuel on 2027/01/02.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Launcher/LaunchpadView.h"
#include "Language/Language.h"
#include "Launcher/LauncherParts.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/ContentUnavailable/ContentUnavailableView.h"
#include "Morphglass/Views/PageControl/PageControl.h"
#include "Morphglass/Views/SearchTextField/SearchTextField.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include "Notifications/NotificationCard.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr const char *screenGroup = "Launchpad";
constexpr size_t mostColumns = 7;
constexpr size_t mostRows = 5;
// The least of one application, and what it is centered in on a large screen.
constexpr lightmorph::Size leastTile{124, 124};
constexpr double widestTile = 190;
constexpr double iconSide = 80;
constexpr double iconGap = 8;
constexpr double tileText = 13;
constexpr double tileRadius = 18;
constexpr lightmorph::Size tileSize{120, 120};
constexpr lightmorph::Size fieldSize{240, 32};
// Under the island.
constexpr double fieldTop = 52;
constexpr double gridTop = fieldTop + fieldSize.height + 20;
constexpr double side = 40;
// Of the dots, over the Dock.
constexpr double foot = 62;
constexpr double dotsHeight = 28;
constexpr double nearer = 1.12;
// A step of the wheel of a mouse.
constexpr double scrollStep = 48;

} // namespace

class LaunchpadView::Field final : public KeyedField<SearchTextField> {};

std::shared_ptr<LaunchpadView> LaunchpadView::create(
    const std::shared_ptr<const Image> &picture, const std::shared_ptr<View> &root, Handlers handlers
) {
    std::shared_ptr<LaunchpadView> view(new LaunchpadView());
    auto *self = view.get();
    view->handlers_ = std::move(handlers);
    // Dark in both styles, with its names in white, as it was in macOS.
    view->setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
    const auto effect = BlurEffect::effectWithStyle(veil);
    if (picture) {
        view->source_ = makeBackdrop(screenGroup, picture);
        root->insertSubview(view->source_, 0);
        view->veil_ = std::make_shared<VisualEffectView>(effect, screenGroup);
    } else {
        view->veil_ =
            std::make_shared<VisualEffectView>(BlurEffect::effectWithStyle(BlurEffectStyle::SystemThickMaterialDark));
    }
    view->veil_->setUserInteractionEnabled(false);
    view->addSubview(view->veil_);
    view->content_ = std::make_shared<View>();
    view->addSubview(view->content_);

    view->scroll_ = std::make_shared<ScrollView>();
    view->scroll_->setBackgroundColor(Color::clear());
    view->scroll_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    view->scroll_->setShowsHorizontalScrollIndicator(false);
    view->scroll_->setShowsVerticalScrollIndicator(false);
    view->scroll_->setPagingEnabled(true);
    // The fingers move the pages, and the wheel of a mouse, which goes up and down, turns them.
    view->scroll_->panGestureRecognizer()->setAllowedScrollTypesMask(ScrollTypeMask::Continuous);
    view->scroll_->setDelegate(view);
    view->content_->addSubview(view->scroll_);
    view->nothing_ = std::make_shared<ContentUnavailableView>(ContentUnavailableConfiguration::search());
    view->nothing_->setUserInteractionEnabled(false);
    view->content_->addSubview(view->nothing_);

    view->field_ = std::make_shared<Field>();
    view->field_->setBorderStyle(TextFieldBorderStyle::None);
    view->field_->setFont(Font::systemFont(13));
    view->field_->setBackgroundColor(Color::withWhite(1, 0.14F));
    view->field_->layer()->setCornerRadius(fieldSize.height / 2);
    view->field_->setPlaceholder(tr("Search"));
    view->field_->press = [self](const KeyEvent &event) { return self->press(event); };
    view->field_->addAction([self](const auto &) { self->update(); }, ControlEvent::EditingChanged);
    view->content_->addSubview(view->field_);

    view->dots_ = std::make_shared<PageControl>();
    view->dots_->setHidesForSinglePage(true);
    view->dots_->setPageIndicatorTintColor(Color::label().withAlphaComponent(0.3F));
    view->dots_->setCurrentPageIndicatorTintColor(Color::label());
    view->dots_->addAction(
        [self](const auto &) { self->turn(static_cast<size_t>(self->dots_->currentPage())); },
        ControlEvent::ValueChanged
    );
    view->content_->addSubview(view->dots_);

    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(view, &LaunchpadView::tapped);
    view->addGestureRecognizer(tap);
    const auto wheel = std::make_shared<PanGestureRecognizer>();
    wheel->setAllowedScrollTypesMask(ScrollTypeMask::Discrete);
    wheel->setHysteresis(0);
    wheel->setShouldReceive([](const PointerEvent &) { return false; });
    wheel->addTarget(view, &LaunchpadView::wheeled);
    view->addGestureRecognizer(wheel);
    view->setAlpha(0);
    return view;
}

LaunchpadView::~LaunchpadView() {
    if (isIn_) {
        handlers_.veilDock(false);
    }
    if (source_) {
        source_->removeFromSuperview();
    }
}

void LaunchpadView::setApplications(std::vector<Application> applications) {
    selected_.reset();
    shown_.clear();
    for (const auto &tile : tiles_) {
        tile->removeFromSuperview();
    }
    tiles_.clear();
    applications_ = std::move(applications);
    for (size_t index = 0; index < applications_.size(); ++index) {
        const Application &one = applications_[index];
        const auto tile = std::make_shared<TileButton>();
        tile->focused = [this, index] {
            const auto place = std::ranges::find(shown_, index);
            if (place != shown_.end()) {
                select(static_cast<size_t>(place - shown_.begin()));
            }
        };
        ButtonConfiguration look;
        look.title = one.name;
        look.titleFont = Font::systemFont(tileText);
        look.foregroundColor = Color::label();
        look.image = one.icon ? Image::fromSource(
                                    one.icon->source(), one.icon->scale() * Application::iconSide / iconSide
                                )
                              : Image::systemNamed(
                                    "square.grid.2x2.fill", ImageSymbolConfiguration::withPointSize(iconSide * 2 / 3)
                                );
        // One that is not as large is in the middle of its place, with the name where the others have it.
        const double slack = std::max(0.0, (iconSide - look.image->size().height) / 2);
        look.imagePlacement = ButtonImagePlacement::Top;
        look.imagePadding = iconGap + slack;
        look.contentInsets = {slack, 6, 0, 6};
        look.cornerRadius = tileRadius;
        tile->setConfiguration(look);
        tile->setConfigurationUpdateHandler([](const std::shared_ptr<Button> &button) {
            auto configuration = *button->configuration();
            configuration.foregroundColor = Color::label();
            configuration.backgroundColor =
                button->isHighlighted() || button->isSelected() ? markColor() : Color::clear();
            button->setConfiguration(configuration);
        });
        tile->addAction(
            // A copy, since what is called takes this away.
            [this, id = one.id](const auto &) { std::function(handlers_.open)(std::string(id)); },
            ControlEvent::TouchUpInside
        );
        scroll_->addSubview(tile);
        tiles_.push_back(tile);
    }
    update();
}

size_t LaunchpadView::pages() const {
    const size_t each = columns_ * rows_;
    return std::max<size_t>(1, (shown_.size() + each - 1) / each);
}

void LaunchpadView::update() {
    const auto room = bounds().size;
    if (room.width <= 0) {
        return;
    }
    select({});
    const std::string text = field_->text();
    shown_ = findApplications(applications_, text, {});
    const lightmorph::Size area{room.width - 2 * side, std::max(room.height - gridTop - foot, leastTile.height)};
    const auto fit = [](double length, double least, size_t most) {
        return std::clamp<size_t>(static_cast<size_t>(std::max(length / least, 1.0)), 1, most);
    };
    columns_ = fit(area.width, leastTile.width, mostColumns);
    rows_ = fit(area.height, leastTile.height, mostRows);
    const double pitchX = std::min(area.width / static_cast<double>(columns_), widestTile);
    const double pitchY = area.height / static_cast<double>(rows_);
    const double start = (room.width - pitchX * static_cast<double>(columns_)) / 2;
    for (const auto &tile : tiles_) {
        tile->setHidden(true);
    }
    for (size_t place = 0; place < shown_.size(); ++place) {
        const auto page = static_cast<double>(place / (columns_ * rows_));
        const auto column = static_cast<double>(place % columns_);
        const auto row = static_cast<double>(place / columns_ % rows_);
        const auto &tile = tiles_[shown_[place]];
        tile->setHidden(false);
        tile->setFrame(
            {std::round(page * room.width + start + column * pitchX + (pitchX - tileSize.width) / 2),
             std::round(row * pitchY + (pitchY - tileSize.height) / 2),
             tileSize.width,
             tileSize.height}
        );
    }
    scroll_->setFrame({0, gridTop, room.width, area.height});
    scroll_->setContentSize({room.width * static_cast<double>(pages()), area.height});
    dots_->setNumberOfPages(static_cast<int>(pages()));
    dots_->setFrame({0, room.height - foot, room.width, dotsHeight});
    field_->setFrame({std::round((room.width - fieldSize.width) / 2), fieldTop, fieldSize.width, fieldSize.height});
    nothing_->setHidden(!shown_.empty() || text.empty());
    if (!nothing_->isHidden()) {
        nothing_->setConfiguration(
            std::make_shared<ContentUnavailableConfiguration>(ContentUnavailableConfiguration::search(text))
        );
        nothing_->setFrame(scroll_->frame());
    }
    page_ = 0;
    dots_->setCurrentPage(0);
    scroll_->setContentOffset({});
    if (!text.empty() && !shown_.empty()) {
        select(0);
    }
}

void LaunchpadView::select(std::optional<size_t> place) {
    if (selected_) {
        tiles_[shown_[*selected_]]->setSelected(false);
    }
    selected_ = place;
    if (selected_) {
        tiles_[shown_[*selected_]]->setSelected(true);
        turn(*selected_ / (columns_ * rows_));
    }
}

void LaunchpadView::turn(size_t page) {
    page = std::min(page, pages() - 1);
    if (page == page_) {
        return;
    }
    page_ = page;
    dots_->setCurrentPage(static_cast<int>(page_));
    scroll_->setContentOffset(
        {static_cast<double>(page_) * bounds().size.width, 0},
        isIn_ && !traitCollection().accessibilityReduceMotion
    );
}

void LaunchpadView::scrollViewDidScroll(ScrollView &scroll) {
    // One that turns by itself passes over those between.
    if (!scroll.isTracking() && !scroll.isDecelerating()) {
        return;
    }
    const double at = std::round(scroll.contentOffset().x / std::max(bounds().size.width, 1.0));
    page_ = static_cast<size_t>(std::clamp(at, 0.0, static_cast<double>(pages() - 1)));
    dots_->setCurrentPage(static_cast<int>(page_));
}

bool LaunchpadView::press(const KeyEvent &event) {
    if (event.modifiers & ~uint32_t{CapsLock}) {
        return false;
    }
    const size_t each = columns_ * rows_;
    const auto go = [&](size_t place) {
        if (!shown_.empty()) {
            // The first that is pressed selects, in the page that is seen.
            select(selected_ ? std::min(place, shown_.size() - 1) : page_ * each);
        }
        return true;
    };
    const size_t from = selected_.value_or(0);
    switch (event.key) {
        case Key::Left:
            return go(from - std::min<size_t>(from, 1));
        case Key::Right:
            return go(from + 1);
        case Key::Up:
            return go(from % each < columns_ ? from : from - columns_);
        case Key::Down:
            // Of the same page.
            return go(from % each + columns_ < each && from + columns_ < shown_.size() ? from + columns_ : from);
        case Key::PageUp:
        case Key::PageDown:
            select({});
            turn(event.key == Key::PageDown ? page_ + 1 : page_ - std::min<size_t>(page_, 1));
            return true;
        case Key::Return:
            // One that is held from before is not for this.
            if (selected_ && !event.repeats) {
                std::function(handlers_.open)(*selected());
            }
            return true;
        default:
            return false;
    }
}

void LaunchpadView::wheeled(PanGestureRecognizer &gesture) {
    if (gesture.state() == GestureState::Began) {
        wheelStart_ = page_;
    }
    const auto way = gesture.translation();
    const double wanted = static_cast<double>(wheelStart_) - std::round((way.x + way.y) / scrollStep);
    turn(static_cast<size_t>(std::max(wanted, 0.0)));
}

void LaunchpadView::tapped(TapGestureRecognizer &gesture) {
    const auto point = gesture.locationInView(shared_from_this());
    if (gesture.state() != GestureState::Ended || !point) {
        return;
    }
    const auto hit = hitTest(*point);
    if (hit.get() == this || hit == content_ || hit == scroll_) {
        handlers_.close();
    }
}

void LaunchpadView::cancel() {
    if (field_->text().empty()) {
        handlers_.close();
        return;
    }
    field_->setText("");
    update();
}

void LaunchpadView::setNear(bool isNear) {
    const double scale = isNear && !traitCollection().accessibilityReduceMotion ? nearer : 1;
    content_->setTransform(lightmorph::Transform3D::scale(scale, scale));
}

void LaunchpadView::enter(lightmorph::Size room) {
    const bool isResized = bounds().size.width != room.width || bounds().size.height != room.height;
    setFrame({0, 0, room.width, room.height});
    if (isResized || !isIn_) {
        View::performWithoutAnimation([&] {
            const auto &dock = handlers_.dock;
            veil_->setFrame({dock.left, 0, room.width - dock.left - dock.right, room.height - dock.bottom});
            content_->setBounds(bounds());
            content_->setCenter({room.width / 2, room.height / 2});
            update();
        });
    }
    if (!isIn_) {
        isIn_ = true;
        handlers_.veilDock(true);
        field_->becomeFirstResponder();
        View::performWithoutAnimation([this] { setNear(true); });
        View::animate(coming, [this] {
            setAlpha(1);
            setNear(false);
        });
    }
}

void LaunchpadView::leave(std::function<void()> completion) {
    isIn_ = false;
    handlers_.veilDock(false);
    setUserInteractionEnabled(false);
    field_->resignFirstResponder();
    View::animate(
        going,
        [this] {
            setAlpha(0);
            setNear(true);
        },
        [completion = std::move(completion)](bool) { completion(); }
    );
}

std::vector<std::string> LaunchpadView::shown() const {
    std::vector<std::string> ids;
    for (const size_t each : shown_) {
        ids.push_back(applications_[each].id);
    }
    return ids;
}

std::optional<std::string> LaunchpadView::selected() const {
    return selected_ ? std::optional(applications_[shown_[*selected_]].id) : std::nullopt;
}

} // namespace dewmorph
