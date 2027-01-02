//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Dock/DockController.h"
#include "Applications/ApplicationIcon.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include "Launcher/LaunchpadView.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/Application/Window.h"
#include "Services/ServiceLoop.h"
#include "Wallpaper/WallpaperView.h"
#include "Windows/ScreenPicture.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using Elements = std::vector<std::shared_ptr<MenuElement>>;

constexpr const char *desktopGroup = "dock.desktop";
// In pixels: of an icon under the pointer, in a screen of twice the points.
constexpr int iconPixels = 256;
// In seconds. The window that goes into the Dock takes this much, and its picture is there when it ends.
constexpr double minimizeTime = 0.45;
// One that does not open any window stops jumping.
constexpr double longestOpening = 15;
// What the menus and the stacks take to go.
constexpr double closingTime = 0.5;
// What the compositor takes at most to give it another size.
constexpr double resizingTime = 0.3;
// Of the edge of the screen, which brings back a Dock that is hidden.
constexpr double revealStrip = 2;
// What the names take over the Dock, and at its side.
constexpr double namesHeight = 48;
constexpr double namesWidth = 260;

std::shared_ptr<Action>
action(const std::string &title, std::function<void()> work, bool isOn = false, bool isEnabled = true) {
    const auto result = Action::create(title, [work = std::move(work)](Action &) { work(); });
    result->setState(isOn ? MenuElementState::On : MenuElementState::Off);
    if (!isEnabled) {
        result->setAttributes(MenuElementAttributes::Disabled);
    }
    return result;
}

std::shared_ptr<Menu> part(Elements elements) {
    return Menu::create("", nullptr, {}, MenuOptions::DisplayInline, std::move(elements));
}

} // namespace

int DockController::restingDepth(const DockSettings &settings) {
    // At the sides a label can take the whole width. At the bottom leave room for a jump of a little
    // more than an icon, its label, the margins of the glass and the shadow.
    if (settings.edge != DockEdge::Bottom) {
        return depth;
    }
    const int icon = settings.isMagnified ? std::max(settings.size, settings.magnifiedSize) : settings.size;
    const int needed = 2 * std::clamp(icon, DockSettings::leastSize, DockSettings::mostSize) + 96;
    // Keep the origin aligned with the samples of the label's backdrop at both 1x and 2x.
    constexpr int step = 64;
    return depth - std::max(0, depth - needed) / step * step;
}

DockController::DockController(DockActions actions, DockSettings settings, lightmorph::Size screen)
    : actions_(std::move(actions)), settings_(std::move(settings)), screen_(screen) {
    content_.kept = settings_.applications.value_or(std::vector<std::string>());
}

void DockController::viewDidLoad() {
    ViewController::viewDidLoad();
    dock_ = Dock::create();
    dock_->setDelegate(std::static_pointer_cast<DockController>(shared_from_this()));
    view()->addSubview(dock_);
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(std::static_pointer_cast<DockController>(shared_from_this()), &DockController::hover);
    view()->addGestureRecognizer(hover);
    setSettings(settings_);
}

void DockController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto size = view()->bounds().size;
    dock_->setFrame({0, 0, size.width, size.height});
    if (desktop_) {
        // Where it is in the screen, whose lower edge this always touches.
        const double left = settings_.edge == DockEdge::Right ? size.width - screen_.width : 0;
        desktop_->setFrame({left, size.height - screen_.height, screen_.width, screen_.height});
        wallpaper_->setFrame(desktop_->bounds());
    }
    layoutVeil();
    // Not while it is being laid out.
    after(0, [this] { openPending(); });
}

void DockController::openPending() {
    if (pending_ && given_ == view()->bounds().size) {
        std::exchange(pending_, nullptr)();
    }
}

void DockController::setGiven(lightmorph::Size size) {
    if ((settings_.edge == DockEdge::Bottom ? size.height : size.width) > depth) {
        given_ = size;
        after(0, [this] { openPending(); });
    }
}

void DockController::setApplications(std::vector<Application> applications) {
    content_.applications = std::move(applications);
    icons_.clear();
    update(std::exchange(isReady_, true));
}

