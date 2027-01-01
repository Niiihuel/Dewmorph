//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Menus/EdgeFade.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Notifications/NotificationCard.h"
#include <map>
#include <set>

namespace morphglass {
class TapGestureRecognizer;
}

namespace dewmorph {

// The notifications that are kept, in a column at the right of the screen without a panel behind it, as on a
// Mac. Those of a program are in a pile, which a press opens. It covers the screen while it is there, and a
// press beside the cards closes it.
class NotificationCenter final : public morphglass::View, public morphglass::ScrollViewDelegate {
    public:
    // Its glass is over the picture of the screen of this group. It begins under `top`.
    static std::shared_ptr<NotificationCenter> create(
        NotificationActions actions, std::optional<std::string> group, double top, std::function<void()> close
    );

    // All there are, the newest first.
    void setNotifications(std::vector<Notification> notifications);

    // Once it is in its view: from beyond the edge of the screen, or where it is going to be, when some of
    // them are there already.
    void enter(bool isInPlace);

    void leave(bool animated, const std::function<void()> &completion);

    // From the top, those that are not behind another.
    std::vector<std::shared_ptr<NotificationCard>> cards() const;

    // Of the programs whose piles are open, and of all.
    std::vector<std::shared_ptr<morphglass::View>> buttons() const;

    protected:
    void layoutSubviews() override;

    private:
    // Over the cards of an open pile.
    struct Header {
        std::shared_ptr<morphglass::View> name;
        std::shared_ptr<morphglass::View> less;
        std::shared_ptr<morphglass::View> clear;
    };

    NotificationCenter() = default;

    void scrollViewDidScroll(morphglass::ScrollView &) override {
        updateEdges();
    }

    // Puts all of them where they go now.
    void update();

    std::shared_ptr<NotificationCard> makeCard();

    // What the press of a card does: it opens its pile, or itself.
    void press(const NotificationCard &card);

    void clear(const std::string &program);

    void setOpen(const std::string &program, bool isOpen);

    std::shared_ptr<morphglass::View> makeButton(const std::string &title, std::function<void()> action);

    Header makeHeader(const Notification &notification);

    void layoutColumn();

    // The fade, and what is out of sight, which is not drawn.
    void updateEdges();

    void tapped(morphglass::TapGestureRecognizer &gesture);

    NotificationActions actions_;
    std::optional<std::string> group_;
    double top_ = 0;
    std::function<void()> close_;
    morphglass::CalendarLocale dates_;
    std::vector<Notification> notifications_;
    // The programs whose piles are open.
    std::set<std::string> open_;
    std::map<uint32_t, std::shared_ptr<NotificationCard>> cards_;
    std::map<std::string, Header> headers_;
    std::shared_ptr<morphglass::View> clearAll_;
    std::shared_ptr<morphglass::View> nothing_;
    // Under the notifications, as the widgets of a Mac.
    std::shared_ptr<morphglass::View> calendar_;
    // It has the list and nothing else, for its mask.
    std::shared_ptr<morphglass::View> column_;
    std::shared_ptr<morphglass::ScrollView> list_;
    EdgeFade fade_;
    bool isIn_ = false;
};

} // namespace dewmorph
