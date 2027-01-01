//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Notifications/NotificationCenter.h"
#include "Language/Language.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/CalendarView/CalendarView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Status/Clock.h"
#include <algorithm>
#include <cmath>
#include <ranges>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double width = NotificationCard::width;
constexpr double gap = NotificationCard::gap;
// Beside the cards in the list, for their shadow.
constexpr double side = 40;
constexpr double buttonHeight = 28;
constexpr double buttonMargin = 14;
constexpr double textSize = 13;
constexpr double nothingHeight = 60;
constexpr double calendarMargin = 14;
constexpr double fadeDuration = 0.2;

// On glass, as wide as its text.
std::shared_ptr<View> onGlass(const std::shared_ptr<View> &content, const std::optional<std::string> &group) {
    const auto glass = makeGlass(group);
    glass->setContinuousCornerRadius(buttonHeight / 2);
    const double fitting = std::ceil(content->sizeThatFits({width, buttonHeight}).width) + 2 * buttonMargin;
    glass->setFrame({0, 0, std::min(fitting, width / 2), buttonHeight});
    glass->contentView()->addSubview(content);
    return glass;
}

std::shared_ptr<Label> makeText(const std::string &text, Color color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(textSize, FontWeight::Semibold));
    label->setTextColor(color);
    label->setText(text);
    label->setTextAlignment(TextAlignment::Center);
    return label;
}

void move(View &view, double x, double y) {
    const auto size = view.bounds().size;
    view.setFrame({x, y, size.width, size.height});
}

} // namespace

std::shared_ptr<NotificationCenter> NotificationCenter::create(
    NotificationActions actions, std::optional<std::string> group, double top, std::function<void()> close
) {
    std::shared_ptr<NotificationCenter> view(new NotificationCenter());
    view->actions_ = std::move(actions);
    view->group_ = std::move(group);
    view->top_ = top;
    view->close_ = std::move(close);
    view->dates_ = regionalDates();
    view->column_ = std::make_shared<View>();
    view->list_ = std::make_shared<ScrollView>();
    view->list_->setBackgroundColor(Color::clear());
    view->list_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    view->list_->setShowsVerticalScrollIndicator(false);
    view->list_->setDelegate(view);
    view->column_->addSubview(view->list_);
    view->addSubview(view->column_);
    view->clearAll_ = view->makeButton(tr("Clear All"), [self = view.get()] { self->actions_.removeAll(); });
    view->list_->addSubview(view->clearAll_);
    const auto nothing = makeGlass(view->group_);
    nothing->setContinuousCornerRadius(nothingHeight / 2);
    const auto text = makeText(tr("No Notifications"), Color::secondaryLabel());
    text->setFrame({0, 0, width, nothingHeight});
    nothing->contentView()->addSubview(text);
    nothing->setFrame({side, gap, width, nothingHeight});
    view->nothing_ = nothing;
    view->list_->addSubview(nothing);
    const auto calendar = std::make_shared<CalendarView>();
    calendar->setLocale(view->dates_);
    calendar->setWantsDecorations(false);
    constexpr double room = width - 2 * calendarMargin;
    const double tall = std::ceil(calendar->sizeThatFits({room, 0}).height);
    calendar->setFrame({calendarMargin, calendarMargin, room, tall});
    view->calendar_ = makeGlass(view->group_);
    view->calendar_->setFrame({0, 0, width, tall + 2 * calendarMargin});
    const auto glass = std::static_pointer_cast<VisualEffectView>(view->calendar_);
    glass->setContinuousCornerRadius(NotificationCard::cornerRadius);
    glass->contentView()->addSubview(calendar);
    view->list_->addSubview(glass);
    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(view, &NotificationCenter::tapped);
    view->addGestureRecognizer(tap);
    return view;
}

std::shared_ptr<View> NotificationCenter::makeButton(const std::string &title, std::function<void()> action) {
    const auto button = makeCapsule(title, ButtonConfiguration::capsule, Color::clear());
    button->addAction(
        [action = std::move(action)](const auto &) {
            // It may take the button away.
            const auto act = action;
            act();
        },
        ControlEvent::TouchUpInside
    );
    const auto glass = onGlass(button, group_);
    button->setFrame(glass->bounds());
    return glass;
}

NotificationCenter::Header NotificationCenter::makeHeader(const Notification &notification) {
    const auto text = makeText(notification.application, Color::label());
    const auto name = onGlass(text, group_);
    text->setFrame(name->bounds());
    const std::string program = notification.entry;
    Header header{
        .name = name,
        .less = makeButton(tr("Show Less"), [this, program] { setOpen(program, false); }),
        .clear = makeButton(tr("Clear"), [this, program] { clear(program); })
    };
    for (const auto &each : {header.name, header.less, header.clear}) {
        each->setAlpha(0);
        list_->insertSubview(each, 0);
    }
    return header;
}

