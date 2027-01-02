//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Appearance/AppearanceService.h"
#include "ControlCenter/ControlCenterController.h"
#include "ControlCenter/ControlLayout.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Notifications/NotificationCenter.h"
#include "Plugins/PluginMenuViews.h"
#include "Plugins/PluginTypes.h"
#include "Status/StatusMenus.h"

namespace morphglass {
class Button;
class HoverGestureRecognizer;
class ImageView;
class Label;
class NavigationController;
class PanGestureRecognizer;
class TimelineView;
} // namespace morphglass

namespace dewmorph {

class BatteryIcon;
class ControlsIcon;
class DisplayContent;
class MediaContent;
class MixerView;
class SliderRow;
class WiFiIcon;
class WorkspacesView;

// What the header has at its ends, each of which opens its menu in a popover: the menus of the system and of
// the application in use at the left, with the workspaces between them, and the icons and the clock at the
// right, which are dragged to another place while the controls are edited. Those that do not fit before the
// island go on at its other side. What is between them goes through.
class StatusBar final : public morphglass::View, public morphglass::PopoverPresentationController::Delegate {
    public:
    // From left to right, as they are at first.
    enum class Menu : uint32_t {
        System,
        Application,
        // While there is a video of the screen. Not a menu: it ends it.
        Recording,
        // Controls that are here once the user brings them. The sound and Do Not Disturb open from the
        // Control Center too.
        Media,
        Screenshot,
        Display,
        Sound,
        Focus,
        NightShift,
        Dark,
        Bluetooth,
        Battery,
        WiFi,
        // While the controls are edited: it makes another Control Center.
        AddPanel,
        // Those that the user has made.
        FourthPanel,
        ThirdPanel,
        SecondPanel,
        // Not a menu: it opens the search.
        Search,
        ControlCenter,
        // Not in a popover: the notifications and the calendar, in a column at the edge of the screen.
        Clock,
        // Out-of-process plugins: this one and its runtime number.
        Plugin = 0x10000,
        // Those of the programs are this one and its number.
        Program = 0x80000000u
    };

    // What the panel of the desktop has to do for a menu.
    struct Room {
        // Take the pointer everywhere and the keyboard.
        std::function<void(bool)> capture;
        // Be as tall as the screen.
        std::function<void(bool)> grow;
        // Keep the windows out of the first points of the screen, and take the pointer in some of them.
        std::function<void(int reserved, int taken)> edge;
        // Say what the screen shows in a part of it, or null when it cannot be known.
        using Picture = std::function<std::shared_ptr<const morphglass::Image>(lightmorph::Rect)>;
        Picture picture;
        // The same of what is behind the panel, for its glass: one that goes on, where the compositor tells.
        Picture behind;
        // Know that the ones there are were seen.
        std::function<void()> seen{};
        // The height to return to once the panel no longer needs the whole screen.
        std::function<void(int)> fit{};
    };

    // The menus are presented by the controller.
    static std::shared_ptr<StatusBar>
    create(StatusActions actions, Room room, const std::shared_ptr<morphglass::ViewController> &presenter);

    void setApplication(ApplicationState state);

    void setWorkspaces(const std::vector<Workspace> &workspaces);

    const std::shared_ptr<WorkspacesView> &workspaces() const {
        return workspaces_;
    }

    const ApplicationState &application() const {
        return application_;
    }

    void setBattery(BatteryState state);

    // What takes much of it, once it is known.
    void setHungry(std::vector<HungryApplication> applications);

    void setNetwork(NetworkState state);

    void setBluetooth(BluetoothState state);

    void setBrightness(std::optional<double> level);

    std::optional<double> brightness() const {
        return brightness_;
    }

    void setAudio(const AudioState &audio);

    void setReceivers(std::vector<Receiver> receivers);

    // What plays goes first.
    void setMedia(const std::vector<MediaItem> &items);

    const std::optional<MediaItem> &media() const {
        return media_;
    }

    // The newest first.
    void setNotifications(std::vector<Notification> notifications);