void DockController::setWindows(std::vector<OpenWindow> windows) {
    for (const OpenWindow &window : windows) {
        if (window.isFocused) {
            std::erase(used_, window.id);
            used_.insert(used_.begin(), window.id);
        }
        const auto before = std::ranges::find(content_.windows, window.id, &OpenWindow::id);
        const bool wasThere = before != content_.windows.end();
        if (!wasThere) {
            const std::string item = dockItemOf(content_, window);
            if (opening_.erase(item) > 0) {
                dock_->stopBouncingItem(item);
            }
        }
        if (window.isMinimized && !(wasThere && before->isMinimized)) {
            // Those that were in it before this began have arrived long ago.
            const auto arrival =
                std::chrono::steady_clock::now() + std::chrono::duration<double>(wasThere ? minimizeTime : 0);
            actions_.takePicture(
                window.id,
                [this, id = window.id, application = dockItemOf(content_, window), arrival](
                    const std::shared_ptr<const Image> &picture
                ) {
                    const auto icon = iconOf(application);
                    const auto shown = picture ? dockPicture(picture, icon, iconPixels) : icon;
                    const std::chrono::duration<double> left = arrival - std::chrono::steady_clock::now();
                    after(left.count(), [this, id, shown] {
                        if (std::ranges::any_of(content_.windows, [&](const OpenWindow &each) {
                                return each.id == id && each.isMinimized;
                            })) {
                            content_.pictures[id] = shown;
                            update();
                        }
                    });
                }
            );
        } else if (!window.isMinimized) {
            content_.pictures.erase(window.id);
        }
    }
    const auto isGone = [&](const std::string &id) {
        return std::ranges::find(windows, id, &OpenWindow::id) == windows.end();
    };
    std::erase_if(used_, isGone);
    std::erase_if(content_.pictures, [&](const auto &each) { return isGone(each.first); });
    std::set<std::string> calling;
    for (const OpenWindow &window : windows) {
        if (window.isUrgent) {
            calling.insert(dockItemOf(content_, window));
        }
    }
    for (const OpenWindow &window : content_.windows) {
        if (const auto item = dockItemOf(content_, window); window.isUrgent && !calling.contains(item)) {
            dock_->stopBouncingItem(item);
        }
    }
    content_.windows = std::move(windows);
    update();
    for (const std::string &item : calling) {
        dock_->bounceItem(item, false, DockBounce::Attention);
    }
}

void DockController::setSettings(const DockSettings &settings) {
    const bool isElsewhere = settings.edge != settings_.edge;
    settings_ = settings;
    content_.kept = settings_.applications.value_or(std::vector<std::string>());
    if (!dock_) {
        return;
    }
    dock_->setEdge(settings_.edge);
    dock_->setTileSize(settings_.size);
    dock_->setMagnifiedSize(
        settings_.isMagnified ? std::optional<double>(settings_.magnifiedSize) : std::nullopt
    );
    dock_->setAutohides(settings_.hides);
    if (isElsewhere) {
        view()->setNeedsLayout();
    }
    update();
}

void DockController::setTrashFull(bool isFull) {
    content_.isTrashFull = isFull;
    update();
}

void DockController::setWallpaper(const std::shared_ptr<const Image> &picture) {
    if (desktop_) {
        desktop_->removeFromSuperview();
        desktop_ = nullptr;
        wallpaper_.reset();
        behind_ = behindNames_ = live_ = nullptr;
    }
    view()->window()->setBackdropGroupName(picture ? std::optional<std::string>(desktopGroup) : std::nullopt);
    if (!picture) {
        return;
    }
    // Where the compositor cannot tell what is behind it a window under the Dock is not seen through its glass,
    // which has the wallpaper, and its names and its menus have a still picture of what is beside it.
    desktop_ = BackdropSourceView::create(desktopGroup);
    wallpaper_ = WallpaperView::create(picture, {});
    desktop_->contentView()->addSubview(wallpaper_);
    view()->insertSubview(desktop_, 0);
    view()->setNeedsLayout();
    liveLength_ = 0;
    after(0, [this] { dockDidLayout(*dock_); });
}

