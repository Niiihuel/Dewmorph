//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Notifications/NotificationCard.h"
#include <set>

namespace dewmorph {

// The notifications as they come, on glass at the right under the header, the newest first and those of a
// program in a pile. Each one stays for its time, or while the pointer is on it, and as many as there is room
// for. After that they are in the notification center.
class BannersView final : public morphglass::View {
    public:
    // What the screen shows in a part of it, or null when it cannot be known.
    using Picture = std::function<std::shared_ptr<const morphglass::Image>(lightmorph::Rect)>;

    // `moved` is called when the room they take changes. The bar is as tall as `top`.
    static std::shared_ptr<BannersView>
    create(NotificationActions actions, Picture picture, double top, std::function<void()> moved);

    // All there are, the newest first.
    void setNotifications(std::vector<Notification> notifications);

    // While a menu has the screen there are none, and those that come wait.
    void setHeld(bool isHeld);

    // Do Not Disturb: only those that are urgent come.
    void setQuiet(bool isQuiet) {
        isQuiet_ = isQuiet;
    }

    // The programs whose notifications go to the notification center at once, but for those that are urgent.
    void setSilent(std::set<std::string> programs) {
        silent_ = std::move(programs);
    }

    // Whether one that arrives is told of now.
    bool tells(const Notification &one) const {
        return one.isUrgent || (!isQuiet_ && !silent_.contains(one.application));
    }

    // Those that wait were seen elsewhere, and do not come.
    void skip();

    // A picture of the screen from this point on, with what is behind the notifications where they are.
    std::shared_ptr<const morphglass::Image>
    cleared(std::shared_ptr<const morphglass::Image> picture, lightmorph::Point origin) const;

    // What they take, once they are in their place. Empty without any.
    lightmorph::Rect takenRect() const;

    // From the top, those that are not behind another nor on their way out.
    std::vector<std::shared_ptr<morphglass::View>> banners() const;

    std::shared_ptr<morphglass::View> hitTest(lightmorph::Point point) override;

    protected:
    void layoutSubviews() override;

    private:
    BannersView() = default;

    // Shows those that are new and takes away those that are not there anymore.
    void update();

    std::shared_ptr<NotificationCard> makeBanner();

    // In its place among the others, from where it is.
    void place();

    void leave(const std::shared_ptr<NotificationCard> &banner);

    // Its time is over, or it was answered.
    void finish(const std::shared_ptr<NotificationCard> &banner);

    // Puts what the screen shows now behind their glass.
    void takeDesktop();

    NotificationActions actions_;
    Picture picture_;
    double top_ = 0;
    std::function<void()> moved_;
    std::vector<Notification> notifications_;
    // The arrival of the last one that had its time here.
    uint64_t last_ = 0;
    bool isHeld_ = false;
    bool isQuiet_ = false;
    std::set<std::string> silent_;
    std::vector<std::shared_ptr<NotificationCard>> banners_;
    // While there is any, where the screen can be seen.
    std::shared_ptr<morphglass::View> desktop_;
    std::shared_ptr<const morphglass::Image> desktopPicture_;
    size_t leaving_ = 0;
    // Where the last one ends, and for which width they were placed.
    double bottom_ = 0;
    double placedWidth_ = 0;
};

} // namespace dewmorph
