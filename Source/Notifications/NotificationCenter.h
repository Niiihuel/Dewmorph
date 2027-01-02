//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/NotificationList/NotificationList.h"
#include "Morphglass/Views/Widget/WidgetBoard.h"
#include "Notifications/CenterWidgets.h"
#include "Notifications/NotificationService.h"
#include <chrono>
#include <optional>
#include <set>

namespace dewmorph {

// What was told, in a column at the right of the screen: that of a Mac. The notifications of each program are
// in a pile, and the widgets that the user chose are under them. A press beside it closes it. Its glass is
// over the backdrop group of its window.
class NotificationCenter final : public morphglass::View,
                                 public morphglass::WidgetBoardDelegate,
                                 public morphglass::NotificationListDelegate {
    public:
    struct Handlers {
        NotificationActions notifications;
        std::function<std::vector<Charge>()> charges;
        // Of the plugins that are on.
        std::shared_ptr<PluginWidgets> plugins;
        bool hasGlassWidgets = false;
        // The user changed it: the time to keep it.
        std::function<void(const CenterLayout &layout)> arranged;
        // The user is done with it: whoever has it takes it away with `leave`.
        std::function<void()> close;
    };

    // It begins under `top`. Those that came until `seen` go below the others.
    static std::shared_ptr<NotificationCenter> create(
        Handlers handlers,
        CenterLayout layout,
        double top,
        std::optional<std::chrono::system_clock::time_point> seen
    );

    // All there are, the newest first.
    void setNotifications(const std::vector<Notification> &notifications);

    void setLayout(CenterLayout layout);

    void reloadBatteries();

    // The plugins have others, or the user wants them of glass, or not.
    void reloadWidgets(bool isGlass);

    // Once it is in its window, from beyond the edge of the screen.
    void enter();

    // `completion` is called once, also when it is asked to leave again.
    void leave(bool animated, std::function<void()> completion);

    // Whether its widgets were being edited.
    bool endEditing();

    const std::shared_ptr<morphglass::WidgetBoard> &board() const {
        return board_;
    }

    protected:
    void layoutSubviews() override;

    private:
    NotificationCenter() = default;

    void widgetBoardDidChange(morphglass::WidgetBoard &) override;

    void widgetBoardDidSelect(morphglass::WidgetBoard &, const morphglass::WidgetPlacement &placement) override;

    void widgetBoardWillDismissCenter(morphglass::WidgetBoard &) override;

    void widgetBoardDidDismissCenter(morphglass::WidgetBoard &) override;

    void notificationListDidSelect(
        morphglass::NotificationList &, const morphglass::NotificationItem &item
    ) override;

    void notificationListDidRemove(
        morphglass::NotificationList &, const std::vector<morphglass::NotificationItem> &items
    ) override;

    void finish();

    Handlers handlers_;
    CenterLayout layout_;
    double top_ = 0;
    std::vector<Notification> notifications_;
    // The arrivals of those that were cleared here, which are still told of until each one is taken away.
    std::set<uint64_t> cleared_;
    std::shared_ptr<morphglass::WidgetBoard> board_;
    std::function<void()> left_;
};

} // namespace dewmorph
