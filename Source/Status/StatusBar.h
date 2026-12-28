//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "ControlCenter/ControlCenterController.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Images/Image.h"
#include "Notifications/NotificationCenter.h"
#include "Status/StatusMenus.h"

namespace morphglass {
class Button;
class HoverGestureRecognizer;
class Label;
class NavigationController;
} // namespace morphglass

namespace dewmorph {

class BatteryIcon;
class BellIcon;
class ControlsIcon;
class SliderRow;
class WiFiIcon;

// What the header has at its ends, each of which opens its menu in a popover: the menus of the system and of
// the application in use at the left, and the icons and the clock at the right. What is between them goes
// through.
class StatusBar final : public morphglass::View, public morphglass::PopoverPresentationController::Delegate {
    public:
    enum class Menu : uint32_t {
        System,
        Application,
        Window,
        Bluetooth,
        Battery,
        WiFi,
        ControlCenter,
        // Not in a popover: a column of its own at the edge of the screen.
        Notifications,
        Clock,
        // Only from the controls.
        Sound,
        Focus,
        // Those of the programs are this one and its number.
        Program
    };

    // What the panel of the desktop has to do for a menu.
    struct Room {
        // Take the pointer everywhere and the keyboard.
        std::function<void(bool)> capture;
        // Be as tall as the screen.
        std::function<void(bool)> grow;
        // Say what the screen shows in a part of it, or null when it cannot be known.
        std::function<std::shared_ptr<const morphglass::Image>(lightmorph::Rect)> picture;
        // Say whether there are notifications on the screen.
        std::function<bool()> showsNotifications{};
        // Know that the ones there are were seen.
        std::function<void()> seen{};
    };

    // The menus are presented by the controller.
    static std::shared_ptr<StatusBar>
    create(StatusActions actions, Room room, const std::shared_ptr<morphglass::ViewController> &presenter);

    void setApplication(ApplicationState state);

    void setBattery(BatteryState state);

    void setNetwork(NetworkState state);

    void setBluetooth(BluetoothState state);

    void setBrightness(std::optional<double> level);

    void setAudio(const AudioState &audio);

    // What plays goes first.
    void setMedia(const std::vector<MediaItem> &items);

    // The newest first.
    void setNotifications(std::vector<Notification> notifications);

    void setDoNotDisturb(const Quiet &quiet);

    // Nothing for what the desktop cannot change.
    void setDark(std::optional<bool> isDark);

    void setNightShift(std::optional<bool> isOn);

    // Those that have a camera of the computer open. The sound tells of the others.
    void setCameraPrograms(std::vector<std::string> programs);

    // Where the user has the controls. Those that are not there are where the panel puts them.
    void setControlPlaces(ControlPlaces places);

    // The icons that the programs add, the newest at the left. Those that would go under the island are not
    // there.
    void setTray(std::vector<TrayItem> items);

    // The page that there is on the screen, which may be on its way out, or null.
    const std::shared_ptr<MenuController> &menu() const {
        return pages_.empty() ? menu_ : pages_.back().controller;
    }

    // Null while they are not on the screen, also when one of them has taken their place.
    const std::shared_ptr<ControlCenterController> &controls() const {
        return controls_;
    }

    // Null while it is not on the screen.
    const std::shared_ptr<NotificationCenter> &notificationCenter() const {
        return center_;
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

    // Null when it is not one of a program, or that one is gone.
    const TrayItem *program(std::optional<Menu> menu) const;

    void openProgramPage(uint32_t number, int row);

    void addItem(Menu menu, const char *name, std::shared_ptr<morphglass::View> icon);

    const Item &item(Menu menu) const;

    void hover(morphglass::HoverGestureRecognizer &gesture);

    void setItem(Menu menu, bool isPresent, std::string value);

    // After a change of what it shows.
    void update();

    // What a page has now. Without a value it stays as it is, and with no sections it closes.
    using Sections = std::function<std::optional<std::vector<MenuSection>>()>;

    struct Page {
        std::shared_ptr<MenuController> controller;
        Sections sections;
    };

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
    void openPage(Sections sections);

    // With the ones over it.
    void closePage(size_t index);

    // As on a Mac, the controls give their place to what one of them is about.
    void openDetails(Menu menu);

    // Asks for what may have changed since it was last seen.
    void refresh();

    // Of the network's page, or of the one that asks before it is forgotten.
    std::optional<std::vector<MenuSection>> networkSections(const std::string &name, bool isForgetting);

    std::vector<MenuSection> deviceSections(const std::string &path);

    // After a change of who uses a camera or a microphone.
    void updateCaptures();

    std::shared_ptr<ControlCenterController> makeControls();

    void showCenter(const std::shared_ptr<morphglass::View> &root, bool isInPlace);

    // Puts what the screen shows now behind the glass of the menus.
    void takeDesktop();

    StatusActions actions_;
    Room room_;
    std::weak_ptr<morphglass::ViewController> presenter_;
    ApplicationState application_;
    BatteryState battery_;
    NetworkState network_;
    BluetoothState bluetooth_;
    std::optional<double> brightness_;
    AudioState audio_;
    std::optional<MediaItem> media_;
    std::vector<Notification> notifications_;
    Quiet quiet_;
    std::optional<bool> isDark_;
    std::optional<bool> isNightShift_;
    std::vector<std::string> cameraPrograms_;
    std::vector<Capture> captures_;
    ControlPlaces controlPlaces_;
    std::vector<TrayItem> tray_;
    // From left to right.
    std::vector<Item> icons_;
    std::shared_ptr<morphglass::Label> applicationTitle_;
    std::shared_ptr<BatteryIcon> batteryIcon_;
    std::shared_ptr<WiFiIcon> wifiIcon_;
    std::shared_ptr<morphglass::View> bluetoothIcon_;
    std::shared_ptr<ControlsIcon> controlsIcon_;
    std::shared_ptr<BellIcon> bell_;
    std::optional<Menu> wanted_;
    std::optional<Menu> shown_;
    // What the popover shows: the menu, and over it the pages that are open, or the controls.
    std::shared_ptr<morphglass::NavigationController> navigation_;
    std::shared_ptr<MenuController> menu_;
    // Whose rows the menu has: the one that is shown, or what was opened from the controls.
    std::optional<Menu> listed_;
    std::vector<Page> pages_;
    std::shared_ptr<ControlCenterController> controls_;
    std::shared_ptr<NotificationCenter> center_;
    // While the menu is the sound's.
    std::shared_ptr<SliderRow> volume_;
    // While there is a menu, where the screen can be seen.
    std::shared_ptr<morphglass::View> desktop_;
};

} // namespace dewmorph