    void setDoNotDisturb(const Quiet &quiet);

    // Nothing for what the desktop cannot change.
    void setDark(std::optional<bool> isDark);

    // Whether what is behind it is light, for its icons to be seen.
    void setOverLight(bool isLight);

    // Whether the tiles of the Control Center have a panel behind them.
    void setControlsBackground(bool isShown);

    // What the desktop is set to look like, with the dark mode.
    void setAppearance(const Appearance &appearance);

    void setNightShift(std::optional<bool> isOn);

    // How many there are to install.
    void setUpdates(size_t updates);

    // Those that have a camera of the computer open. The sound tells of the others.
    void setCameraPrograms(std::vector<std::string> programs);

    // Whether there is a video of the screen going on.
    void setRecording(bool isRecording);

    const AudioState &audio() const {
        return audio_;
    }

    // Where the user has the controls and the icons.
    void setControlLayout(ControlLayout layout);

    // What the user has in the notification center.
    void setCenterLayout(CenterLayout layout);

    // All the plugins that are on, for their widgets in the notification center.
    void setWidgetPlugins(const std::vector<PluginItem> &items);

    void setGlassWidgets(bool isGlass);

    // The icons that the programs add, the newest at the left. Those that would go under the island are not
    // there.
    void setTray(std::vector<TrayItem> items);

    // Out-of-process declarative plugins shown in the trailing area of the bar.
    void setPlugins(std::vector<PluginItem> items);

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

    // One that takes the place of another grows from its icon too, unless it comes `atOnce`, for who goes
    // through them: it slides from where that one was.
    void open(std::optional<Menu> menu, bool atOnce = false);

    // While a menu is open, the arrows go into it, and to the ones beside it from what has nothing at its
    // sides.
    std::vector<morphglass::KeyCommand> menuKeys();

    // The Control Center, to change it.
    void editControls();

    // Whether what is open has the slider of the sound.
    // How wide the island is, from its middle. What is under it while it is open goes away.
    void setIsland(double half);

    bool showsVolume() const {
        return panelOf(wanted_) || wanted_ == Menu::Sound;
    }

    std::shared_ptr<morphglass::View> icon(Menu menu) const;

    // What has a battery, for the widget that shows it.
    std::vector<Charge> charges() const;

    std::shared_ptr<morphglass::View> hitTest(lightmorph::Point point) override;

    protected:
    void layoutSubviews() override;

    private:
    // Between the first and the last one and the edges of the screen.
    static constexpr double edge = 8;
    // At each side of the middle, for the island at rest or with what plays, and for its circle. What it
    // opens over goes away meanwhile.
    static constexpr double islandRoom = 126;

    // What a panel that opens from the icon is in line with.
    static lightmorph::Rect anchorOf(lightmorph::Rect icon) {
        return {icon.origin.x + icon.size.width, icon.origin.y, 0, icon.size.height};
    }

    // An icon or a title in its button, with a capsule behind it while its menu is open.
    struct Item {
        Menu menu;
        // For its place to be kept.
        std::string name;
        std::shared_ptr<morphglass::Button> button;
        std::shared_ptr<morphglass::View> icon;
        // Whether the computer has it, and whether the user does.
        bool isPresent = false;
        bool isIn = true;
        // It is on, and seen for that wherever the user has it.
        bool isActive = false;

        bool isShown() const {
            return isPresent && (isIn || isActive);
        }
    };

    // The one that is under the pointer, while it is dragged.
    struct Drag {
        Menu menu;
        lightmorph::Point point;
        // From the panel, which has the pointer.
        bool isFromPanel = false;
        // The icons, before.
        std::vector<HeaderPlace> before;
        // Whether it is under the header, where a control is taken away.
        bool isOut = false;
    };

    StatusBar() = default;

    // Which Control Center it is, if it is one.
    static std::optional<size_t> panelOf(std::optional<Menu> menu);

    static Menu menuOfPanel(size_t panel);

    static std::optional<Menu> menuOf(Control control);

