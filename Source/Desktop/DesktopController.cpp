//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Desktop/DesktopController.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include "Wallpaper/WallpaperView.h"
#include "Windows/ScreenPicture.h"
#include <algorithm>

namespace dewmorph {

using namespace morphglass;

namespace {

constexpr const char *desktopGroup = "desktop";
// What a menu takes to go, with some more.
constexpr double closingTime = 0.4;
constexpr double coverTime = 0.3;

std::shared_ptr<ImageView> makeStill(const std::shared_ptr<const Image> &picture, lightmorph::Rect frame) {
    const auto view = std::make_shared<ImageView>();
    view->setContentGravity(lightmorph::ContentGravity::Resize);
    view->setImage(picture);
    view->setFrame(frame);
    return view;
}

} // namespace

DesktopController::DesktopController(
    DesktopActions actions, std::vector<WidgetPlacement> widgets, bool isIntroduced
)
    : actions_(std::move(actions)), kept_(std::move(widgets)), isIntroduced_(isIntroduced) {}

void DesktopController::viewDidLoad() {
    ViewController::viewDidLoad();
    const auto self = std::static_pointer_cast<DesktopController>(shared_from_this());
    plugins_ = PluginWidgets::create([this](const PluginPress &press) { actions_.ask(lineOf(press)); });
    board_ = WidgetBoard::create(centerWidgets([this] { return charges_; }), kept_);
    board_->setSuggestions(
        {{"calendar", WidgetFamily::Large},
         {"clock", WidgetFamily::Small},
         {"batteries", WidgetFamily::Medium}}
    );
    board_->setShowsIntroduction(!isIntroduced_);
    board_->setDelegate(self);
    view()->addSubview(board_);
    view()->addInteraction(std::make_shared<ContextMenuInteraction>(self));
    const auto tap = std::make_shared<TapGestureRecognizer>();
    // Not the presses of the gallery and the widgets, which come here too.
    tap->setShouldReceive([this](const PointerEvent &event) {
        const auto point = view()->window()->convertPointToView(event.location, view());
        return point && view()->hitTest(*point) == view();
    });
    tap->addTarget(self, &DesktopController::pressed);
    view()->addGestureRecognizer(tap);
}

void DesktopController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto bounds = view()->bounds();
    board_->setFrame(bounds);
    // One that was kept with a larger screen would be out of reach.
    auto widgets = board_->placements();
    for (WidgetPlacement &each : widgets) {
        const auto size = sizeOfWidget(each.family);
        each.origin.x = std::clamp(each.origin.x, 0.0, std::max(0.0, bounds.size.width - size.width));
        each.origin.y = std::clamp(each.origin.y, 0.0, std::max(0.0, bounds.size.height - size.height));
    }
    if (bounds.size.width > 0 && widgets != board_->placements()) {
        board_->setPlacements(std::move(widgets));
    }
    if (desktop_) {
        const double top = additionalSafeAreaInsets().top;
        desktop_->setFrame(bounds);
        wallpaper_->setFrame(bounds);
        cover_->setFrame({0, top, bounds.size.width, bounds.size.height - top});
        covering_->setFrame({0, -top, bounds.size.width, bounds.size.height});
    }
}

void DesktopController::setCharges(std::vector<Charge> charges) {
    charges_ = std::move(charges);
    board_->reloadWidgets("batteries");
}

void DesktopController::updateWidgets() {
    board_->setWidgets(centerWidgets([this] { return charges_; }, plugins_.get(), hasGlassWidgets_));
}

void DesktopController::setPlugins(std::vector<PluginManifest> plugins) {
    if (plugins_->setPlugins(std::move(plugins))) {
        updateWidgets();
    }
}

void DesktopController::setPluginContent(const std::string &kind, const std::string &content) {
    plugins_->setContent(kind, content);
}

void DesktopController::setGlassWidgets(bool isGlass) {
    if (std::exchange(hasGlassWidgets_, isGlass) != isGlass) {
        updateWidgets();
    }
}

void DesktopController::setCovered(bool isCovered) {
    isCovered_ = isCovered;
    board_->setDimmed(isCovered_ && !isEditing_);
}

void DesktopController::setTaken(EdgeInsets taken) {
    setAdditionalSafeAreaInsets(taken);
    view()->setNeedsLayout();
}

