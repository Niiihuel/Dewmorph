//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Dock/DockItems.h"
#include "Morphglass/Controllers/ViewController.h"
#include <set>

namespace morphglass {
class BackdropSourceView;
class HoverGestureRecognizer;
class ImageView;
} // namespace morphglass

namespace dewmorph {

class WallpaperView;

// What the Dock asks for. What is found is told on the main thread.
struct DockActions {
    std::function<void(const std::string &application)> open;
    std::function<void(const std::string &window)> focus;
    std::function<void(const std::string &window)> close;
    // The picture of a window that is in the Dock, or null when it cannot be seen.
    std::function<
        void(const std::string &window, std::function<void(std::shared_ptr<const morphglass::Image>)> found)>
        takePicture;
    // What the folder of the downloads has, the newest first.
    std::function<void(std::function<void(std::vector<morphglass::DockStackItem>)> found)> findDownloads;
    // Nothing for that folder itself.
    std::function<void(const std::string &uri)> openDownload;
    std::function<void()> openTrash;
    std::function<void()> emptyTrash;
    // The ones of the shell: the applications and the settings of the Dock.
    std::function<void(const std::string &word)> tell;
    std::function<void(const std::function<void(DockSettings &)> &change)> keep;
    // The window of the Dock: as large as the screen or not, whether it takes all of the pointer, where it
    // takes it otherwise, and how much of the screen the other windows leave it.
    std::function<void(bool)> grow;
    std::function<void(bool)> capture;
    std::function<void(const std::vector<lightmorph::Rect> &)> take;
    std::function<void(int)> reserve;
    // Of what is behind it in a part of the screen, in its points, and one that goes on where the compositor
    // tells. Null when it cannot be seen.
    std::function<std::shared_ptr<const morphglass::Image>(lightmorph::Rect)> picture;
    // Where its icons are in the screen.
    std::function<void(const std::vector<DockPlace> &)> place;
};

// The Dock: what the user keeps, what is open, the windows that were minimized, the downloads and the trash.
class DockController final : public morphglass::ViewController, public morphglass::DockDelegate {
    public:
    // How far its window goes into the screen while nothing is open: what an icon takes at its largest, with
    // its name over it or jumping.
    static constexpr int depth = 300;

    static int restingDepth(const DockSettings &settings);

    DockController(DockActions actions, DockSettings settings, lightmorph::Size screen);

    void setApplications(std::vector<Application> applications);

    void setWindows(std::vector<OpenWindow> windows);

    // The size that the compositor gives its window, which a menu is placed in.
    void setGiven(lightmorph::Size size);

    void setSettings(const DockSettings &settings);

    void setTrashFull(bool isFull);

    // What is behind its glass. Null when it is not known.
    void setWallpaper(const std::shared_ptr<const morphglass::Image> &picture);

    // All of the applications are over the screen, as far as this from its edge, and the Dock has what they have
    // behind them. None when they go.
    void setVeil(std::optional<double> depth);

    const std::shared_ptr<morphglass::Dock> &dock() const {
        return dock_;
    }

    void dockDidSelectItem(morphglass::Dock &dock, const morphglass::DockItem &item) override;

    std::shared_ptr<morphglass::Menu>
    dockMenuForItem(morphglass::Dock &dock, const morphglass::DockItem &item) override;

    void dockDidMoveItem(morphglass::Dock &dock, const morphglass::DockItem &item) override;

    void dockDidRemoveItem(morphglass::Dock &dock, const morphglass::DockItem &item) override;

    void dockDidChangeTileSize(morphglass::Dock &dock) override;

    void dockDidSelectStackItem(
        morphglass::Dock &dock, const morphglass::DockItem &item, const morphglass::DockStackItem &chosen
    ) override;

    void dockDidOpenStack(morphglass::Dock &dock, const morphglass::DockItem &item) override;

    void dockDidLayout(morphglass::Dock &dock) override;

    void dockDidDismiss(morphglass::Dock &dock) override;

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    private:
    void update(bool isAnimated = true);

    void layoutVeil();

    std::shared_ptr<const morphglass::Image> iconOf(const std::string &identifier);

    // Its windows, the one that was used last first.
    std::vector<OpenWindow> windowsOf(const std::string &identifier) const;

    void open(const std::string &identifier);

    // Once its window has room for what is opened.
    void openPending();

    void hover(morphglass::HoverGestureRecognizer &gesture);

    // What is in the screen beside the Dock, this far from it, for the glass that opens there.
    void see(std::shared_ptr<morphglass::ImageView> &view, double length);

    // The same where the compositor tells what is behind the Dock: always, this far from its edge.
    void seeBehind(double length);

    void present(std::function<void()> open);

    void shrinkLater();

    std::shared_ptr<morphglass::Menu> menuOf(const morphglass::DockItem &item);

    std::shared_ptr<morphglass::Menu> ownMenu();

    void askToEmpty();

    void after(double seconds, std::function<void()> work);

    const DockActions actions_;
    DockSettings settings_;
    const lightmorph::Size screen_;
    DockContent content_;
    std::shared_ptr<morphglass::Dock> dock_;
    std::shared_ptr<morphglass::BackdropSourceView> desktop_;
    std::shared_ptr<WallpaperView> wallpaper_;
    std::shared_ptr<morphglass::View> veil_;
    double veilDepth_ = 0;
    // The windows behind a menu and, over it, behind the names, from before there was one.
    std::shared_ptr<morphglass::ImageView> behind_;
    std::shared_ptr<morphglass::ImageView> behindNames_;
    // What is behind it now, where the compositor tells, and how far from its edge. Nothing until it is asked.
    std::shared_ptr<morphglass::ImageView> live_;
    double liveLength_ = 0;
    std::optional<bool> isLive_;
    std::map<std::string, std::shared_ptr<const morphglass::Image>> icons_;
    // By their numbers, the last one in use first.
    std::vector<std::string> used_;
    // Those that were opened and have no window yet.
    std::set<std::string> opening_;
    bool isReady_ = false;
    bool isTall_ = false;
    bool isPresenting_ = false;
    // Nothing until the compositor answers.
    std::optional<lightmorph::Size> given_;
    // What waits for the window to be as large as the screen.
    std::function<void()> pending_;
    // Counts what was opened, for what is closed later not to close the next one.
    unsigned presented_ = 0;
    std::vector<lightmorph::Rect> taken_;
    int reserved_ = -1;
    std::vector<DockPlace> places_;
};

} // namespace dewmorph