void DockController::setVeil(std::optional<double> depth) {
    if (const auto before = std::exchange(veil_, nullptr)) {
        View::animate(
            LaunchpadView::going, [before] { before->setAlpha(0); }, [before](bool) { before->removeFromSuperview(); }
        );
    }
    if (!depth || !desktop_) {
        return;
    }
    veilDepth_ = *depth;
    veil_ = std::make_shared<View>();
    veil_->setClipsToBounds(true);
    veil_->setUserInteractionEnabled(false);
    veil_->addSubview(
        std::make_shared<VisualEffectView>(BlurEffect::effectWithStyle(LaunchpadView::veil), desktopGroup)
    );
    layoutVeil();
    veil_->setAlpha(0);
    view()->insertSubview(veil_, 1);
    View::animate(LaunchpadView::coming, [this] { veil_->setAlpha(1); });
}

void DockController::layoutVeil() {
    if (!veil_) {
        return;
    }
    const auto size = view()->bounds().size;
    const bool isRight = settings_.edge == DockEdge::Right;
    const bool isBelow = settings_.edge == DockEdge::Bottom;
    const lightmorph::Size strip{isBelow ? size.width : veilDepth_, isBelow ? veilDepth_ : size.height};
    veil_->setFrame({isRight ? size.width - strip.width : 0, size.height - strip.height, strip.width, strip.height});
    // It goes past the strip, for what is beside it to be in its blur as well.
    constexpr double past = 64;
    veil_->subviews().front()->setFrame(
        {isRight ? -past : 0,
         isBelow ? -past : 0,
         strip.width + (isBelow ? 0 : past),
         strip.height + (isBelow ? past : 0)}
    );
}

void DockController::update(bool isAnimated) {
    // Without them it would have nothing, and then all of them at once.
    if (isReady_ && dock_) {
        dock_->setItems(
            dockItems(content_, [this](const std::string &identifier) { return iconOf(identifier); }),
            isAnimated
        );
    }
}

std::shared_ptr<const Image> DockController::iconOf(const std::string &identifier) {
    const std::string name =
        identifier == dockTrash && content_.isTrashFull ? identifier + "-full" : identifier;
    const auto [known, isNew] = icons_.try_emplace(name);
    if (!isNew) {
        return known->second;
    }
    const auto first = [](std::initializer_list<const char *> names) {
        std::shared_ptr<const Image> found;
        for (const char *each : names) {
            found = found ? found : themeIcon(each, "", iconPixels);
        }
        return found;
    };
    auto &icon = known->second;
    if (identifier == dockLauncher) {
        icon = first({"io.github.niiihuel.Dewmorph.Applications", "view-app-grid", "applications-other"});
    } else if (identifier == dockDownloads) {
        icon = first({"io.github.niiihuel.Dewmorph.Downloads", "folder-download", "folder"});
    } else if (identifier == dockTrash) {
        icon = content_.isTrashFull ? first({"io.github.niiihuel.Dewmorph.TrashFull", "user-trash-full"})
                                    : first({"io.github.niiihuel.Dewmorph.Trash", "user-trash"});
    } else if (identifier.starts_with(dockProgram)) {
        icon = fitted(applicationIcon({identifier.substr(std::string_view(dockProgram).size())}), iconPixels);
    } else {
        const auto found = std::ranges::find(content_.applications, identifier, &Application::id);
        if (found != content_.applications.end()) {
            icon = fitted(themeIcon(found->iconName, "", iconPixels), iconPixels);
            icon = icon ? icon : found->menuIcon();
        }
    }
    icon = icon ? icon : first({"application-x-executable"});
    return icon;
}

std::vector<OpenWindow> DockController::windowsOf(const std::string &identifier) const {
    std::vector<OpenWindow> all;
    for (const OpenWindow &window : content_.windows) {
        if (dockItemOf(content_, window) == identifier) {
            all.push_back(window);
        }
    }
    std::ranges::stable_sort(all, {}, [this](const OpenWindow &each) {
        return std::pair(each.isMinimized, std::ranges::find(used_, each.id) - used_.begin());
    });
    return all;
}