void DesktopController::setWallpaperLoader(LoadWallpaper load) {
    ++wallpaperRequest_;
    loadWallpaper_ = std::move(load);
    requestedWallpaper_ = false;
    if (!loadWallpaper_) {
        setWallpaper(nullptr);
        return;
    }
    updateWallpaper();
}

void DesktopController::updateWallpaper() {
    if (!loadWallpaper_) {
        return;
    }
    if (!isEditing_ && !hasMenu_ && board_->placements().empty()) {
        if (requestedWallpaper_) {
            ++wallpaperRequest_;
            requestedWallpaper_ = false;
        }
        if (desktop_) {
            setWallpaper(nullptr);
        }
        return;
    }
    if (requestedWallpaper_) {
        return;
    }
    requestedWallpaper_ = true;
    // A different file may have been chosen, or the menu closed, while it was being read.
    loadWallpaper_([weak = weak_from_this(), request = wallpaperRequest_](auto picture, bool moves) {
        const auto self = std::static_pointer_cast<DesktopController>(weak.lock());
        if (self && request == self->wallpaperRequest_) {
            self->setWallpaper(picture, moves);
        }
    });
}

void DesktopController::setWallpaper(const std::shared_ptr<const Image> &picture, bool moves) {
    moves_ = moves;
    if (desktop_) {
        desktop_->removeFromSuperview();
        cover_->removeFromSuperview();
        desktop_ = nullptr;
        cover_ = nullptr;
        wallpaper_.reset();
        covering_.reset();
        live_ = nullptr;
    }
    view()->window()->setBackdropGroupName(picture ? std::optional<std::string>(desktopGroup) : std::nullopt);
    if (!picture) {
        return;
    }
    desktop_ = BackdropSourceView::create(desktopGroup);
    wallpaper_ = WallpaperView::create(picture, {});
    desktop_->contentView()->addSubview(wallpaper_);
    if (behind_) {
        desktop_->contentView()->addSubview(behind_);
    }
    view()->insertSubview(desktop_, 0);
    cover_ = std::make_shared<View>();
    cover_->setClipsToBounds(true);
    cover_->setUserInteractionEnabled(false);
    cover_->setAlpha(isEditing_ ? 1 : 0);
    covering_ = WallpaperView::create(picture, {});
    cover_->addSubview(covering_);
    view()->insertSubview(cover_, 1);
    view()->setNeedsLayout();
    followWallpaper();
}

void DesktopController::followWallpaper() {
    if (live_) {
        std::exchange(live_, nullptr)->removeFromSuperview();
    }
    if (!desktop_ || !moves_ || isEditing_ || hasMenu_ || board_->placements().empty()) {
        return;
    }
    // What the glass bends comes from a little beside it.
    constexpr double around = 40;
    double left = view()->bounds().size.width;
    double top = view()->bounds().size.height;
    double right = 0;
    double bottom = 0;
    for (const WidgetPlacement &each : board_->placements()) {
        const auto size = sizeOfWidget(each.family);
        left = std::min(left, each.origin.x - around);
        top = std::min(top, each.origin.y - around);
        right = std::max(right, each.origin.x + size.width + around);
        bottom = std::max(bottom, each.origin.y + size.height + around);
    }
    left = std::max(std::floor(left), 0.0);
    top = std::max(std::floor(top), 0.0);
    const lightmorph::Rect part{
        left,
        top,
        std::min(std::ceil(right), view()->bounds().size.width) - left,
        std::min(std::ceil(bottom), view()->bounds().size.height) - top
    };
    const auto picture = part.size.width > 0 && part.size.height > 0 ? actions_.behind(part) : nullptr;
    if (!picture || !isLive(*picture)) {
        return;
    }
    live_ = makeLiveView(picture);
    live_->setFrame(part);
    desktop_->contentView()->insertSubview(live_, 1);
}