std::shared_ptr<NotificationCard> NotificationCenter::makeCard() {
    const auto card = makeGlass<NotificationCard>(group_);
    const auto with = [weak = std::weak_ptr(card)](auto act) {
        return [weak, act = std::move(act)](const auto &...more) {
            if (const auto card = weak.lock()) {
                act(*card, more...);
            }
        };
    };
    card->open = with([this](const NotificationCard &one) { press(one); });
    card->invoke = with([this](const NotificationCard &one, const std::string &action) {
        actions_.invoke(one.notification().id, action);
    });
    card->close = with([this](const NotificationCard &one) {
        if (one.look().others) {
            clear(one.notification().entry);
        } else {
            actions_.remove(one.notification().id);
        }
    });
    list_->addSubview(card);
    return card;
}

void NotificationCenter::press(const NotificationCard &card) {
    // The card may show another one by then.
    const Notification notification = card.notification();
    if (card.look().others) {
        setOpen(notification.entry, true);
    } else {
        actions_.open(notification);
    }
}

void NotificationCenter::clear(const std::string &program) {
    // Each one that goes comes back here with those that are left.
    const auto all = notifications_;
    for (const Notification &each : all) {
        if (each.entry == program) {
            actions_.remove(each.id);
        }
    }
}

void NotificationCenter::setOpen(const std::string &program, bool isOpen) {
    if (isOpen) {
        open_.insert(program);
    } else {
        open_.erase(program);
    }
    update();
}

void NotificationCenter::setNotifications(std::vector<Notification> notifications) {
    notifications_ = std::move(notifications);
    update();
}

void NotificationCenter::update() {
    const auto lifetime = shared_from_this();
    std::vector<std::vector<const Notification *>> programs;
    for (const Notification &each : notifications_) {
        const auto known =
            std::ranges::find_if(programs, [&](const auto &all) { return all.front()->entry == each.entry; });
        if (known == programs.end()) {
            programs.push_back({&each});
        } else {
            known->push_back(&each);
        }
    }
    const auto now = currentCalendarDate();
    const auto old = std::exchange(cards_, {});
    auto oldHeaders = std::exchange(headers_, {});
    std::vector<std::shared_ptr<NotificationCard>> arrived;
    std::vector<std::function<void()>> moves;
    double y = gap;
    for (const auto &all : programs) {
        const Notification &first = *all.front();
        const bool isPile = all.size() > 1 && !open_.contains(first.entry);
        if (all.size() == 1) {
            open_.erase(first.entry);
        } else if (!isPile) {
            const auto known = oldHeaders.find(first.entry);
            const bool isNew = known == oldHeaders.end();
            const Header header = isNew ? makeHeader(first) : known->second;
            headers_.emplace(first.entry, header);
            const double clearX = side + width - header.clear->bounds().size.width;
            const double lessX = clearX - gap - header.less->bounds().size.width;
            const auto put = [=] {
                move(*header.name, side, y);
                move(*header.less, lessX, y);
                move(*header.clear, clearX, y);
            };
            if (isNew) {
                View::performWithoutAnimation(put);
            }
            moves.push_back([=] {
                put();
                for (const auto &each : {header.name, header.less, header.clear}) {
                    each->setAlpha(1);
                }
            });
            y += buttonHeight + gap;
        }
        std::vector<std::shared_ptr<NotificationCard>> cards;
        for (const Notification *each : all) {
            const auto known = old.find(each->id);
            // Those that nobody sees are made when the pile opens.
            if (known == old.end() && isPile && cards.size() >= NotificationCard::mostInPile) {
                continue;
            }
            const auto card = known == old.end() ? makeCard() : known->second;
            const NotificationCard::Look look{
                .isWhole = !isPile,
                .others = isPile && cards.empty() ? all.size() - 1 : 0,
                .time = momentText(each->time, now, dates_)
            };
            const bool isNew = known == old.end();
            if (isNew || card->notification().arrival != each->arrival || card->look() != look) {
                card->show(*each, look);
            }
            if (isNew) {
                // From behind the others of an open pile, or as the ones that come.
                const bool wasThere = isIn_ && !cards.empty() && cards.front()->frame().size.width > 0;
                const auto start = wasThere ? cards.front()->frame() : lightmorph::Rect{};
                arrived.push_back(card);
                if (wasThere) {
                    View::performWithoutAnimation([&] {
                        card->setFrame(start);
                        card->setAlpha(0);
                    });
                }
            }
            cards_.emplace(each->id, card);
            cards.push_back(card);
            if (!isPile) {
                card->place({side, y});
                y += card->height() + gap;
            }
        }
        if (isPile) {
            y = NotificationCard::pile(cards, {side, y}) + gap;
        }
    }
    if (!arrived.empty()) {
        // The newest over the others.
        for (const Notification &each : notifications_ | std::views::reverse) {
            if (const auto card = cards_.find(each.id); card != cards_.end()) {
                list_->addSubview(card->second);
            }
        }
    }
    for (const auto &card : arrived) {
        if (card->frame().size.width == 0) {
            View::performWithoutAnimation([&] {
                card->settle();
                if (isIn_) {
                    auto frame = card->goal();
                    frame.origin.x += width + side;
                    card->setFrame(frame);
                }
            });
        }
    }
    const bool hasClear = programs.size() > 1;
    const auto clearSize = clearAll_->bounds().size;
    const double clearY = y;
    y += hasClear ? clearSize.height + gap : 0;
    y += programs.empty() ? nothingHeight + gap : 0;
    const double calendarY = y;
    y += calendar_->bounds().size.height + gap;
    const auto change = [&] {
        for (const auto &act : moves) {
            act();
        }
        for (const auto &[id, card] : cards_) {
            card->settle();
        }
        for (const auto &[program, header] : oldHeaders) {
            if (!headers_.contains(program)) {
                for (const auto &each : {header.name, header.less, header.clear}) {
                    each->setAlpha(0);
                }
            }
        }
        move(*clearAll_, side + width - clearSize.width, clearY);
        clearAll_->setAlpha(hasClear ? 1 : 0);
        nothing_->setAlpha(programs.empty() ? 1 : 0);
        move(*calendar_, side, calendarY);
    };
    clearAll_->setUserInteractionEnabled(hasClear);
    nothing_->setUserInteractionEnabled(programs.empty());
    if (isIn_) {
        std::vector<std::shared_ptr<View>> gone;
        for (const auto &[program, header] : oldHeaders) {
            if (!headers_.contains(program)) {
                gone.insert(gone.end(), {header.name, header.less, header.clear});
            }
        }
        animateCards(*this, change, [gone] {
            for (const auto &each : gone) {
                each->removeFromSuperview();
            }
        });
    } else {
        View::performWithoutAnimation(change);
    }
    for (const auto &[id, card] : old) {
        if (!cards_.contains(id)) {
            card->leave(side + width + side);
        }
    }
    list_->setContentSize({side + width + gap, y});
    const double end = std::max(0.0, y - list_->bounds().size.height);
    if (list_->contentOffset().y > end) {
        list_->setContentOffset({0, end}, isIn_);
    }
    updateEdges();
}

