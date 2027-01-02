//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Notifications/NotificationCenter.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Plugins/PluginWidgets.h"
#include <algorithm>
#include <ranges>

namespace dewmorph {

using namespace morphglass;

namespace {

constexpr double fallbackSymbol = 20;

std::vector<WidgetPlacement> placements(const std::vector<CenterWidget> &widgets) {
    std::vector<WidgetPlacement> result;
    for (const CenterWidget &widget : widgets) {
        result.push_back({std::to_string(result.size() + 1), widget.kind, widget.family, {}});
    }
    return result;
}

} // namespace

std::shared_ptr<NotificationCenter> NotificationCenter::create(
    Handlers handlers,
    CenterLayout layout,
    double top,
    std::optional<std::chrono::system_clock::time_point> seen
) {
    std::shared_ptr<NotificationCenter> view(new NotificationCenter());
    view->handlers_ = std::move(handlers);
    view->layout_ = std::move(layout);
    view->top_ = top;
    view->board_ = WidgetBoard::create(
        centerWidgets(view->handlers_.charges, view->handlers_.plugins.get(), view->handlers_.hasGlassWidgets)
    );
    // shortcut: those of the desktop are in a program of its own, with its own gallery, and none is dragged
    // there from here; send it what is dropped, and where, when someone misses it.
    view->board_->setHasDesktop(false);
    view->board_->setSuggestions(
        {{"calendar", WidgetFamily::Large},
         {"clock", WidgetFamily::Small},
         {"batteries", WidgetFamily::Medium}}
    );
    // It tells of the desktop.
    view->board_->setShowsIntroduction(false);
    view->board_->setCenterWidgets(placements(view->layout_.widgets));
    view->board_->notifications()->setSeenDate(seen);
    view->board_->notifications()->setDelegate(view);
    view->board_->setDelegate(view);
    view->addSubview(view->board_);
    return view;
}

void NotificationCenter::setNotifications(const std::vector<Notification> &notifications) {
    notifications_ = notifications;
    const auto isCleared = [this](const Notification &one) { return cleared_.contains(one.arrival); };
    std::erase_if(cleared_, [&](uint64_t arrival) {
        return std::ranges::find(notifications_, arrival, &Notification::arrival) == notifications_.end();
    });
    std::erase_if(notifications_, isCleared);
    static const auto fallback =
        Image::systemNamed("bell.fill", ImageSymbolConfiguration::withPointSize(fallbackSymbol))
            ->withTintColor(Color::secondaryLabel());
    std::vector<NotificationItem> items;
    for (const Notification &each : notifications_) {
        std::shared_ptr<Menu> actions;
        if (!each.actions.empty()) {
            std::vector<std::shared_ptr<MenuElement>> rows;
            for (const auto &action : each.actions) {
                rows.push_back(
                    Action::create(
                        action.title,
                        [invoke = handlers_.notifications.invoke,
                         id = each.id,
                         key = action.key](const auto &) { invoke(id, key); }
                    )
                );
            }
            actions = Menu::create(std::move(rows));
        }
        items.push_back(
            {.identifier = std::to_string(each.id),
             .group = each.entry.empty() ? each.application : each.entry,
             .groupTitle = each.application,
             .icon = each.image ? each.image : fallback,
             .title = each.title,
             .body = each.text,
             .date = std::chrono::current_zone()->to_sys(each.time, std::chrono::choose::latest),
             .actions = std::move(actions)}
        );
    }
    board_->notifications()->setItems(std::move(items), board_->showsCenter());
}

void NotificationCenter::setLayout(CenterLayout layout) {
    // What it told of itself comes back here.
    if (layout_ != layout) {
        layout_ = std::move(layout);
        board_->setCenterWidgets(placements(layout_.widgets));
    }
}

void NotificationCenter::reloadBatteries() {
    board_->reloadWidgets("batteries");
}

void NotificationCenter::reloadWidgets(bool isGlass) {
    board_->setWidgets(centerWidgets(handlers_.charges, handlers_.plugins.get(), isGlass));
}

void NotificationCenter::widgetBoardDidSelect(WidgetBoard &, const WidgetPlacement &placement) {
    if (handlers_.plugins) {
        handlers_.plugins->press(placement.kind);
    }
}

void NotificationCenter::enter() {
    layoutIfNeeded();
    board_->showCenter();
}

void NotificationCenter::leave(bool animated, std::function<void()> completion) {
    if (!left_) {
        left_ = std::move(completion);
    }
    setUserInteractionEnabled(false);
    if (!animated) {
        finish();
    } else {
        board_->dismissCenter();
    }
}

bool NotificationCenter::endEditing() {
    const bool isEditing = board_->isEditing();
    board_->dismissGallery();
    return isEditing;
}

void NotificationCenter::finish() {
    if (const auto left = std::exchange(left_, nullptr)) {
        left();
    }
}

void NotificationCenter::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    board_->setFrame({0, top_, size.width, std::max(0.0, size.height - top_)});
}

void NotificationCenter::widgetBoardDidChange(WidgetBoard &board) {
    layout_.widgets.clear();
    for (const WidgetPlacement &each : board.centerWidgets()) {
        layout_.widgets.push_back({each.kind, each.family});
    }
    handlers_.arranged(layout_);
}

void NotificationCenter::widgetBoardWillDismissCenter(WidgetBoard &) {
    // The user did it, and not whoever has it.
    if (!left_) {
        handlers_.close();
    }
}

void NotificationCenter::widgetBoardDidDismissCenter(WidgetBoard &) {
    finish();
}

void NotificationCenter::notificationListDidSelect(NotificationList &, const NotificationItem &item) {
    const auto found = std::ranges::find_if(notifications_, [&](const Notification &one) {
        return std::to_string(one.id) == item.identifier;
    });
    if (found != notifications_.end()) {
        // It may close this.
        const auto open = handlers_.notifications.open;
        open(Notification(*found));
    }
}

void NotificationCenter::notificationListDidRemove(
    NotificationList &list, const std::vector<NotificationItem> &items
) {
    std::vector<uint32_t> ids;
    for (const Notification &each : notifications_) {
        if (std::ranges::find(items, std::to_string(each.id), &NotificationItem::identifier) != items.end()) {
            cleared_.insert(each.arrival);
            ids.push_back(each.id);
        }
    }
    if (list.items().empty()) {
        handlers_.notifications.removeAll();
        return;
    }
    for (const uint32_t id : ids) {
        handlers_.notifications.remove(id);
    }
}

} // namespace dewmorph