void DockController::open(const std::string &identifier) {
    if (const auto windows = windowsOf(identifier); !windows.empty()) {
        actions_.focus(windows.front().id);
        return;
    }
    if (identifier.starts_with(dockProgram) || !opening_.insert(identifier).second) {
        return;
    }
    dock_->bounceItem(identifier);
    actions_.open(identifier);
    after(longestOpening, [this, identifier] {
        if (opening_.erase(identifier) > 0) {
            dock_->stopBouncingItem(identifier);
        }
    });
}

void DockController::dockDidSelectItem(Dock &, const DockItem &item) {
    if (item.identifier == dockLauncher) {
        actions_.tell("applications");
    } else if (item.identifier == dockTrash) {
        actions_.openTrash();
    } else if (item.identifier == dockDownloads) {
        actions_.findDownloads([this](std::vector<DockStackItem> items) {
            present([this, items = std::move(items)]() mutable {
                dock_->showStack(
                    dockDownloads,
                    {.title = tr("Downloads"), .items = std::move(items), .openTitle = [](size_t left) {
                         return left ? std::to_string(left) + tr(" More in Files")
                                     : std::string(tr("Open in Files"));
                     }}
                );
            });
        });
    } else if (item.identifier.starts_with(dockWindow)) {
        actions_.focus(item.identifier.substr(std::string_view(dockWindow).size()));
    } else {
        open(item.identifier);
    }
}

void DockController::dockDidSelectStackItem(Dock &, const DockItem &, const DockStackItem &chosen) {
    actions_.openDownload(chosen.identifier);
}

void DockController::dockDidOpenStack(Dock &, const DockItem &) {
    actions_.openDownload("");
}

void DockController::dockDidMoveItem(Dock &dock, const DockItem &) {
    actions_.keep([kept = keptIn(dock.items())](DockSettings &now) { now.applications = kept; });
}

void DockController::dockDidRemoveItem(Dock &dock, const DockItem &item) {
    dockDidMoveItem(dock, item);
    // One that is open goes to its place among the others.
    after(0, [this] { update(); });
}

void DockController::dockDidChangeTileSize(Dock &dock) {
    actions_.keep([size = static_cast<int>(dock.tileSize())](DockSettings &now) { now.size = size; });
}

// Its window is too low for a menu, which opens once there is room for it.
std::shared_ptr<Menu> DockController::dockMenuForItem(Dock &, const DockItem &item) {
    if (isPresenting_ && !pending_) {
        return menuOf(item);
    }
    present([this, identifier = item.identifier] { dock_->showMenu(identifier); });
    return nullptr;
}

void DockController::hover(HoverGestureRecognizer &gesture) {
    if (gesture.state() == GestureState::Began && !isPresenting_ && !isLive_.value_or(false)) {
        see(behindNames_, settings_.edge == DockEdge::Bottom ? namesHeight : namesWidth);
    }
}

void DockController::see(std::shared_ptr<ImageView> &view, double length) {
    if (!desktop_) {
        return;
    }
    const auto size = this->view()->bounds().size;
    const auto glass = dock_->glassFrame();
    lightmorph::Rect part{0, 0, screen_.width, screen_.height};
    if (settings_.edge == DockEdge::Bottom) {
        const double end = screen_.height - size.height + glass.origin.y;
        part.size.height = std::floor(std::min(end, length));
        part.origin.y = std::floor(end) - part.size.height;
    } else if (settings_.edge == DockEdge::Left) {
        part.origin.x = std::ceil(glass.origin.x + glass.size.width);
        part.size.width = std::min(screen_.width - part.origin.x, length);
    } else {
        const double end = std::floor(screen_.width - size.width + glass.origin.x);
        part.size.width = std::min(end, length);
        part.origin.x = end - part.size.width;
    }
    const auto picture = part.size.width > 0 && part.size.height > 0 ? actions_.picture(part) : nullptr;
    if (!view) {
        view = std::make_shared<ImageView>();
        view->setContentGravity(lightmorph::ContentGravity::Resize);
    }
    view->setImage(picture);
    view->setFrame(part);
    // The one of the names is over the other, which may have a name in it.
    for (const auto &each : {behind_, behindNames_}) {
        if (each) {
            desktop_->contentView()->addSubview(each);
        }
    }
}

