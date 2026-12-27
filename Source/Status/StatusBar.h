//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Status/StatusMenus.h"

namespace morphglass {
class HoverGestureRecognizer;
class LongPressGestureRecognizer;
} // namespace morphglass

namespace dewmorph {

class BatteryIcon;
class WiFiIcon;

// The icons at the right of the header, and the menu that one of them has open. It lies over all of the
// panel, and what is not of it goes through while no menu is open; then a press elsewhere closes it, as on a
// Mac.
class StatusBar final : public morphglass::View {
    public:
    enum class Menu : uint8_t { Bluetooth, Battery, WiFi };

    // What the panel of the desktop has to do for a menu.
    struct Room {
        // Take the pointer everywhere and the keyboard.
        std::function<void(bool)> capture;
        // Be as tall as the screen.
        std::function<void(bool)> grow;
    };

    static std::shared_ptr<StatusBar> create(double barHeight, StatusActions actions, Room room);

    void setBattery(BatteryState state);

    void setNetwork(NetworkState state);

    void setBluetooth(BluetoothState state);

    // The menu that is open, or null.
    const std::shared_ptr<MenuPanel> &menu() const {
        return menu_;
    }

    std::optional<Menu> openMenu() const {
        return open_;
    }

    void open(Menu menu);

    void close();

    std::shared_ptr<morphglass::View> icon(Menu menu) const;

    std::shared_ptr<morphglass::View> hitTest(lightmorph::Point point) override;

    protected:
    void layoutSubviews() override;

    private:
    class Item;

    StatusBar() = default;

    void addItem(Menu menu, const char *name, std::shared_ptr<morphglass::View> icon);

    void setItem(Menu menu, bool isPresent, std::string value);

    void press(morphglass::LongPressGestureRecognizer &recognizer);

    // After a change of what they show.
    void update();

    void hideMenu();

    void placeMenu();

    std::vector<MenuItem> itemsOf(Menu menu);

    double barHeight_ = 0;
    StatusActions actions_;
    Room room_;
    BatteryState battery_;
    NetworkState network_;
    BluetoothState bluetooth_;
    // From left to right.
    std::vector<std::shared_ptr<Item>> icons_;
    std::shared_ptr<BatteryIcon> batteryIcon_;
    std::shared_ptr<WiFiIcon> wifiIcon_;
    std::shared_ptr<morphglass::View> bluetoothIcon_;
    std::optional<Menu> open_;
    std::shared_ptr<MenuPanel> menu_;
    std::string askingFor_;
};

} // namespace dewmorph
