//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Island/IslandView.h"
#include "Launcher/LauncherView.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Notifications/BannersView.h"
#include "Screenshots/CaptureView.h"
#include "Screenshots/MarkupView.h"
#include "Screenshots/ThumbnailView.h"
#include "Status/StatusBar.h"

namespace dewmorph {

// The header of the desktop: the island in its middle, the icons at its right, and under them the
// notifications that come.
class BarController final : public morphglass::ViewController {
    public:
    // As tall as the menu bar of a Mac with a notch.
    static constexpr int height = 38;

    // Of its view, where the island has room to open over the windows.
    static constexpr int panelHeight = 320;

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

    // Once its view is loaded. The menus ask for it too.
    void setDoNotDisturb(const Quiet &quiet);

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

    // What a key of the user's asks for: `search` for the field that finds
    // applications and `applications` for all of them, which close it too, `screenshot`
    // for the bar, `screenshot-screen` for all of the screen at once, `screenshot-part` for the cross, and
    // `lock` to lock the screen.
    void hear(const std::string &word);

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

    // Null while nothing is being chosen to be taken.
    const std::shared_ptr<CaptureView> &capture() const {
        return capture_;
    }

    // Of the last screenshot, or null while there is none on the screen.
    const std::shared_ptr<ThumbnailView> &thumbnail() const {
        return thumbnail_;
    }

    // Null while it is closed.
    const std::shared_ptr<MarkupView> &markup() const {
        return markup_;
    }

    private:
    void layoutIsland();

    void tellMoved() const;

    // As the menus and what is about a screenshot need it.
    void updateHeight();

    // Once the screen is without what is gone from here.
    void performLater(std::function<void()> work);

    // With all the applications, or only the field.
    void openLauncher(bool browses);

    // At once, or as it came.
    void closeLauncher(bool isSlow);

    void openCapture(CaptureView::Kind kind);

    void closeCapture();

    void take(const CaptureTarget &target, bool records);

    // Of a picture or of a video, in the corner, or nothing when it could not be kept.
    void showThumbnail(
        const std::filesystem::path &file, const std::shared_ptr<const morphglass::Image> &thumbnail
    );

    // To draw on the picture of the thumbnail, which stays until it is there.
    void openMarkup(const std::filesystem::path &file);

    void closeMarkup();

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
    bool hasMenu_ = false;
    // Once there is no menu.
    std::function<void()> afterMenu_;
    std::shared_ptr<morphglass::Timer> laterTimer_;
    std::vector<Application> applications_;
    // The newest first.
    std::vector<std::string> recent_;
    std::shared_ptr<LauncherView> launcher_;
    CaptureOptions captureOptions_;
    std::shared_ptr<CaptureView> capture_;
    bool isRecording_ = false;
    std::shared_ptr<ThumbnailView> thumbnail_;
    bool isThumbnailLeaving_ = false;
    // The right edge of the screen without it, for the glass of the markup.
    std::shared_ptr<const morphglass::Image> behindThumbnail_;
    std::shared_ptr<MarkupView> markup_;
    bool isMarkupComing_ = false;
    // Where it was when the markup came.
    lightmorph::Rect markupOrigin_{};
    lightmorph::Rect islandFrame_{};
};

} // namespace dewmorph