void DockController::seeBehind(double length) {
    if (!desktop_ || !isLive_.value_or(true)) {
        return;
    }
    const auto edge = settings_.edge;
    lightmorph::Rect part{0, 0, screen_.width, screen_.height};
    if (edge == DockEdge::Bottom) {
        part.size.height = std::min(std::ceil(length), screen_.height);
        part.origin.y = screen_.height - part.size.height;
    } else {
        part.size.width = std::min(std::ceil(length), screen_.width);
        part.origin.x = edge == DockEdge::Left ? 0 : screen_.width - part.size.width;
    }
    const auto picture = actions_.picture(part);
    if (!picture) {
        return;
    }
    isLive_ = isLive(*picture);
    if (!*isLive_) {
        return;
    }
    if (live_) {
        live_->removeFromSuperview();
    }
    live_ = makeLiveView(picture);
    live_->setFrame(part);
    liveLength_ = length;
    desktop_->contentView()->addSubview(live_);
}

void DockController::present(std::function<void()> open) {
    if (!isTall_ && isLive_.value_or(false)) {
        seeBehind(std::max(screen_.width, screen_.height));
    } else if (!isTall_) {
        see(behind_, std::max(screen_.width, screen_.height));
    }
    isPresenting_ = true;
    ++presented_;
    actions_.capture(true);
    const auto show = [this, open = std::move(open)] {
        open();
        // Nothing opened, as for what has no menu.
        if (isPresenting_ && !presentedViewController() && view()->window()->subviews().size() < 2) {
            dockDidDismiss(*dock_);
        }
    };
    if (isTall_) {
        show();
        return;
    }
    isTall_ = true;
    pending_ = show;
    given_.reset();
    actions_.grow(true);
    // One that was about to shrink stays as it is, and is not laid out again.
    after(resizingTime, [this] {
        given_ = view()->bounds().size;
        openPending();
    });
}

void DockController::dockDidDismiss(Dock &) {
    isPresenting_ = false;
    actions_.capture(false);
    shrinkLater();
}

void DockController::shrinkLater() {
    after(closingTime, [this, presented = presented_] {
        if (!isPresenting_ && presented == presented_ && std::exchange(isTall_, false)) {
            actions_.grow(false);
            if (behind_) {
                behind_->removeFromSuperview();
                behind_ = nullptr;
            }
            // As far as its names again, which its layout knows.
            liveLength_ = 0;
            dockDidLayout(*dock_);
        }
    });
}

