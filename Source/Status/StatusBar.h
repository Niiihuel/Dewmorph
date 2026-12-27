//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Images/Image.h"
#include "Status/StatusMenus.h"

namespace dewmorph {

class BatteryIcon;
class WiFiIcon;

// The icons at the right of the header, each of which opens its menu in a popover. What is not an icon goes
// through.
class StatusBar final : public morphglass::View, public morphglass::PopoverPresentationController::Delegate {
    public:
    enum class Menu : uint8_t { Bluetooth, Battery, WiFi };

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

    void setBattery(BatteryState state);

    void setNetwork(NetworkState state);

    void setBluetooth(BluetoothState state);

    // What there is on the screen, which may be on its way out, or null.
    const std::shared_ptr<MenuController> &menu() const {
        return menu_;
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
    class Item;

    StatusBar() = default;

    void addItem(Menu menu, const char *name, std::shared_ptr<morphglass::View> icon);

    void setItem(Menu menu, bool isPresent, std::string value);

    // After a change of what it shows.
    void update();

    // Shows what is asked for. A popover cannot be stopped while it opens or closes, so this is called again
    // when it has.
    void follow();

    // A press elsewhere, or Escape.
    bool popoverPresentationControllerShouldDismiss(morphglass::PopoverPresentationController &) override {
        open({});
        return false;
    }

    std::vector<MenuItem> itemsOf(Menu menu);

    // Puts what the screen shows now behind the glass of the menus.
    void takeDesktop();

    StatusActions actions_;
    Room room_;
    std::weak_ptr<morphglass::ViewController> presenter_;
    BatteryState battery_;
    NetworkState network_;
    BluetoothState bluetooth_;
    // From left to right.
    std::vector<std::shared_ptr<Item>> icons_;
    std::shared_ptr<BatteryIcon> batteryIcon_;
    std::shared_ptr<WiFiIcon> wifiIcon_;
    std::shared_ptr<morphglass::View> bluetoothIcon_;
    std::optional<Menu> wanted_;
    std::optional<Menu> shown_;
    std::shared_ptr<MenuController> menu_;
    // While there is a menu, where the screen can be seen.
    std::shared_ptr<morphglass::View> desktop_;
    std::string askingFor_;
};

} // namespace dewmorph
