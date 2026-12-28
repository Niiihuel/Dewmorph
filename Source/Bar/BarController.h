//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Island/IslandView.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Notifications/BannersView.h"
#include "Screenshots/CaptureView.h"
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

    // What a key of the user's asks for: `screenshot` for the bar, `screenshot-screen` for all of the screen
    // at once, and `screenshot-part` for the cross.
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

    // Null while nothing is being chosen to be taken.
    const std::shared_ptr<CaptureView> &capture() const {
        return capture_;
    }

    // Of the last screenshot, or null while there is none on the screen.
    const std::shared_ptr<ThumbnailView> &thumbnail() const {
        return thumbnail_;
    }

    private:
    void layoutIsland();

    void tellMoved() const;

    // As the menus and what is about a screenshot need it.
    void updateHeight();

    // Once the screen is without what is gone from here.
    void performLater(std::function<void()> work);

    void openCapture(CaptureView::Kind kind);

    void closeCapture();

    void take(const CaptureTarget &target, bool records);

    // Of a picture or of a video, in the corner, or nothing when it could not be kept.
    void showThumbnail(
        const std::filesystem::path &file, const std::shared_ptr<const morphglass::Image> &thumbnail
    );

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
    std::optional<CaptureView::Kind> wantedCapture_;
    std::shared_ptr<morphglass::Timer> laterTimer_;
    CaptureOptions captureOptions_;
    std::shared_ptr<CaptureView> capture_;
    bool isRecording_ = false;
    std::shared_ptr<ThumbnailView> thumbnail_;
    bool isThumbnailLeaving_ = false;
    lightmorph::Rect islandFrame_{};
};

} // namespace dewmorph