std::shared_ptr<Menu> DockController::menuOf(const DockItem &item) {
    const std::string &identifier = item.identifier;
    if (item.isSeparator) {
        return ownMenu();
    }
    if (identifier == dockLauncher) {
        return Menu::create(Elements{action(tr("Open"), [this] { actions_.tell("applications"); })});
    }
    if (identifier == dockTrash) {
        return Menu::create(
            Elements{
                action(tr("Open"), [this] { actions_.openTrash(); }),
                part({action(tr("Empty Trash"), [this] { askToEmpty(); }, false, content_.isTrashFull)})
            }
        );
    }
    if (identifier == dockDownloads) {
        return Menu::create(Elements{action(tr("Open in Files"), [this] { actions_.openDownload(""); })});
    }
    if (identifier.starts_with(dockWindow)) {
        const std::string id = identifier.substr(std::string_view(dockWindow).size());
        return Menu::create(
            Elements{
                action(tr("Open"), [this, id] { actions_.focus(id); }),
                part({action(tr("Close"), [this, id] { actions_.close(id); })})
            }
        );
    }
    const auto windows = windowsOf(identifier);
    Elements all;
    if (!windows.empty()) {
        Elements names;
        for (const OpenWindow &window : windows) {
            names.push_back(action(
                window.title.empty() ? item.title : window.title,
                [this, id = window.id] { actions_.focus(id); },
                window.isFocused
            ));
        }
        all.push_back(part(std::move(names)));
    }
    if (!item.isFixed && !identifier.starts_with(dockProgram)) {
        const bool isKept = std::ranges::find(content_.kept, identifier) != content_.kept.end();
        const auto change = [this, identifier, isKept] {
            actions_.keep([&](DockSettings &now) {
                auto kept = now.applications.value_or(std::vector<std::string>());
                std::erase(kept, identifier);
                if (!isKept) {
                    kept.push_back(identifier);
                }
                now.applications = std::move(kept);
            });
        };
        all.push_back(
            part({Menu::create(tr("Options"), Elements{action(tr("Keep in Dock"), change, isKept)})})
        );
    }
    if (windows.empty()) {
        all.push_back(part({action(tr("Open"), [this, identifier] { open(identifier); })}));
    } else {
        all.push_back(part({action(tr("Quit"), [this, windows] {
            for (const OpenWindow &window : windows) {
                actions_.close(window.id);
            }
        })}));
    }
    return Menu::create(std::move(all));
}

// The one of a separator, which is that of the Dock.
std::shared_ptr<Menu> DockController::ownMenu() {
    const auto change = [this](const auto &edit) { return [this, edit] { actions_.keep(edit); }; };
    const auto side = [&](const char *title, DockEdge edge) {
        return action(title, change([edge](DockSettings &now) { now.edge = edge; }), settings_.edge == edge);
    };
    return Menu::create(
        Elements{
            part(
                {action(
                     settings_.hides ? tr("Turn Hiding Off") : tr("Turn Hiding On"),
                     change([](DockSettings &now) { now.hides = !now.hides; })
                 ),
                 action(
                     settings_.isMagnified ? tr("Turn Magnification Off") : tr("Turn Magnification On"),
                     change([](DockSettings &now) { now.isMagnified = !now.isMagnified; })
                 ),
                 Menu::create(
                     tr("Position on Screen"),
                     Elements{
                         side(tr("Left"), DockEdge::Left),
                         side(tr("Bottom"), DockEdge::Bottom),
                         side(tr("Right"), DockEdge::Right)
                     }
                 )}
            ),
            part({action(tr("Dock Settings…"), [this] { actions_.tell("settings"); })})
        }
    );
}

void DockController::askToEmpty() {
    // After its menu, which closes with the choice.
    after(closingTime, [this] {
        present([this] {
            const auto alert = AlertController::create(
                tr("Are you sure you want to permanently erase the items in the Trash?"),
                tr("You can’t undo this action.")
            );
            const auto closes = [this] { dockDidDismiss(*dock_); };
            alert->addAction(
                AlertAction::create(
                    tr("Empty Trash"), AlertAction::Style::Destructive, [this, closes](AlertAction &) {
                        actions_.emptyTrash();
                        closes();
                    }
                )
            );
            alert->addAction(
                AlertAction::create(tr("Cancel"), AlertAction::Style::Cancel, [closes](AlertAction &) {
                    closes();
                })
            );
            ViewController::present(alert);
        });
    });
}

