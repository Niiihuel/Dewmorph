//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Menus/ContextMenuInteraction/ContextMenuInteraction.h"
#include "Morphglass/Views/Widget/WidgetBoard.h"
#include "Notifications/CenterWidgets.h"
#include "Plugins/PluginWidgets.h"

namespace morphglass {
class BackdropSourceView;
class ImageView;
} // namespace morphglass

namespace dewmorph {

class WallpaperView;

struct DesktopActions {
    std::function<void()> makeFolder;
    std::function<void()> showInfo;
    // In the files.
    std::function<void()> openFolder;
    // For what is of the shell: a pane of its settings, or a word that the bar knows.
    std::function<void(const std::string &word)> ask;
    std::function<void(const std::vector<morphglass::WidgetPlacement> &)> keep;
    // The user closed the card that tells how to begin.
    std::function<void()> introduced;
    // Whether its window is over the others, with the pointer and the keyboard.
    std::function<void(bool)> capture;
    // What the screen shows now. Null when it cannot be seen.
    std::function<std::shared_ptr<const morphglass::Image>()> picture;
    // What is behind it in this part of the screen, which goes on where the compositor tells.
    std::function<std::shared_ptr<const morphglass::Image>(lightmorph::Rect)> behind;
};

// The desktop: its widgets, and the menu of what has none.
class DesktopController final : public morphglass::ViewController,
                                public morphglass::WidgetBoardDelegate,
                                public morphglass::ContextMenuInteractionDelegate {
    public:
    DesktopController(DesktopActions actions, std::vector<morphglass::WidgetPlacement> widgets, bool isIntroduced);

    const std::shared_ptr<morphglass::WidgetBoard> &board() const {
        return board_;
    }

    void setCharges(std::vector<Charge> charges);

    // Those that are on, whose widgets are offered with the others.
    void setPlugins(std::vector<PluginManifest> plugins);

    // What a plugin says that is in a widget.
    void setPluginContent(const std::string &kind, const std::string &content);

    void setGlassWidgets(bool isGlass);

    // Whether there is a window over it.
    void setCovered(bool isCovered);

    // What is behind its glass, and hides the windows while it is edited. Null when it is not known. One that
    // moves is asked for as it does.
    void setWallpaper(const std::shared_ptr<const morphglass::Image> &picture, bool moves = false);

    // The wallpaper has its own window. This one needs a copy only for widgets, menus and editing.
    using WallpaperLoaded = std::function<void(std::shared_ptr<const morphglass::Image>, bool)>;
    using LoadWallpaper = std::function<void(WallpaperLoaded)>;
    void setWallpaperLoader(LoadWallpaper load);

    // What the header and the Dock take of the screen.
    void setTaken(morphglass::EdgeInsets taken);

    std::shared_ptr<morphglass::ContextMenuConfiguration>
    configurationForMenuAtLocation(morphglass::ContextMenuInteraction &, lightmorph::Point) override;

    void willDisplayMenu(
        morphglass::ContextMenuInteraction &, const morphglass::ContextMenuConfiguration &
    ) override {
        beginMenu();
    }

    void
    willEnd(morphglass::ContextMenuInteraction &, const morphglass::ContextMenuConfiguration &) override {
        endMenu();
    }

    void widgetBoardDidChange(morphglass::WidgetBoard &board) override;

    void widgetBoardDidSelect(
        morphglass::WidgetBoard &, const morphglass::WidgetPlacement &placement
    ) override {
        plugins_->press(placement.kind);
    }

    void widgetBoardWantsGallery(morphglass::WidgetBoard &) override {
        edit();
    }

    void widgetBoardDidDismissGallery(morphglass::WidgetBoard &) override;

    void widgetBoardDidCloseIntroduction(morphglass::WidgetBoard &) override {
        actions_.introduced();
    }

    void widgetBoardWillShowMenu(morphglass::WidgetBoard &) override {
        beginMenu();
    }

    void widgetBoardWillEndMenu(morphglass::WidgetBoard &) override {
        endMenu();
    }

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    private:
    void edit();

    void updateWidgets();

    void beginMenu();

    void endMenu();

    // Behind the windows again, unless something else is open.
    void settle();

    // The wallpaper as it moves behind the widgets, while there is nothing else there.
    void followWallpaper();

    void updateWallpaper();

    void pressed(morphglass::TapGestureRecognizer &gesture);

    const DesktopActions actions_;
    // For when the menu is gone.
    std::string asked_;
    const std::vector<morphglass::WidgetPlacement> kept_;
    const bool isIntroduced_;
    std::vector<Charge> charges_;
    std::shared_ptr<PluginWidgets> plugins_;
    bool hasGlassWidgets_ = false;
    std::shared_ptr<morphglass::WidgetBoard> board_;
    LoadWallpaper loadWallpaper_;
    unsigned wallpaperRequest_ = 0;
    bool requestedWallpaper_ = false;
    std::shared_ptr<morphglass::BackdropSourceView> desktop_;
    std::shared_ptr<WallpaperView> wallpaper_;
    std::shared_ptr<morphglass::ImageView> live_;
    bool moves_ = false;
    // The wallpaper again, to be seen and not only through the glass, under the header.
    std::shared_ptr<morphglass::View> cover_;
    std::shared_ptr<WallpaperView> covering_;
    // The screen as it was when a menu opened, over the widgets, and the same for the glass of the menu.
    std::shared_ptr<morphglass::ImageView> still_;
    std::shared_ptr<morphglass::ImageView> behind_;
    bool hasMenu_ = false;
    bool isEditing_ = false;
    bool isCovered_ = false;
    // Counts the menus, for the end of one not to take away the next.
    unsigned opened_ = 0;
};

} // namespace dewmorph