    // Of an icon that the user can take away.
    static std::optional<Control> controlOf(Menu menu);

    static bool isLeading(Menu menu);

    static bool isPlugin(std::optional<Menu> menu) {
        return menu && *menu >= Menu::Plugin && *menu < Menu::Program;
    }

    // Null when it is not one of a plugin, or that one is gone.
    const PluginItem *plugin(std::optional<Menu> menu) const;

    // Null when it is not one of a program, or that one is gone.
    const TrayItem *program(std::optional<Menu> menu) const;

    // The one whose window is in use, or null. The application has its place then, and its menu.
    const TrayItem *programInUse() const;

    // Where the next icon goes, from the right end: past the island once there is no room before it.
    double nextIcon(double &right, double width) const;

    // What the island is over is not seen.
    void updateCovered();

    void openProgramPage(uint32_t number, int row);

    // `name` is of its place, and `title` what it is called.
    void addItem(Menu menu, std::string name, const char *title, std::shared_ptr<morphglass::View> icon);

    Item &item(Menu menu);

    // As the header has them, by one to a side, and around its ends.
    void openBeside(int way);

    // Of the panel that is open.
    void setSource(const std::shared_ptr<morphglass::View> &source);

    // At each side of what it shows.
    static double paddingOf(Menu menu);

    double widthOf(const Item &item) const;

    // With what is between it and the next one.
    double takenBy(const Item &item) const;

    // Whether a press opens a menu, which the pointer goes to from another one.
    bool hasMenu(Menu menu) const;

    void press(Menu menu);

    void hover(morphglass::HoverGestureRecognizer &gesture);

    void setEditing(bool isEditing);

    void pressWhileEditing(Menu menu);

    // After a change of which ones there are.
    void updatePanels();

    // Told of a change that the user makes to a panel.
    void place(size_t panel, const ControlPlaces &places);

    void resetLayout();

    // The icons at the right, as they are.
    std::vector<HeaderPlace> headerNow() const;

    // The ones that are not in it go where they are at first.
    void applyHeader(const std::vector<HeaderPlace> &header);

    void drag(morphglass::PanGestureRecognizer &gesture);

    // From the panel, to a point of this view. Whether it is here now.
    bool dragControl(Control control, lightmorph::Point point);

    void beginDrag(Menu menu, bool isFromPanel);

    void moveDrag(lightmorph::Point point);

    void endDrag(bool stays);

    void moveIcons();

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

    // Brings the menu that has just come out of its icon.
    void grow();
    void updateBackground();

    // Brings the menu that has just taken another's place from there to its own.
    void slide();

    // A press elsewhere, or Escape. The icons are pressed to edit them too.
    bool popoverPresentationControllerShouldDismiss(morphglass::PopoverPresentationController &) override {
        if (!isEditing_ || !hovered_) {
            open({});
        }
        return false;
    }

    std::vector<MenuSection> sectionsOf(Menu menu);

    // Without the row that goes to the settings.
    std::vector<MenuSection> ownSectionsOf(Menu menu);

    // The popover goes from a menu to what one of its rows opens, and back.
    void openPage(Sections sections);

    // With the ones over it.
    void closePage(size_t index);

    // As on a Mac, the controls give their place to what one of them is about.
    void openDetails(Menu menu);

    // Asks for what may have changed since it was last seen.
    void refresh();

    // Only while there is a menu that shows them.
    void searchNear();

    // Of the network's page, or of the one that asks before it is forgotten.
    std::optional<std::vector<MenuSection>> networkSections(const std::string &name, bool isForgetting);

    void openAddresses(const std::string &settings);

    std::vector<MenuSection> deviceSections(const std::string &path, bool isForgetting);

    // After a change of who uses a camera or a microphone.
    void updateCaptures();

    // What the menu has besides rows.
    void makeContent(Menu menu);

    std::shared_ptr<ControlCenterController> makeControls(size_t panel);

    void showCenter(const std::shared_ptr<morphglass::View> &root);

    // Notifies the owning plugin when its popover opens or closes.
    void updatePluginPopover(std::optional<Menu> shown);