void DockController::dockDidLayout(Dock &dock) {
    const auto size = view()->bounds().size;
    const auto glass = dock.glassFrame();
    const auto edge = settings_.edge;
    const bool isHidden = edge == DockEdge::Bottom ? glass.origin.y >= size.height
                          : edge == DockEdge::Left ? glass.origin.x + glass.size.width <= 0
                                                   : glass.origin.x >= size.width;
    std::vector<lightmorph::Rect> taken;
    std::vector<DockPlace> places;
    if (isHidden) {
        taken.push_back(
            edge == DockEdge::Bottom
                ? lightmorph::Rect{0, size.height - revealStrip, size.width, revealStrip}
                : lightmorph::Rect{
                      edge == DockEdge::Left ? 0 : size.width - revealStrip, 0, revealStrip, size.height
                  }
        );
    } else {
        // To the very edge of the screen, where the pointer stops.
        taken.push_back(
            edge == DockEdge::Bottom
                ? lightmorph::
                      Rect{glass.origin.x, glass.origin.y, glass.size.width, size.height - glass.origin.y}
            : edge == DockEdge::Left
                ? lightmorph::Rect{0, glass.origin.y, glass.origin.x + glass.size.width, glass.size.height}
                : lightmorph::Rect{
                      glass.origin.x, glass.origin.y, size.width - glass.origin.x, glass.size.height
                  }
        );
    }
    const lightmorph::Point corner{
        edge == DockEdge::Right ? screen_.width - size.width : 0, screen_.height - size.height
    };
    bool isNextKnown = false;
    for (const DockItem &item : dock.items()) {
        const auto frame = dock.frameOfItem(item.identifier);
        if (item.isSeparator || !frame) {
            continue;
        }
        if (!isHidden) {
            taken.push_back(*frame);
        }
        auto place = *frame;
        place.origin.x += corner.x;
        place.origin.y += corner.y;
        if (item.identifier.starts_with(dockWindow)) {
            places.push_back(
                {.window = item.identifier.substr(std::string_view(dockWindow).size()), .frame = place}
            );
        } else if (item.identifier == dockDownloads) {
            // All of it makes room for one more, to both sides.
            auto next = place;
            (edge == DockEdge::Bottom ? next.origin.x : next.origin.y) -= frame->size.width / 2;
            places.push_back({.frame = next});
            isNextKnown = true;
        } else if (!item.isFixed || !isNextKnown) {
            // Its windows may have another name than its entry.
            std::set<std::string> names{item.identifier.substr(0, item.identifier.rfind(".desktop"))};
            const auto found = std::ranges::find(content_.applications, item.identifier, &Application::id);
            if (found != content_.applications.end() && !found->windowClass.empty()) {
                names.insert(found->windowClass);
            }
            for (const OpenWindow &window : windowsOf(item.identifier)) {
                names.insert(window.application);
            }
            for (const std::string &name : names) {
                places.push_back({.application = name, .frame = place});
            }
        }
    }
    if (taken != taken_) {
        taken_ = taken;
        actions_.take(taken_);
    }
    const auto isSame = [](const DockPlace &one, const DockPlace &other) {
        return one.application == other.application && one.window == other.window && one.frame == other.frame;
    };
    if (!std::ranges::equal(places, places_, isSame)) {
        places_ = std::move(places);
        actions_.place(places_);
    }
    const double into = edge == DockEdge::Bottom ? size.height - glass.origin.y
                        : edge == DockEdge::Left ? glass.origin.x + glass.size.width
                                                 : size.width - glass.origin.x;
    const double seen = into + (edge == DockEdge::Bottom ? namesHeight : namesWidth);
    if (isHidden && live_) {
        // Nothing is drawn for a Dock that is not there.
        std::exchange(live_, nullptr)->removeFromSuperview();
        liveLength_ = 0;
    } else if (!isHidden && !isTall_ && (!live_ || seen > liveLength_ || seen < liveLength_ / 2)) {
        seeBehind(seen);
    }
    const int reserved = settings_.hides         ? 0
                         : isHidden || !isReady_ ? reserved_
                                                 : static_cast<int>(std::ceil(into));
    if (reserved >= 0 && std::exchange(reserved_, reserved) != reserved) {
        actions_.reserve(reserved_);
    }
}

void DockController::after(double seconds, std::function<void()> work) {
    if (seconds <= 0) {
        performOnMainThread([weak = weak_from_this(), work = std::move(work)] {
            if (weak.lock()) {
                work();
            }
        });
        return;
    }
    if (const auto window = view()->window()) {
        window->eventDispatcher()->addTimer(
            Timer::create(seconds, false, [weak = weak_from_this(), work = std::move(work)](Timer &) {
                if (weak.lock()) {
                    work();
                }
            })
        );
    }
}

} // namespace dewmorph
