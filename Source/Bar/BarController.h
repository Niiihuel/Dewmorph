//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Authorization/AuthorizationView.h"
#include "Island/IslandView.h"
#include "Launcher/LauncherView.h"
#include "Launcher/LaunchpadView.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Notifications/BannersView.h"
#include "Screenshots/CaptureView.h"
#include "Screenshots/ThumbnailView.h"
#include "Status/StatusBar.h"
#include "Wallpaper/WallpaperPicker.h"

namespace dewmorph {

class VolumeView;

// The header of the desktop: the island in its middle, the icons at its right, and under them the
// notifications that come.
class BarController final : public morphglass::ViewController {
    public:
    // As tall as the menu bar of a Mac with a notch.
    static constexpr int height = 38;

    // Of its view, where the island has room to open over the windows.
    static constexpr int panelHeight = 320;

    // The header, its resting island and the shadows below them.
    static constexpr int restingHeight = 96;

    // `moved` gets the frames where the island, the notifications, the thumbnail of a screenshot and the bar
    // that waits to take one are going to be, for the panel to take the pointer there.
    BarController(
        IslandView::VolumeHandler setVolume,
        MediaActions media,
        StatusActions status,
        std::function<void(const std::vector<lightmorph::Rect> &)> moved,
        StatusBar::Room room
    )
        : setVolume_(std::move(setVolume)), media_(std::move(media)), statusActions_(std::move(status)),
          moved_(std::move(moved)), room_(std::move(room)) {}

    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    std::vector<morphglass::KeyCommand> keyCommands() const override;

    // Once its view is loaded. The menus ask for it too.
    void setDoNotDisturb(const Quiet &quiet);

    void setAppearance(const Appearance &appearance);

    // Whether it goes away while it is not used, and comes when the pointer gets to the edge of the screen or
    // a key opens something of it, over the windows. What the island tells is seen all the same. Once its
    // view is loaded.
    void setHidesHeader(bool hides);

    // One color from side to side, as the windows are light or dark, in place of the wallpaper.
    void setHeaderBackground(bool isShown);

    // Whether the wallpaper is light where the header is.
    void setOverLight(bool isLight);

    bool isHeaderShown() const {
        return isHeaderShown_;
    }

    // As the user left them.
    void setCaptureOptions(CaptureOptions options) {
        captureOptions_ = std::move(options);
    }

    // All that are installed. Once its view is loaded.
    void setApplications(std::vector<Application> applications);

    // As the user left them.
    void setRecentApplications(std::vector<std::string> ids) {
        recent_ = std::move(ids);
    }

    // In the header, and in the island. The volume comes to the edge of the screen when it changes, unless a
    // menu shows it. Once its view is loaded.
    void setAudio(const AudioState &audio);

    // It says so when there is little left of it. Once its view is loaded.
    void setBattery(const BatteryState &state);

    // All there are, the newest first. A call rings in the island, and has no banner. Once its view is
    // loaded.
    void setNotifications(const std::vector<Notification> &all);

    // It says so when a device is connected, and when one has little left. Once its view is loaded.
    void setBluetooth(const BluetoothState &state);

    // In the program in use. Once its view is loaded.
    void addClipping(Clipping one);

    // A program that needs the password of an administrator, over all that there is, or nothing once that is
    // over. Once its view is loaded.
    void setAuthorization(std::optional<AuthorizationRequest> request);

    // What a key of the user's asks for: `clipboard` for what was copied, `keys` for those of the keys,
    // `search` for the field that finds applications, `island` for the same out of the island, and
    // `applications` for all of them, which close it too, `screenshot` for the bar, `wallpapers` for
    // what chooses one, `screenshot-screen` for all of the screen at once, `screenshot-part` for the cross,
    // `controls` for the Control Center and `edit-controls` to change it, `menu` for the first one of the
    // header, from which the arrows go to the others, `timer` for that of the island, `shelf` for what was
    // dropped on it, `settings` for their window, and `lock` to lock the screen. Those of the keys with a
    // symbol are `volume-up`, `volume-down`, `mute`, `mute-microphone`, `brightness-up`, `brightness-down`,
    // `play`, which pauses too, `next` and `previous`.
    void hear(const std::string &word);

    // What another program, or this one, drags over the bar, in its view, or nothing once it is not there.
    // It may not be known yet what it is. Once its view is loaded.
    void setDragged(std::optional<lightmorph::Point> place, const std::vector<ShelfItem> &items);

    // It was let go of, at the last place.
    void drop(const std::vector<ShelfItem> &items);

    const std::shared_ptr<IslandView> &island() const {
        return island_;
    }

    const std::shared_ptr<StatusBar> &status() const {
        return status_;
    }

    const std::shared_ptr<BannersView> &banners() const {
        return banners_;
    }

    // Null while it is not on the screen.
    const std::shared_ptr<LauncherView> &launcher() const {
        return launcher_;
    }

    // The same, with the applications over the whole screen.
    const std::shared_ptr<LaunchpadView> &launchpad() const {
        return launchpad_;
    }

    // Whether all of the applications are over the whole screen, and if they are not, whether in a list.
    // `dock` is what the Dock takes of this window.
    void setLauncher(bool usesLaunchpad, bool isList, morphglass::EdgeInsets dock = {}) {
        dock_ = dock;
        usesLaunchpad_ = usesLaunchpad;
        listsApplications_ = isList;
    }

    // The same.
    const std::shared_ptr<WallpaperPicker> &wallpapers() const {
        return wallpapers_;
    }

    // The same.
    const std::shared_ptr<AuthorizationView> &authorization() const {
        return authorization_;
    }