    // Puts what the screen shows now behind the glass of the menus.
    void takeDesktop();

    StatusActions actions_;
    Room room_;
    std::weak_ptr<morphglass::ViewController> presenter_;
    ApplicationState application_;
    BatteryState battery_;
    std::optional<std::vector<HungryApplication>> hungry_;
    // Whether what a menu puts away is seen, once the user has said so: the networks that are not known, and
    // for how long Do Not Disturb can be.
    std::optional<bool> showsMore_;
    NetworkState network_;
    BluetoothState bluetooth_;
    std::optional<double> brightness_;
    AudioState audio_;
    std::vector<Receiver> receivers_;
    // The address of the Bluetooth device that the sound goes to as soon as it is an output.
    std::string awaited_;
    std::optional<MediaItem> media_;
    std::vector<Notification> notifications_;
    Quiet quiet_;
    size_t updates_ = 0;
    std::optional<bool> isDark_;
    std::optional<bool> isNightShift_;
    // Of the island, from its middle.
    double island_ = 0;
    std::vector<std::string> cameraPrograms_;
    std::vector<Capture> captures_;
    ControlLayout layout_;
    std::vector<TrayItem> tray_;
    std::vector<PluginItem> plugins_;
    PluginMenuCache pluginMenuCache_;
    std::string openPluginPopover_;
    // From left to right.
    std::vector<Item> icons_;
    bool isEditing_ = false;
    bool hasControlsBackground_ = false;
    // The one that the pointer is over.
    std::optional<Menu> hovered_;
    std::optional<Drag> drag_;
    std::shared_ptr<morphglass::PanGestureRecognizer> pan_;
    // Where the panel opened from. It stays there while the icons move.
    std::shared_ptr<morphglass::View> anchor_;
    std::shared_ptr<morphglass::ImageView> applicationIcon_;
    std::shared_ptr<WorkspacesView> workspaces_;
    std::shared_ptr<morphglass::TimelineView> clock_;
    // How it is written.
    Appearance appearance_;
    morphglass::CalendarLocale dates_;
    std::shared_ptr<BatteryIcon> batteryIcon_;
    std::shared_ptr<WiFiIcon> wifiIcon_;
    std::shared_ptr<morphglass::ImageView> bluetoothIcon_;
    // While it looks for devices or connects one.
    bool isBluetoothBusy_ = false;
    std::shared_ptr<morphglass::ImageView> soundIcon_;
    std::shared_ptr<ControlsIcon> controlsIcon_;
    std::optional<Menu> wanted_;
    std::optional<Menu> shown_;
    // The one that comes was not asked for from another one.
    bool grows_ = false;
    // Where the one whose place it takes was, as it was seen.
    std::optional<lightmorph::Rect> left_;
    // What the popover shows: the menu, and over it the pages that are open, or the controls.
    std::shared_ptr<morphglass::NavigationController> navigation_;
    std::shared_ptr<MenuController> menu_;
    // Whose rows the menu has: the one that is shown, or what was opened from the controls.
    std::optional<Menu> listed_;
    std::vector<Page> pages_;
    std::shared_ptr<ControlCenterController> controls_;
    std::shared_ptr<NotificationCenter> center_;
    CenterLayout centerLayout_;
    std::shared_ptr<PluginWidgets> pluginWidgets_;
    bool hasGlassWidgets_ = false;
    // When it was last closed.
    std::optional<std::chrono::system_clock::time_point> centerSeen_;
    // While the menu is that of the sound or of the screen.
    std::shared_ptr<SliderRow> slider_;
    // What holds it in its menu.
    std::shared_ptr<MixerView> mixer_;
    std::shared_ptr<DisplayContent> display_;
    std::shared_ptr<MediaContent> playing_;
    // While there is a menu, where the screen can be seen.
    std::shared_ptr<morphglass::View> desktop_;
    // Since the first of the menus that take each other's place, also when there was no picture.
    bool hasAskedForDesktop_ = false;
};

} // namespace dewmorph