void NotificationCenter::updateEdges() {
    const double height = list_->bounds().size.height;
    const double offset = list_->contentOffset().y;
    for (const auto &[id, card] : cards_) {
        const auto &goal = card->goal();
        card->setHidden(
            goal.origin.y > offset + height + side || goal.origin.y + goal.size.height < offset - side
        );
    }
    fade_.update(*column_, *list_, list_->contentSize().height > height);
}

void NotificationCenter::layoutColumn() {
    const auto size = bounds().size;
    const double whole = side + width + gap;
    column_->setFrame(
        {isIn_ ? size.width - whole : size.width, top_, whole, std::max(0.0, size.height - top_)}
    );
    list_->setFrame(column_->bounds());
}

void NotificationCenter::layoutSubviews() {
    View::layoutSubviews();
    layoutColumn();
    updateEdges();
}

void NotificationCenter::enter(bool isInPlace) {
    layoutIfNeeded();
    isIn_ = true;
    if (isInPlace) {
        View::performWithoutAnimation([this] {
            layoutColumn();
            column_->setAlpha(0);
        });
        View::animate(fadeDuration, [this] { column_->setAlpha(1); });
        return;
    }
    animateCards(*this, [this] { layoutColumn(); });
}

void NotificationCenter::leave(bool animated, const std::function<void()> &completion) {
    if (!isIn_) {
        return;
    }
    isIn_ = false;
    setUserInteractionEnabled(false);
    if (animated) {
        animateCards(*this, [this] { layoutColumn(); }, completion);
    } else {
        completion();
    }
}

void NotificationCenter::tapped(TapGestureRecognizer &gesture) {
    const auto point = gesture.locationInView(shared_from_this());
    if (gesture.state() != GestureState::Ended || !point) {
        return;
    }
    for (auto hit = hitTest(*point); hit && hit.get() != this; hit = hit->superview()) {
        if (std::dynamic_pointer_cast<VisualEffectView>(hit)) {
            return;
        }
    }
    close_();
}

std::vector<std::shared_ptr<NotificationCard>> NotificationCenter::cards() const {
    std::vector<std::shared_ptr<NotificationCard>> front;
    for (const auto &[id, card] : cards_) {
        if (!card->isBehind()) {
            front.push_back(card);
        }
    }
    std::ranges::sort(front, {}, [](const auto &card) { return card->goal().origin.y; });
    return front;
}

std::vector<std::shared_ptr<View>> NotificationCenter::buttons() const {
    std::vector<std::shared_ptr<View>> all;
    for (const auto &[program, header] : headers_) {
        all.insert(all.end(), {header.less, header.clear});
    }
    all.push_back(clearAll_);
    return all;
}

} // namespace dewmorph