std::shared_ptr<ContextMenuConfiguration>
DesktopController::configurationForMenuAtLocation(ContextMenuInteraction &, lightmorph::Point) {
    return ContextMenuConfiguration::create("desktop", [this](const auto &) {
        const auto row = [](const std::string &title, const char *symbol, std::function<void()> act) {
            return Action::create(
                title,
                Image::systemNamed(
                    symbol, ImageSymbolConfiguration::withPointSize(14, ImageSymbolWeight::Medium)
                ),
                "",
                [act = std::move(act)](Action &) { act(); }
            );
        };
        const auto part = [](std::vector<std::shared_ptr<MenuElement>> rows) {
            return Menu::create("", nullptr, {}, MenuOptions::DisplayInline, std::move(rows));
        };
        const auto asking = [this](const char *word) { return [this, word] { asked_ = word; }; };
        // shortcut: without "Use Stacks", "Sort By", "Clean Up" and the others of a Mac that are for the files
        // on the desktop, which this one does not show; add them with those.
        return Menu::create(
            {part(
                 {row(tr("New Folder"), "folder.badge.plus", actions_.makeFolder),
                  row(tr("Open in Files"), "folder", actions_.openFolder)}
             ),
             part(
                 {row(tr("Get Info"), "info.circle", actions_.showInfo),
                  row(tr("Change Wallpaper…"), "photo", asking("wallpaper")),
                  row(tr("Edit Widgets…"), "square.grid.2x2", [this] { edit(); })}
             ),
             part({row(tr("Take Screenshot…"), "camera", asking("screenshot"))}),
             part(
                 {row(tr("Display Settings…"), "sun.max.fill", asking("display")),
                  row(tr("Dock Settings…"), "dock.rectangle", asking("dock"))}
             )}
        );
    });
}

void DesktopController::widgetBoardDidChange(WidgetBoard &board) {
    actions_.keep(board.placements());
    updateWallpaper();
}

void DesktopController::edit() {
    if (!std::exchange(isEditing_, true)) {
        updateWallpaper();
        actions_.capture(true);
        if (still_) {
            std::exchange(still_, nullptr)->removeFromSuperview();
        }
        setCovered(isCovered_);
        followWallpaper();
        if (cover_) {
            View::animate(coverTime, [cover = cover_] { cover->setAlpha(1); });
        }
    }
    board_->showGallery();
}

void DesktopController::widgetBoardDidDismissGallery(WidgetBoard &) {
    isEditing_ = false;
    setCovered(isCovered_);
    const auto end = [weak = weak_from_this()](bool) {
        if (const auto self = std::static_pointer_cast<DesktopController>(weak.lock())) {
            self->settle();
        }
    };
    if (!cover_) {
        end(true);
        return;
    }
    View::animate(
        coverTime, 0, AnimationCurve::EaseInOut, [cover = cover_] { cover->setAlpha(0); }, end
    );
}

void DesktopController::pressed(TapGestureRecognizer &) {
    board_->dismissGallery();
}

void DesktopController::beginMenu() {
    ++opened_;
    hasMenu_ = true;
    updateWallpaper();
    // While it is edited it is over the others already. Otherwise its widgets would come over the windows
    // too, so what is seen stays as it is, in a picture.
    if (!isEditing_ && !still_) {
        if (const auto picture = actions_.picture()) {
            still_ = makeStill(picture, view()->bounds());
            view()->addSubview(still_);
            if (desktop_ || requestedWallpaper_) {
                behind_ = makeStill(picture, view()->bounds());
                if (desktop_) {
                    desktop_->contentView()->addSubview(behind_);
                }
            }
        }
    }
    followWallpaper();
    actions_.capture(true);
}

void DesktopController::endMenu() {
    hasMenu_ = false;
    view()->window()->eventDispatcher()->addTimer(
        Timer::create(closingTime, false, [weak = weak_from_this(), opened = opened_](Timer &) {
            const auto self = std::static_pointer_cast<DesktopController>(weak.lock());
            if (self && self->opened_ == opened) {
                self->settle();
            }
        })
    );
}

void DesktopController::settle() {
    if (hasMenu_) {
        return;
    }
    for (auto *view : {&still_, &behind_}) {
        if (*view) {
            std::exchange(*view, nullptr)->removeFromSuperview();
        }
    }
    if (isEditing_) {
        // The menu that opened it had the keyboard, and left it to nobody.
        board_->becomeFirstResponder();
    } else {
        actions_.capture(false);
        updateWallpaper();
        followWallpaper();
    }
    // Not before, or a screenshot would have the menu in it.
    if (const auto word = std::exchange(asked_, {}); !word.empty()) {
        actions_.ask(word);
    }
}

} // namespace dewmorph
