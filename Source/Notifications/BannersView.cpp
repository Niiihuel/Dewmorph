//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Notifications/BannersView.h"
#include "Images/Pixels.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>
#include <ranges>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double width = NotificationCard::width;
constexpr double gap = NotificationCard::gap;
constexpr const char *desktopGroup = "Banners";
// Around them, for the glass to bend what is beside it.
constexpr double desktopMargin = 64;

// One that waits for an answer is not put behind another.
std::string pileOf(const Notification &notification) {
    return notification.duration > 0 ? notification.entry : "#" + std::to_string(notification.id);
}

} // namespace

std::shared_ptr<BannersView>
BannersView::create(NotificationActions actions, Picture picture, double top, std::function<void()> moved) {
    std::shared_ptr<BannersView> view(new BannersView());
    view->actions_ = std::move(actions);
    view->picture_ = std::move(picture);
    view->top_ = top;
    view->moved_ = std::move(moved);
    return view;
}

void BannersView::setNotifications(std::vector<Notification> notifications) {
    notifications_ = std::move(notifications);
    update();
}

void BannersView::setHeld(bool isHeld) {
    if (isHeld_ != isHeld) {
        isHeld_ = isHeld;
        update();
    }
}

void BannersView::skip() {
    if (!notifications_.empty()) {
        last_ = std::max(last_, notifications_.front().arrival);
        update();
    }
}

void BannersView::update() {
    const auto old = std::exchange(banners_, {});
    std::map<std::string, size_t> piles;
    double bottom = top_;
    bool hasNew = false;
    for (const Notification &each : notifications_) {
        const auto known = std::ranges::find_if(old, [&](const auto &banner) {
            return banner->notification().id == each.id;
        });
        const bool isKnown = known != old.end();
        const bool isNew = each.arrival > last_ && (!isQuiet_ || each.isUrgent);
        if (isHeld_ || (!isKnown && !isNew)) {
            continue;
        }
        size_t &before = piles[pileOf(each)];
        if (before == NotificationCard::mostInPile) {
            continue;
        }
        const auto banner = isKnown ? *known : makeBanner();
        if (isNew) {
            banner->show(each, {});
            hasNew = true;
        }
        bottom += before ? NotificationCard::pileStep : gap + banner->height();
        // One is always there.
        if (!banners_.empty() && bottom > bounds().size.height) {
            if (!isKnown) {
                banner->removeFromSuperview();
            }
            break;
        }
        ++before;
        banners_.push_back(banner);
    }
    if (hasNew) {
        // The newest over the others.
        for (const auto &banner : banners_ | std::views::reverse) {
            addSubview(banner);
        }
    }
    if (!isHeld_ && !notifications_.empty()) {
        last_ = std::max(last_, notifications_.front().arrival);
    }
    for (const auto &banner : old) {
        if (std::ranges::find(banners_, banner) == banners_.end()) {
            leave(banner);
        }
    }
    for (const Notification &each : notifications_) {
        const bool isShown = std::ranges::any_of(banners_, [&](const auto &banner) {
            return banner->notification().id == each.id;
        });
        if (each.isTransient && each.arrival <= last_ && !isShown) {
            actions_.expire(each.id);
        }
    }
    place();
}

std::shared_ptr<NotificationCard> BannersView::makeBanner() {
    if (!desktop_) {
        takeDesktop();
    }
    const auto banner =
        makeGlass<NotificationCard>(desktop_ ? std::optional<std::string>(desktopGroup) : std::nullopt);
    const auto with = [this, weak = std::weak_ptr(banner)](auto act) {
        return [this, weak, act = std::move(act)](const auto &...more) {
            if (const auto banner = weak.lock()) {
                // The banner may be another one's by then.
                const Notification notification = banner->notification();
                finish(banner);
                act(notification, more...);
            }
        };
    };
    banner->open = with([this](const Notification &one) { actions_.open(one); });
    banner->invoke =
        with([this](const Notification &one, const std::string &action) { actions_.invoke(one.id, action); });
    banner->close = with([this](const Notification &one) { actions_.remove(one.id); });
    banner->end = with([this](const Notification &one) {
        if (one.isTransient) {
            actions_.expire(one.id);
        }
    });
    addSubview(banner);
    return banner;
}