    // Null while nothing is being chosen to be taken.
    const std::shared_ptr<CaptureView> &capture() const {
        return capture_;
    }

    // Null while it is not on the screen.
    const std::shared_ptr<VolumeView> &volume() const {
        return volume_;
    }

    // Of the last screenshot, or null while there is none on the screen.
    const std::shared_ptr<ThumbnailView> &thumbnail() const {
        return thumbnail_;
    }

    private:
    // Whether it is a word of what goes up, down, on or off, which it does.
    bool adjust(const std::string &word);

    void layoutIsland();

    // For a key too that asks for more than there is.
    void showVolume();

    void removeVolume();

    void tellMoved();

    void pressOutside();

    // As the menus and what is about a screenshot need it.
    void updateHeight();

    void hover(morphglass::HoverGestureRecognizer &recognizer);

    // There or away, as it is needed.
    void updateHeader();

    // Of the windows that it is over.
    void showStrip();

    // Once the screen is without what is gone from here.
    void performLater(std::function<void()> work);

    // For the glass of what covers the screen.
    std::shared_ptr<const morphglass::Image> pictureForOverlay(const StatusBar::Room::Picture &picture);

    // With all the applications, or only the field, which may come out of the island.
    void openLauncher(bool browses, bool isOfIsland = false);

    void openLaunchpad();

    // Closes what was open, and tells that this one was the last.
    void openApplication(const std::string &id);

    void openWallpapers();

    std::array<std::shared_ptr<morphglass::View>, 2> header() const;

    void openClipboard();

    void openKeys();

    void listClippings();

    void openAuthorization();

    // Asks before what closes the applications.
    void askToLeave(SessionAction action);

    // Once it is answered.
    void leave();

    void openOverlay(std::shared_ptr<Overlay> overlay);

    // At once, or as it came.
    void closeOverlay(bool isSlow);

    void setRecording(bool isRecording);

    void openCapture(CaptureView::Kind kind);

    void closeCapture();

    void take(const CaptureTarget &target, bool records);

    // Of a picture or of a video, in the corner, or nothing when it could not be kept.
    void showThumbnail(
        const std::filesystem::path &file, const std::shared_ptr<const morphglass::Image> &thumbnail
    );

    void drag(const ShelfItem &item);

    // `isSlow` when it leaves as it came.
    void removeThumbnail(bool isSlow);

    IslandView::VolumeHandler setVolume_;
    MediaActions media_;
    StatusActions statusActions_;
    std::function<void(const std::vector<lightmorph::Rect> &)> moved_;
    StatusBar::Room room_;
    std::shared_ptr<IslandView> island_;
    std::shared_ptr<StatusBar> status_;
    std::shared_ptr<BannersView> banners_;
    bool hidesHeader_ = false;
    bool isOverLight_ = false;
    bool hasHeaderBackground_ = false;
    std::optional<bool> isDark_;
    bool isHeaderShown_ = true;
    // The pointer is in it.
    bool isHeaderInUse_ = false;
    // The search is out of the island.
    bool isIslandInUse_ = false;
    std::shared_ptr<morphglass::Timer> headerTimer_;
    std::shared_ptr<morphglass::Timer> shrinkTimer_;
    bool usesPanelHeight_ = false;
    // What the header has behind it when it is over the windows, and what its blur is made of, which can be
    // null.
    std::shared_ptr<morphglass::View> strip_;
    std::shared_ptr<morphglass::View> stripDesktop_;
    bool hasMenu_ = false;
    // Once there is no menu.
    std::function<void()> afterMenu_;
    std::shared_ptr<morphglass::Timer> laterTimer_;
    std::vector<Application> applications_;
    // The newest first.
    std::vector<std::string> recent_;
    // The same.
    std::vector<Clipping> clippings_;
    uint32_t lastClipping_ = 0;
    // That it has last told of, until it charges.
    double toldBattery_ = 1;
    // Nothing until it is known.
    std::optional<bool> isPluggedIn_;
    std::optional<bool> isQuiet_;
    std::optional<std::vector<BluetoothDevice>> connected_;
    // The percentage that it has last told of, by their paths.
    std::map<std::string, int> toldDevices_;
    // The notifications of calls that it has told of, while they are there.
    std::set<uint32_t> calling_;
    uint64_t lastArrival_ = 0;
    std::optional<AuthorizationRequest> request_;
    // What is done if that is a question of the header's own.
    std::optional<SessionAction> leaving_;
    // Null, or one of the four that follow, which are null without it.
    std::shared_ptr<Overlay> overlay_;
    std::shared_ptr<LauncherView> launcher_;
    std::shared_ptr<LaunchpadView> launchpad_;
    bool usesLaunchpad_ = false;
    bool listsApplications_ = false;
    morphglass::EdgeInsets dock_;
    std::shared_ptr<WallpaperPicker> wallpapers_;
    std::shared_ptr<AuthorizationView> authorization_;
    CaptureOptions captureOptions_;
    std::shared_ptr<CaptureView> capture_;
    bool isRecording_ = false;
    std::shared_ptr<VolumeView> volume_;
    // What its glass has behind it, or null.
    std::shared_ptr<morphglass::View> volumeDesktop_;
    std::shared_ptr<ThumbnailView> thumbnail_;
    // What its glass has behind it, or null.
    std::shared_ptr<morphglass::View> thumbnailDesktop_;
    bool isThumbnailLeaving_ = false;
    lightmorph::Rect islandFrame_{};
    // From here, while it is dragged.
    std::optional<ShelfItem> dragged_;
    // It ended where it began, or in the island.
    bool isKept_ = false;
    bool isOverIsland_ = false;
};

} // namespace dewmorph
