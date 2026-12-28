//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Images/Image.h"
#include "Status/StatusMenus.h"

namespace morphglass {
class Button;
class HoverGestureRecognizer;
class Label;
class NavigationController;
} // namespace morphglass

namespace dewmorph {

class BatteryIcon;
class WiFiIcon;

// What the header has at its ends, each of which opens its menu in a popover: the menus of the system and of
// the application in use at the left, and the icons and the clock at the right. What is between them goes
// through.
class StatusBar final : public morphglass::View, public morphglass::PopoverPresentationController::Delegate {
    public:
    enum class Menu : uint8_t { System, Application, Window, Bluetooth, Battery, WiFi, Clock };

    // What the panel of the desktop has to do for a menu.
    struct Room {
        // Take the pointer everywhere and the keyboard.
        std::function<void(bool)> capture;
        // Be as tall as the screen.
        std::function<void(bool)> grow;
        // Say what the screen shows in a part of it, or null when it cannot be known.
        std::function<std::shared_ptr<const morphglass::Image>(lightmorph::Rect)> picture;
    };

    // The menus are presented by the controller.
    static std::shared_ptr<StatusBar>
    create(StatusActions actions, Room room, const std::shared_ptr<morphglass::ViewController> &presenter);

    void setApplication(ApplicationState state);

    void setBattery(BatteryState state);

    void setNetwork(NetworkState state);

    void setBluetooth(BluetoothState state);

    // The page that there is on the screen, which may be on its way out, or null.
    const std::shared_ptr<MenuController> &menu() const {
        return page_ ? page_ : menu_;
    }

    // The one that is asked for.
    std::optional<Menu> openMenu() const {
        return wanted_;
    }

    void open(std::optional<Menu> menu);

    std::shared_ptr<morphglass::View> icon(Menu menu) const;

    std::shared_ptr<morphglass::View> hitTest(lightmorph::Point point) override;

    protected:
    void layoutSubviews() override;

    private:
    // An icon or a title in its button, with a capsule behind it while its menu is open.
    struct Item {
        Menu menu;
        std::shared_ptr<morphglass::Button> button;
        std::shared_ptr<morphglass::View> icon;
    };

    StatusBar() = default;

    void addItem(Menu menu, const char *name, std::shared_ptr<morphglass::View> icon);

    const Item &item(Menu menu) const;

    void hover(morphglass::HoverGestureRecognizer &gesture);

    void setItem(Menu menu, bool isPresent, std::string value);

    // After a change of what it shows.
    void update();

    // What a page has now. Without a value it stays as it is, and with no sections it closes.
    using Page = std::function<std::optional<std::vector<MenuSection>>()>;

    // Shows what is asked for. A popover cannot be stopped while it opens or closes, so this is called again
    // when it has.
    void follow();

    // A press elsewhere, or Escape.
    bool popoverPresentationControllerShouldDismiss(morphglass::PopoverPresentationController &) override {
        open({});
        return false;
    }

    std::vector<MenuSection> sectionsOf(Menu menu);

    // The popover goes from a menu to what one of its rows opens, and back.
    void openPage(Page page);

    void closePage();

    std::optional<std::vector<MenuSection>> networkSections(const std::string &name);

    // Puts what the screen shows now behind the glass of the menus.
    void takeDesktop();

    StatusActions actions_;
    Room room_;
    std::weak_ptr<morphglass::ViewController> presenter_;
    ApplicationState application_;
    BatteryState battery_;
    NetworkState network_;
    BluetoothState bluetooth_;
    // From left to right.
    std::vector<Item> icons_;
    std::shared_ptr<morphglass::Label> applicationTitle_;
    std::shared_ptr<BatteryIcon> batteryIcon_;
    std::shared_ptr<WiFiIcon> wifiIcon_;
    std::shared_ptr<morphglass::View> bluetoothIcon_;
    std::optional<Menu> wanted_;
    std::optional<Menu> shown_;
    // What the popover shows: the menu, and over it a page, if one is open.
    std::shared_ptr<morphglass::NavigationController> navigation_;
    std::shared_ptr<MenuController> menu_;
    std::shared_ptr<MenuController> page_;
    Page pageSections_;
    // While there is a menu, where the screen can be seen.
    std::shared_ptr<morphglass::View> desktop_;
};

} // namespace dewmorph