void BannersView::place() {
    const double x = bounds().size.width - gap - width;
    placedWidth_ = bounds().size.width;
    bottom_ = top_;
    std::vector<std::vector<std::shared_ptr<NotificationCard>>> piles;
    for (const auto &banner : banners_) {
        const auto pile = std::ranges::find_if(piles, [&](const auto &each) {
            return pileOf(each.front()->notification()) == pileOf(banner->notification());
        });
        if (pile == piles.end()) {
            piles.push_back({banner});
        } else {
            pile->push_back(banner);
        }
    }
    for (const auto &pile : piles) {
        bottom_ = NotificationCard::pile(pile, {x, bottom_ + gap});
    }
    for (const auto &banner : banners_) {
        if (banner->frame().size.width == 0) {
            // It comes from beyond the edge.
            View::performWithoutAnimation([&] {
                auto frame = banner->goal();
                banner->settle();
                frame.origin.x = bounds().size.width + gap;
                banner->setFrame(frame);
            });
        }
    }
    if (!banners_.empty()) {
        animateCards(*this, [&] {
            for (const auto &banner : banners_) {
                banner->settle();
            }
        });
    }
    moved_();
}

void BannersView::leave(const std::shared_ptr<NotificationCard> &banner) {
    ++leaving_;
    // What takes their place comes over them.
    const auto edge = isHeld_ ? std::nullopt : std::optional(bounds().size.width + gap);
    banner->leave(edge, [this, weak = weak_from_this()] {
        const auto self = weak.lock();
        if (self && --leaving_ == 0 && banners_.empty() && desktop_) {
            desktop_->removeFromSuperview();
            desktop_.reset();
            desktopPicture_.reset();
        }
    });
}

void BannersView::finish(const std::shared_ptr<NotificationCard> &banner) {
    if (std::erase(banners_, banner)) {
        leave(banner);
        place();
    }
}

// shortcut: it stays as it was when the first one came, as with the menus.
void BannersView::takeDesktop() {
    const double x = std::max(bounds().size.width - width - gap - desktopMargin, 0.0);
    const auto picture = picture_({x, 0, bounds().size.width - x, bounds().size.height});
    if (!picture) {
        return;
    }
    const auto image = std::make_shared<ImageView>();
    image->setImage(picture);
    const auto source = BackdropSourceView::create(desktopGroup);
    const auto size = picture->size();
    source->setFrame({x, 0, size.width, size.height});
    image->setFrame({0, 0, size.width, size.height});
    source->contentView()->addSubview(image);
    source->setUserInteractionEnabled(false);
    insertSubview(source, 0);
    desktop_ = source;
    desktopPicture_ = picture;
}

std::shared_ptr<const Image>
BannersView::cleared(std::shared_ptr<const Image> picture, lightmorph::Point origin) const {
    if (!picture || !desktop_) {
        return picture;
    }
    const auto pixels = [](const Image &image) {
        const auto size = image.pixelSize();
        std::vector<uint8_t> bytes;
        image.source()->rasterize(
            static_cast<size_t>(size.width), static_cast<size_t>(size.height), size, bytes
        );
        return bytes;
    };
    auto whole = pixels(*picture);
    const auto part = pixels(*desktopPicture_);
    const auto size = picture->pixelSize();
    const auto partSize = desktopPicture_->pixelSize();
    const auto width = std::lround(size.width);
    const auto partWidth = std::lround(partSize.width);
    const auto left = std::lround((desktop_->frame().origin.x - origin.x) * picture->scale());
    const auto top = std::lround((desktop_->frame().origin.y - origin.y) * picture->scale());
    const auto from = std::max(left, 0L);
    const auto until = std::min(left + partWidth, width);
    for (long y = std::max(top, 0L);
         from < until && y < std::min(std::lround(size.height), top + std::lround(partSize.height));
         ++y) {
        std::memcpy(
            &whole[4 * (y * width + from)],
            &part[4 * ((y - top) * partWidth + from - left)],
            4 * (until - from)
        );
    }
    std::vector<uint32_t> values(whole.size() / 4);
    std::memcpy(values.data(), whole.data(), whole.size());
    return Image::fromSource(
        std::make_shared<Pixels>(width, std::lround(size.height), std::move(values), true), picture->scale()
    );
}

lightmorph::Rect BannersView::takenRect() const {
    if (banners_.empty()) {
        return {};
    }
    return {bounds().size.width - gap - width, top_ + gap, width, bottom_ - top_ - gap};
}

std::vector<std::shared_ptr<View>> BannersView::banners() const {
    std::vector<std::shared_ptr<View>> front;
    std::ranges::copy_if(banners_, std::back_inserter(front), [](const auto &each) {
        return !each->isBehind();
    });
    return front;
}

void BannersView::layoutSubviews() {
    View::layoutSubviews();
    if (bounds().size.width != placedWidth_) {
        place();
    }
}

std::shared_ptr<View> BannersView::hitTest(lightmorph::Point point) {
    const auto hit = View::hitTest(point);
    return hit.get() == this ? nullptr : hit;
}

} // namespace dewmorph
