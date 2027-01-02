//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Bar/BarController.h"
#include "Bar/VolumeView.h"
#include "Bluetooth/DevicePicture.h"
#include "Appearance/Accent.h"
#include "Audio/AudioService.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace dewmorph {
namespace {

constexpr double tallestScreen = 10000;
constexpr const char *thumbnailGroup = "Thumbnail";
constexpr const char *volumeGroup = "Volume";
// Of the volume and of the light, as on a Mac.
constexpr double steps = 16;
// The compositor has a frame without what is gone from the panel by then.
constexpr double laterDelay = 0.1;
constexpr const char *stripGroup = "Header";
// Of a Mac's, which are the same over any wallpaper.
const morphglass::Color headerLight(218.0F / 255, 218.0F / 255, 218.0F / 255);
const morphglass::Color headerDark(32.0F / 255, 32.0F / 255, 32.0F / 255);
constexpr double headerDuration = 0.3;
// After the pointer leaves it, which may be coming back.
constexpr double headerDelay = 0.4;

// What the island says of what is dragged.
const char *offerFor(const std::vector<ShelfItem> &items) {
    if (items.empty()) {
        return tr("Add to the Island");
    }
    const bool isOne = items.size() == 1;
    if (std::ranges::all_of(items, &ShelfItem::isPicture)) {
        return isOne ? tr("Add Photo") : tr("Add Photos");
    }
    const ShelfItem &first = items.front();
    return !isOne                                            ? tr("Add Files")
           : first.uri.empty()                               ? tr("Add Text")
           : first.file().empty()                            ? tr("Add Link")
           : std::string_view(first.symbol) == "folder.fill" ? tr("Add Folder")
                                                             : tr("Add File");
}

} // namespace

void BarController::viewDidLoad() {
    ViewController::viewDidLoad();
    banners_ =
        BannersView::create(statusActions_.notifications, room_.behind, height, [this] { tellMoved(); });
    view()->addSubview(banners_);
    island_ = IslandView::create(
        [this] { layoutIsland(); },
        setVolume_,
        statusActions_.setBrightness,
        media_,
        {.ring = statusActions_.ring,
         .stopRecording = [this] { statusActions_.capture.stop(); },
         .summoned =
             [this](bool isSummoned) {
                 // What was opened over it meanwhile has them.
                 if (isSummoned || !(hasMenu_ || overlay_ || capture_)) {
                     room_.capture(isSummoned);
                 }
                 updateHeight();
             },
         .search = [this] { hear("island"); },
         .openDrive = statusActions_.openDrive,
         .ejectDrive = statusActions_.ejectDrive,
         .drag = [this](const ShelfItem &item) { drag(item); },
         .look =
             [this](const ShelfItem &item) {
                 if (!item.uri.empty()) {
                     statusActions_.openUri(item.uri);
                 } else if (const auto copied = clippingOf("text/plain;charset=utf-8", item.text)) {
                     statusActions_.copy(*copied);
                     island_->showNotice("doc.on.clipboard.fill", tr("Copied"));
                 }
             },
         .answer =
             [this](const IncomingCall &call, bool isTaken) {
                 const auto &actions = statusActions_.notifications;
                 const std::string &action = isTaken ? call.accept : call.decline;
                 if (!action.empty()) {
                     actions.invoke(call.notification, action);
                 } else if (isTaken) {
                     actions.open(
                         {.id = call.notification, .entry = call.entry, .processes = call.processes}
                     );
                 } else {
                     actions.remove(call.notification);
                 }
             },
         .showCall = statusActions_.showCall,
         .setMuted = statusActions_.setMuted}
    );
    view()->addSubview(island_->bubble());
    view()->addSubview(island_);
    const auto outside = std::make_shared<morphglass::TapGestureRecognizer>();
    outside->setShouldReceive([this](const morphglass::PointerEvent &event) {
        const auto &[origin, size] = islandFrame_;
        const double x = event.location.x - origin.x;
        const double y = event.location.y - origin.y;
        return island_->isSummoned() && (x < 0 || y < 0 || x > size.width || y > size.height);
    });
    outside->addTarget(
        std::static_pointer_cast<BarController>(shared_from_this()), &BarController::pressOutside
    );
    view()->addGestureRecognizer(outside);
    const auto hovering = std::make_shared<morphglass::HoverGestureRecognizer>();
    hovering->addTarget(std::static_pointer_cast<BarController>(shared_from_this()), &BarController::hover);
    view()->addGestureRecognizer(hovering);
    // A menu asks for the picture before it opens, and the panel is tall until it is gone.
    StatusBar::Room room = room_;
    room.behind = [this](lightmorph::Rect part) {
        const auto picture = banners_->cleared(room_.behind(part), part.origin);
        banners_->setHeld(true);
        return picture;
    };
    room.grow = [this](bool isTall) {
        hasMenu_ = isTall;
        updateHeight();
        if (!isTall) {
            banners_->setHeld(false);
            if (const auto wanted = std::exchange(afterMenu_, nullptr)) {
                wanted();
            }
        }
    };
    room.seen = [this] { banners_->skip(); };
    statusActions_.setDoNotDisturb = [this, keep = statusActions_.setDoNotDisturb](Quiet quiet) {
        setDoNotDisturb(quiet);
        keep(quiet);
    };
    statusActions_.takeScreenshot = [this] { hear("screenshot"); };
    statusActions_.showApplications = [this] { hear("applications"); };
    statusActions_.showWallpapers = [this] { hear("wallpapers"); };
    statusActions_.askToLeave = [this](SessionAction action) { askToLeave(action); };
    statusActions_.hear = [this](const std::string &word) { hear(word); };
    status_ = StatusBar::create(
        statusActions_, std::move(room), std::static_pointer_cast<ViewController>(shared_from_this())
    );
    view()->addSubview(status_);
    // The popovers have their own.
    const auto addKey = [this](morphglass::Key key, std::function<void()> handler) {
        addKeyCommand({.key = key, .modifiers = 0, .handler = std::move(handler)});
    };
    addKey(morphglass::Key::Escape, [this] {
        if (capture_ && !capture_->isWaiting()) {
            capture_->cancel();
        } else if (overlay_ && overlay_->isIn()) {
            overlay_->cancel();
        } else if (island_->isSummoned()) {
            island_->setSummoned(false);
        } else if (!status_->notificationCenter() || !status_->notificationCenter()->endEditing()) {
            status_->open({});
        }
    });
    addKey(morphglass::Key::Return, [this] {
        if (capture_) {
            capture_->take();
        } else if (authorization_ && leaving_) {
            leave();
        }
    });
    addKey(morphglass::Key::Space, [this] {
        if (capture_) {
            capture_->changeCross();
        }
    });
}

std::vector<morphglass::KeyCommand> BarController::keyCommands() const {
    auto commands = ViewController::keyCommands();
    // The notifications are here, and the menus have their own.
    if (status_ && status_->notificationCenter()) {
        std::ranges::move(status_->menuKeys(), std::back_inserter(commands));
    }
    return commands;
}

void BarController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    layoutIsland();
    // It does not grow with the panel.
    banners_->setFrame({0, 0, view()->bounds().size.width, panelHeight});
    const lightmorph::Rect header{0, isHeaderShown_ ? 0.0 : -height, view()->bounds().size.width, height};
    status_->setFrame(header);
    if (strip_) {
        strip_->setFrame(header);
    }
    if (const auto &center = status_->notificationCenter()) {
        center->setFrame(view()->bounds());
    }
    // It waits for the panel to reach its corner.
    if (thumbnail_ && !isThumbnailLeaving_ && view()->bounds().size.height > panelHeight) {
        thumbnail_->enter(view()->bounds().size);
        tellMoved();
    }
    if (volume_ && !volume_->isLeaving() && view()->bounds().size.height > panelHeight) {
        volume_->enter(view()->bounds().size);
        tellMoved();
    }
    if (capture_ && view()->bounds().size.height > panelHeight) {
        capture_->enter(view()->bounds().size);
    }
    if (overlay_ && view()->bounds().size.height > panelHeight) {
        overlay_->enter(view()->bounds().size);
    }
}

void BarController::pressOutside() {
    island_->setSummoned(false);
}

void BarController::updateHeight() {
    updateHeader();
    room_.grow(hasMenu_ || volume_ || thumbnail_ || capture_ || overlay_ || island_->isSummoned());
}

void BarController::setHidesHeader(bool hides) {
    if (std::exchange(hidesHeader_, hides) != hides) {
        updateHeader();
        room_.edge(hides ? 0 : height, isHeaderShown_ ? height : 1);
    }
}

void BarController::setHeaderBackground(bool isShown) {
    if (std::exchange(hasHeaderBackground_, isShown) == isShown) {
        return;
    }
    // The other one takes its place.
    if (strip_) {
        strip_->removeFromSuperview();
        strip_.reset();
    }
    if (stripDesktop_) {
        stripDesktop_->removeFromSuperview();
        stripDesktop_.reset();
    }
    updateHeader();
}

void BarController::setOverLight(bool isLight) {
    isOverLight_ = isLight;
    updateHeader();
}

void BarController::hover(morphglass::HoverGestureRecognizer &recognizer) {
    using morphglass::GestureState;
    const auto state = recognizer.state();
    const auto place = recognizer.locationInView(view());
    const bool isIn =
        state != GestureState::Ended && state != GestureState::Cancelled && place && place->y < height;
    if (isIn == isHeaderInUse_) {
        if (isIn && headerTimer_) {
            headerTimer_->invalidate();
            headerTimer_.reset();
        }
        return;
    }
    if (isIn || !hidesHeader_) {
        isHeaderInUse_ = isIn;
        updateHeader();
    } else if (!headerTimer_) {
        headerTimer_ = morphglass::Timer::create(headerDelay, false, [this](auto &) {
            headerTimer_.reset();
            isHeaderInUse_ = false;
            updateHeader();
        });
        view()->window()->eventDispatcher()->addTimer(headerTimer_);
    }
}

void BarController::updateHeader() {
    const bool isShown = !hidesHeader_ || isHeaderInUse_ || hasMenu_ || wallpapers_;
    // The desktop is behind it, and no window, while there is one to choose.
    const bool hasStrip = isShown && (hidesHeader_ || hasHeaderBackground_) && !wallpapers_;
    // What it has over a window is dark.
    status_->setOverLight(
        hasHeaderBackground_ && !wallpapers_ ? isDark_ == false
                                             : isOverLight_ && (!hidesHeader_ || wallpapers_)
    );
    if (hasStrip && !strip_) {
        showStrip();
    }
    if (isShown == isHeaderShown_ && hasStrip == (strip_ != nullptr)) {
        return;
    }
    isHeaderShown_ = isShown;
    room_.edge(hidesHeader_ ? 0 : height, isShown ? height : 1);
    animateCards(
        *view(),
        [this, hasStrip] {
            view()->setNeedsLayout();
            view()->layoutIfNeeded();
            if (strip_ && !hasStrip) {
                strip_->setAlpha(0);
            }
        },
        [this] {
            if (strip_ && (!isHeaderShown_ || !(hidesHeader_ || hasHeaderBackground_) || wallpapers_)) {
                strip_->removeFromSuperview();
                strip_.reset();
                if (stripDesktop_) {
                    stripDesktop_->removeFromSuperview();
                    stripDesktop_.reset();
                }
            }
        },
        headerDuration
    );
}

void BarController::showStrip() {
    using namespace morphglass;
    if (hasHeaderBackground_) {
        strip_ = std::make_shared<View>();
        strip_->setUserInteractionEnabled(false);
        strip_->setBackgroundColor(Color::dynamic([](const TraitCollection &traits) {
            return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? headerDark : headerLight;
        }));
        strip_->setFrame({0, isHeaderShown_ ? 0.0 : -height, view()->bounds().size.width, height});
        view()->insertSubview(strip_, 0);
        return;
    }
    // Its icons are white then, whatever the wallpaper is.
    const auto effect = BlurEffect::effectWithStyle(BlurEffectStyle::SystemThinMaterialDark);
    if (const auto picture = room_.behind({0, 0, view()->bounds().size.width, height})) {
        stripDesktop_ = makeBackdrop(stripGroup, picture);
        view()->insertSubview(stripDesktop_, 0);
        strip_ = std::make_shared<VisualEffectView>(effect, stripGroup);
    } else {
        strip_ = std::make_shared<VisualEffectView>(effect);
    }
    strip_->setUserInteractionEnabled(false);
    strip_->setFrame({0, -height, view()->bounds().size.width, height});
    view()->insertSubview(strip_, stripDesktop_ ? 1 : 0);
}

void BarController::performLater(std::function<void()> work) {
    laterTimer_ = morphglass::Timer::create(laterDelay, false, [this, work = std::move(work)](auto &) {
        // It goes with its timer.
        const auto now = work;
        laterTimer_.reset();
        now();
    });
    view()->window()->eventDispatcher()->addTimer(laterTimer_);
}

bool BarController::adjust(const std::string &word) {
    const auto stepped = [&](double level) {
        return std::clamp((std::round(level * steps) + (word.ends_with("-up") ? 1 : -1)) / steps, 0.0, 1.0);
    };
    const AudioState &audio = status_->audio();
    if (word == "volume-up" || word == "volume-down") {
        if (audio.output) {
            // From where it was before it was muted.
            setVolume_(audio.output->nodes, stepped(audio.output->volume));
            if (!status_->showsVolume()) {
                showVolume();
            }
        }
    } else if (word == "mute" || word == "mute-microphone") {
        if (const auto &stream = word == "mute" ? audio.output : audio.input) {
            statusActions_.setMuted(stream->nodes, !stream->muted);
        }
    } else if (word == "brightness-up" || word == "brightness-down") {
        if (const auto level = status_->brightness()) {
            statusActions_.setBrightness(stepped(*level));
            if (!status_->controls()) {
                island_->showLight(stepped(*level));
            }
        }
    } else if (word == "play" || word == "next" || word == "previous") {
        if (const auto &song = status_->media()) {
            word == "play" ? media_.setPlaying(song->player, !song->playing)
                           : media_.skip(song->player, word == "next");
        }
    } else {
        return false;
    }
    return true;
}

void BarController::hear(const std::string &word) {
    if (adjust(word)) {
        return;
    }
    if (word == "lock") {
        statusActions_.session(SessionAction::Lock);
        return;
    }
    // Nothing else until it is answered.
    if (request_) {
        return;
    }
    if (word != "timer" && word != "disk" && word != "shelf") {
        island_->setSummoned(false);
    }
    if (word == "restart" || word == "log-out") {
        askToLeave(word == "restart" ? SessionAction::Restart : SessionAction::LogOut);
        return;
    }
    // With a part of them after it, if any.
    constexpr std::string_view settings = "settings";
    if (word == settings || word.starts_with("settings ") || word == "activity") {
        closeOverlay(true);
        word == "activity" ? statusActions_.openActivity()
                           : statusActions_.openSettings(word.substr(std::min(word.size(), settings.size() + 1)));
        return;
    }
    if (word == "wallpapers" || word == "clipboard" || word == "keys" || word == "applications" ||
        word == "search" || word == "island") {
        const auto open = [this, word] {
            word == "wallpapers"  ? openWallpapers()
            : word == "clipboard" ? openClipboard()
            : word == "keys"      ? openKeys()
            : word == "applications" && usesLaunchpad_
                ? openLaunchpad()
                                  : openLauncher(word == "applications", word == "island");
        };
        const bool isThere = word == "wallpapers"
                                 ? wallpapers_ != nullptr
                             : launchpad_ ? word == "applications"
                                 : launcher_ && launcher_->showsClipboard() == (word == "clipboard") &&
                                       launcher_->showsKeys() == (word == "keys");
        if (overlay_ && isThere) {
            closeOverlay(true);
        } else if (overlay_) {
            // Not in the picture for the glass.
            closeOverlay(false);
            performLater(open);
        } else if (hasMenu_) {
            afterMenu_ = [this, open] { performLater(open); };
            status_->open({});
        } else if (!capture_ && !laterTimer_) {
            open();
        }
        return;
    }
    if (word == "menu" || word == "notifications" || word == "controls" || word == "edit-controls" ||
        word == "timer" || word == "disk" || word == "shelf") {
        const auto toggle = [this, word] {
            if (word == "timer" || word == "disk" || word == "shelf") {
                const auto summon = [this, word] {
                    const auto drives = island_->drives();
                    if (word == "disk" && drives.empty()) {
                        island_->showNotice("internaldrive", tr("No Disks"));
                        return;
                    }
                    if (word == "shelf" && island_->shelved().empty()) {
                        island_->showNotice("tray", tr("The Shelf Is Empty"));
                        return;
                    }
                    island_->setSummoned(
                        !island_->isSummoned(),
                        word == "disk"    ? drives.front()
                        : word == "shelf" ? island_->shelf()
                                          : nullptr
                    );
                };
                if (hasMenu_) {
                    afterMenu_ = summon;
                    status_->open({});
                } else {
                    summon();
                }
                return;
            }
            if (word == "edit-controls") {
                status_->editControls();
                return;
            }
            const auto menu = word == "controls" ? StatusBar::Menu::ControlCenter
                              : word == "menu"   ? StatusBar::Menu::System
                                                 : StatusBar::Menu::Clock;
            status_->open(status_->openMenu() == menu ? std::nullopt : std::optional(menu));
        };
        if (overlay_) {
            closeOverlay(false);
            performLater(toggle);
        } else if (!capture_ && !laterTimer_) {
            toggle();
        }
        return;
    }
    using Kind = CaptureView::Kind;
    const auto kind = word == "screenshot"        ? std::optional(Kind::Bar)
                      : word == "screenshot-part" ? std::optional(Kind::Cross)
                                                  : std::nullopt;
    // A key that repeats asks for it again before it is there.
    if (capture_ || laterTimer_ || !(kind || word == "screenshot-screen")) {
        return;
    }
    if (!kind) {
        // With the menu that is open, as on a Mac.
        take({}, false);
    } else if (hasMenu_) {
        afterMenu_ = [this, kind] { openCapture(*kind); };
        status_->open({});
    } else {
        closeOverlay(false);
        openCapture(*kind);
    }
}

void BarController::setApplications(std::vector<Application> applications) {
    applications_ = std::move(applications);
    if (launcher_ && !launcher_->showsClipboard() && !launcher_->showsKeys()) {
        launcher_->setApplications(applications_, recent_);
    }
    if (launchpad_) {
        launchpad_->setApplications(applications_);
    }
}

std::shared_ptr<const morphglass::Image>
BarController::pictureForOverlay(const StatusBar::Room::Picture &picture) {
    // With what the notifications hide, as for a menu.
    const lightmorph::Rect whole{0, 0, view()->bounds().size.width, tallestScreen};
    const auto taken = banners_->cleared(picture(whole), whole.origin);
    banners_->setHeld(true);
    return taken;
}

void BarController::openWallpapers() {
    const auto &actions = statusActions_.wallpapers;
    WallpaperPicker::Handlers handlers;
    handlers.prepare = actions.prepare;
    handlers.load = actions.load;
    handlers.show = actions.show;
    handlers.close = [this] { closeOverlay(true); };
    handlers.showHeader = [this](bool isShown) {
        for (const auto &each : header()) {
            each->setAlpha(isShown ? 1 : 0);
        }
    };
    wallpapers_ = WallpaperPicker::create(pictureForOverlay(room_.picture), std::move(handlers));
    actions.find([picker = std::weak_ptr(wallpapers_)](auto all, const auto &current) {
        if (const auto shown = picker.lock()) {
            shown->setWallpapers(std::move(all), current);
        }
    });
    openOverlay(wallpapers_);
    // It has the header over it, as the desktop, which is not for use meanwhile.
    const auto all = view()->subviews();
    view()->insertSubview(
        wallpapers_, static_cast<size_t>(std::ranges::find(all, banners_) - all.begin()) + 1
    );
    for (const auto &each : header()) {
        each->setUserInteractionEnabled(false);
    }
}

std::array<std::shared_ptr<morphglass::View>, 2> BarController::header() const {
    return {status_, island_};
}

void BarController::openApplication(const std::string &id) {
    std::erase(recent_, id);
    recent_.insert(recent_.begin(), id);
    recent_.resize(std::min(recent_.size(), LauncherView::columns));
    statusActions_.keepRecent(recent_);
    // The windows have the keyboard again first, for the new one to take it.
    closeOverlay(true);
    statusActions_.openApplication(id);
}

void BarController::openLaunchpad() {
    launchpad_ = LaunchpadView::create(
        pictureForOverlay(room_.behind),
        view(),
        {.open = [this](const std::string &id) { openApplication(id); },
         .close = [this] { closeOverlay(true); },
         .veilDock = statusActions_.veilDock,
         .dock = dock_}
    );
    launchpad_->setApplications(applications_);
    openOverlay(launchpad_);
}

void BarController::openLauncher(bool browses, bool isOfIsland) {
    std::function<lightmorph::Rect()> pill;
    if (isOfIsland) {
        isIslandInUse_ = true;
        pill = [this] { return islandFrame_; };
        // They are under it, as with a picture.
        banners_->setHeld(true);
    }
    launcher_ = LauncherView::create(
        isOfIsland ? nullptr : pictureForOverlay(room_.behind),
        view(),
        {.open =
             [this](const std::string &id) { openApplication(id); },
         .close = [this] { closeOverlay(true); },
         .copy =
             [this](const std::string &result) {
                 closeOverlay(true);
                 if (auto copied = clippingOf("text/plain;charset=utf-8", result)) {
                     statusActions_.copy(*copied);
                     island_->showNotice("doc.on.clipboard.fill", tr("Copied"));
                     remember(clippings_, std::move(copied), std::chrono::system_clock::now());
                 }
             },
         .startTimer =
             [this](double seconds) {
                 island_->startTimer(seconds);
                 closeOverlay(true);
             },
         .pill = pill,
         .keepList =
             [this](bool isList) {
                 listsApplications_ = isList;
                 statusActions_.keepApplicationList(isList);
             }}
    );
    launcher_->setListsAll(listsApplications_);
    launcher_->setApplications(applications_, recent_);
    if (browses) {
        launcher_->browse();
    }
    openOverlay(launcher_);
}

void BarController::openClipboard() {
    launcher_ = LauncherView::create(
        pictureForOverlay(room_.behind),
        view(),
        {.open =
             [this](const std::string &id) {
                 const auto chosen = std::ranges::find(clippings_, id, [](const Clipping &each) {
                     return std::to_string(each.number);
                 });
                 closeOverlay(true);
                 // shortcut: it is pasted by hand, since no program tells whether it takes Ctrl+V or, as a
                 // terminal, Ctrl+Shift+V. Type it with a virtual keyboard if that is ever missed.
                 if (chosen != clippings_.end()) {
                     statusActions_.copy(*chosen);
                     island_->showNotice("doc.on.clipboard.fill", tr("Copied"));
                     remember(clippings_, *chosen, std::chrono::system_clock::now());
                 }
             },
         .close = [this] { closeOverlay(true); }}
    );
    launcher_->showClipboard();
    listClippings();
    openOverlay(launcher_);
}

void BarController::openKeys() {
    // There is nothing to do with one but to read it.
    const auto close = [this] { closeOverlay(true); };
    launcher_ = LauncherView::create(
        pictureForOverlay(room_.behind), view(), {.open = [close](const std::string &) { close(); }, .close = close}
    );
    launcher_->showKeys();
    std::vector<Application> rows;
    for (const KeyBinding &each : statusActions_.keys()) {
        rows.push_back({.id = std::to_string(rows.size()), .name = each.title, .words = each.keys});
    }
    launcher_->setApplications(std::move(rows), {});
    openOverlay(launcher_);
}

void BarController::setBattery(const BatteryState &state) {
    status_->setBattery(state);
    if (state.isPresent) {
        const bool wasPluggedIn = std::exchange(isPluggedIn_, state.isPluggedIn).value_or(true);
        if (state.isPluggedIn && !wasPluggedIn) {
            // Whether it charges is known a moment later.
            BatteryState shown = state;
            shown.isCharging = true;
            island_->showBattery(shown, tr("Plugged In"));
        }
    }
    if (!state.isPresent || state.isPluggedIn) {
        toldBattery_ = 1;
        return;
    }
    for (const double level : {0.05, 0.1, 0.2}) {
        if (state.level <= level && level < toldBattery_) {
            toldBattery_ = level;
            island_->showBattery(state, tr("Low Battery"));
            return;
        }
    }
}

void BarController::setBluetooth(const BluetoothState &state) {
    status_->setBluetooth(state);
    if (!state.isPresent) {
        connected_.reset();
        return;
    }
    std::vector<BluetoothDevice> now;
    std::ranges::copy_if(state.devices, std::back_inserter(now), &BluetoothDevice::isConnected);
    const auto before = std::exchange(connected_, now);
    std::erase_if(toldDevices_, [&](const auto &told) {
        return std::ranges::find(now, told.first, &BluetoothDevice::path) == now.end();
    });
    for (const BluetoothDevice &device : now) {
        const bool isNew =
            before && std::ranges::find(*before, device.path, &BluetoothDevice::path) == before->end();
        const int level = device.battery.value_or(100);
        bool isLow = false;
        int &told = toldDevices_.try_emplace(device.path, 100).first->second;
        if (level > 20) {
            told = 100;
        }
        for (const int each : {10, 20}) {
            if (level <= each && each < told) {
                told = each;
                isLow = true;
                break;
            }
        }
        // They say how much they have left a moment after they are connected.
        const News *shown = island_->news();
        const bool saysMore = shown && shown->subject == device.path && !shown->part && device.battery;
        if (!isNew && !isLow && !saysMore) {
            continue;
        }
        News news{
            .subject = device.path,
            .picture = devicePicture(device),
            .symbol = deviceSymbol(device.iconName),
            .line = isNew || saysMore ? tr("Connected") : tr("Low Battery"),
            .title = device.name
        };
        if (device.battery) {
            news.part = *device.battery / 100.0;
        }
        if (level <= 20) {
            news.color = morphglass::Color::systemRed();
        }
        island_->showNews(std::move(news));
    }
}

void BarController::setNotifications(const std::vector<Notification> &all) {
    status_->setNotifications(all);
    std::optional<IncomingCall> ringing;
    std::vector<Notification> others;
    std::set<uint32_t> calling;
    const uint64_t last = lastArrival_;
    for (const Notification &each : all) {
        lastArrival_ = std::max<uint64_t>(lastArrival_, each.arrival);
        const auto call = incomingCallOf(each);
        if (call && (calling_.contains(each.id) || (each.arrival > last && banners_->tells(each)))) {
            calling.insert(each.id);
            ringing = ringing ? ringing : call;
        } else {
            others.push_back(each);
        }
    }
    calling_ = std::move(calling);
    island_->setIncoming(std::move(ringing));
    banners_->setNotifications(std::move(others));
}

void BarController::addClipping(Clipping one) {
    one.number = ++lastClipping_;
    if (!one.icon) {
        one.icon = status_->application().icon;
    }
    remember(clippings_, std::move(one), std::chrono::system_clock::now());
    if (launcher_ && launcher_->showsClipboard()) {
        listClippings();
    }
}

void BarController::listClippings() {
    remember(clippings_, {}, std::chrono::system_clock::now());
    std::vector<Application> rows;
    for (const Clipping &each : clippings_) {
        auto icon = each.icon;
        if (icon) {
            // As large as those of the applications, or as it is when it is smaller.
            const auto size = icon->pixelSize();
            const double scale = std::max(size.width, size.height) / Application::iconSide;
            icon = morphglass::Image::fromSource(icon->source(), std::max(scale, 1.0));
        }
        rows.push_back(
            {.id = std::to_string(each.number), .name = each.title, .words = each.words, .icon = icon}
        );
    }
    launcher_->setApplications(std::move(rows), {});
}

void BarController::askToLeave(SessionAction action) {
    // What the system asks is first.
    if (!request_) {
        setAuthorization(leaveRequest(action));
        leaving_ = action;
    }
}

void BarController::leave() {
    const SessionAction action = *leaving_;
    setAuthorization({});
    statusActions_.session(action);
}

void BarController::setAuthorization(std::optional<AuthorizationRequest> request) {
    leaving_.reset();
    request_ = std::move(request);
    if (!request_) {
        if (authorization_) {
            authorization_->whenShown([this] {
                if (authorization_) {
                    closeOverlay(authorization_->isIn());
                }
            });
        }
        return;
    }
    const auto open = [this] { performLater([this] { openAuthorization(); }); };
    if (capture_) {
        closeCapture();
    }
    closeOverlay(false);
    if (hasMenu_) {
        afterMenu_ = open;
        status_->open({});
    } else {
        open();
    }
}

void BarController::openAuthorization() {
    if (!request_) {
        return;
    }
    AuthorizationView::Handlers handlers{
        .answer = [this, number = request_->number](
                      const std::string &password
                  ) { statusActions_.authorize(number, password); },
        .cancel = [this, number = request_->number] { statusActions_.refuseToAuthorize(number); }
    };
    if (leaving_) {
        handlers.answer = [this](const std::string &) { leave(); };
        handlers.cancel = [this] { setAuthorization({}); };
    }
    authorization_ = AuthorizationView::create(pictureForOverlay(room_.behind), view(), *request_, std::move(handlers));
    openOverlay(authorization_);
}

void BarController::openOverlay(std::shared_ptr<Overlay> overlay) {
    overlay_ = std::move(overlay);
    view()->addSubview(overlay_);
    room_.capture(true);
    updateHeight();
    view()->setNeedsLayout();
}

void BarController::closeOverlay(bool isSlow) {
    if (!overlay_ || (isSlow && !overlay_->isIn())) {
        return;
    }
    room_.capture(false);
    if (wallpapers_) {
        statusActions_.wallpapers.end();
    }
    const auto remove = [this, leaving = std::weak_ptr(overlay_)] {
        if (overlay_ && overlay_ == leaving.lock()) {
            overlay_->removeFromSuperview();
            overlay_.reset();
            launcher_.reset();
            launchpad_.reset();
            if (std::exchange(isIslandInUse_, false)) {
                animateCards(*view(), [this] { layoutIsland(); }, {}, headerDuration);
            }
            if (std::exchange(wallpapers_, nullptr)) {
                for (const auto &each : header()) {
                    each->setUserInteractionEnabled(true);
                    each->setAlpha(1);
                }
            }
            authorization_.reset();
            banners_->setHeld(false);
            updateHeight();
        }
    };
    if (isSlow) {
        overlay_->leave(remove);
    } else {
        remove();
    }
}

void BarController::openCapture(CaptureView::Kind kind) {
    removeThumbnail(false);
    performLater([this, kind] {
        const auto &actions = statusActions_.capture;
        const lightmorph::Rect whole{0, 0, view()->bounds().size.width, tallestScreen};
        const bool hasPointer = captureOptions_.freezes && captureOptions_.showsPointer;
        capture_ = CaptureView::create(
            kind,
            captureOptions_,
            actions,
            actions.record && !isRecording_,
            status_->audio().inputs,
            hasPointer ? actions.picture({}, true) : room_.picture(whole),
            // What is frozen is so in the glass too.
            captureOptions_.freezes ? nullptr : room_.behind(whole),
            std::static_pointer_cast<ViewController>(shared_from_this()),
            {.changed =
                 [this](const CaptureOptions &options) {
                     captureOptions_ = options;
                     statusActions_.capture.keep(options);
                 },
             .chooseFolder =
                 [this] {
                     closeCapture();
                     statusActions_.capture.chooseFolder([this](const std::filesystem::path &folder) {
                         if (!folder.empty()) {
                             captureOptions_.folder = folder;
                             captureOptions_.goesToClipboard = false;
                             statusActions_.capture.keep(captureOptions_);
                         }
                         hear("screenshot");
                     });
                 },
             .end =
                 [this](const std::optional<CaptureTarget> &target) {
                     const bool records = capture_->options().records;
                     closeCapture();
                     if (target) {
                         take(*target, records);
                     }
                 },
             .moved =
                 [this] {
                     // The rest of the screen is the user's again, for what is going to be taken.
                     if (!hasMenu_) {
                         room_.capture(false);
                     }
                     tellMoved();
                 }}
        );
        view()->addSubview(capture_);
        room_.capture(true);
        updateHeight();
        view()->setNeedsLayout();
    });
}

void BarController::setRecording(bool isRecording) {
    isRecording_ = isRecording;
    status_->setRecording(isRecording);
    island_->setRecording(isRecording);
}

void BarController::closeCapture() {
    // A menu that was opened while it waited has them.
    if (!hasMenu_) {
        room_.capture(false);
    }
    statusActions_.capture.point(Pointer::Arrow);
    capture_->removeFromSuperview();
    capture_.reset();
    updateHeight();
    tellMoved();
}

void BarController::take(const CaptureTarget &target, bool records) {
    removeThumbnail(false);
    performLater([this, target, records] {
        const auto &actions = statusActions_.capture;
        if (records) {
            setRecording(true);
            actions.record(target, captureOptions_, [this](const auto &file, const auto &thumbnail) {
                setRecording(false);
                if (thumbnail) {
                    island_->showRecorded(thumbnail);
                }
                showThumbnail(file, thumbnail);
            });
            return;
        }
        // shortcut: a window has what was over it when the screen stays; take each one then if it is missed.
        const auto picture = !target.screen ? actions.picture(target, captureOptions_.showsPointer)
                             : target.part.size.width > 0 ? flatten(target.screen, {.crop = target.part})
                                                          : target.screen;
        if (!picture) {
            std::fprintf(stderr, "Dewmorph: the compositor gives no picture of the screen\n");
            return;
        }
        const bool isWindow = target.mode == CaptureMode::Window;
        actions.save(
            {.picture = picture,
             .cornerRadius = isWindow ? std::optional(target.cornerRadius) : std::nullopt,
             .hasShadow = isWindow && target.hasShadow,
             .folder = captureOptions_.folder,
             .goesToClipboard = captureOptions_.goesToClipboard},
            [this](const auto &file, const auto &thumbnail) { showThumbnail(file, thumbnail); }
        );
    });
}

void BarController::setAudio(const AudioState &audio) {
    const auto before = status_->audio().output;
    status_->setAudio(audio);
    island_->setAudio(audio);
    const auto &now = audio.output;
    if (volume_ && now) {
        volume_->setStream(*now);
    }
    // Another output has a volume of its own, which nobody changed.
    const bool isChanged =
        before && now && before->nodes == now->nodes &&
        (before->muted != now->muted || std::abs(before->volume - now->volume) > 1e-3);
    if (isChanged && !status_->showsVolume()) {
        showVolume();
    }
}

void BarController::showVolume() {
    const auto &output = status_->audio().output;
    if (!output || capture_ || island_->showVolume()) {
        return;
    }
    if (!volume_) {
        const double width = 2 * VolumeView::size.width;
        if (const auto picture = room_.behind({0, 0, width, tallestScreen})) {
            volumeDesktop_ = makeBackdrop(volumeGroup, picture);
            view()->insertSubview(volumeDesktop_, 0);
        }
        volume_ = VolumeView::create(
            volumeDesktop_ ? std::optional<std::string>(volumeGroup) : std::nullopt,
            [this](double volume) {
                if (const auto &output = status_->audio().output) {
                    setVolume_(output->nodes, volume);
                }
            },
            [this] { removeVolume(); }
        );
        volume_->setStream(*output);
        view()->addSubview(volume_);
        updateHeight();
        view()->setNeedsLayout();
    } else if (volume_->isLeaving()) {
        volume_->enter(view()->bounds().size);
        tellMoved();
    } else {
        volume_->stay();
    }
}

void BarController::removeVolume() {
    volume_->leave([this, leaving = std::weak_ptr(volume_)] {
        if (!volume_ || volume_ != leaving.lock() || !volume_->isLeaving()) {
            return;
        }
        volume_->removeFromSuperview();
        volume_.reset();
        if (const auto desktop = std::exchange(volumeDesktop_, nullptr)) {
            desktop->removeFromSuperview();
        }
        updateHeight();
        tellMoved();
    });
    tellMoved();
}

// shortcut: a menu that opens while the thumbnail is there has it behind its glass, in that corner; clear it
// from the picture as the notifications are if one ever reaches there.
void BarController::showThumbnail(
    const std::filesystem::path &file, const std::shared_ptr<const morphglass::Image> &thumbnail
) {
    if (!thumbnail) {
        removeThumbnail(true);
        return;
    }
    removeThumbnail(false);
    if (!captureOptions_.showsThumbnail || capture_) {
        return;
    }
    const auto &actions = statusActions_.capture;
    const bool canDraw = file.extension() == ".png";
    std::vector<ThumbnailView::Tool> tools;
    // One that was only copied is nowhere.
    if (!file.empty()) {
        if (canDraw) {
            tools.push_back({"pencil", tr("Edit"), [edit = actions.edit, file] { edit(file); }});
        }
        tools.push_back({"folder", tr("Show in Folder"), [show = actions.showInFolder, file] {
                             show(file);
                         }});
        tools.push_back({"trash", tr("Delete"), [remove = actions.remove, file] { remove(file); }});
    }
    if (const auto picture = room_.behind({0, 0, view()->bounds().size.width, tallestScreen})) {
        thumbnailDesktop_ = makeBackdrop(thumbnailGroup, picture);
        view()->insertSubview(thumbnailDesktop_, 0);
    }
    thumbnail_ = ThumbnailView::create(
        thumbnailDesktop_ ? std::optional<std::string>(thumbnailGroup) : std::nullopt,
        thumbnail,
        [this, file, canDraw] {
            if (canDraw) {
                statusActions_.capture.edit(file);
            } else if (!file.empty()) {
                statusActions_.capture.open(file);
            }
        },
        tools,
        [this] { removeThumbnail(true); },
        file.empty() ? nullptr : std::function<void()>([this, file, thumbnail] {
            auto item = ShelfItem::ofFile(file);
            item.picture = thumbnail;
            drag(item);
        })
    );
    view()->addSubview(thumbnail_);
    updateHeight();
    view()->setNeedsLayout();
}

void BarController::drag(const ShelfItem &item) {
    dragged_ = item;
    isKept_ = false;
    const bool isFromShelf =
        std::ranges::any_of(island_->shelved(), [&](const ShelfItem &each) { return each.isSame(item); });
    const auto ended = [this, item, isFromShelf](bool isTaken) {
        dragged_.reset();
        island_->setOffer("");
        if (!isTaken) {
            return;
        }
        if (!isFromShelf) {
            removeThumbnail(true);
        } else if (!isKept_) {
            island_->unshelve(item);
        }
    };
    if (!statusActions_.drag(item, ended)) {
        dragged_.reset();
    } else if (isFromShelf) {
        island_->setSummoned(false);
    } else {
        island_->setOffer(offerFor({item}));
    }
}

void BarController::setDragged(std::optional<lightmorph::Point> place, const std::vector<ShelfItem> &items) {
    const auto &[origin, size] = islandFrame_;
    const bool isInIsland = place && place->x >= origin.x && place->y >= origin.y &&
                            place->x < origin.x + size.width && place->y < origin.y + size.height;
    isOverIsland_ = place && (place->y < height || isInIsland) && !hasMenu_ && !overlay_ && !capture_;
    // One that is dragged from here is offered all the time, but for one that is already in the shelf.
    if (!dragged_) {
        island_->setOffer(isOverIsland_ ? offerFor(items) : "");
    }
}

void BarController::drop(const std::vector<ShelfItem> &items) {
    if (!std::exchange(isOverIsland_, false)) {
        // From the thumbnail to itself, or from the shelf to nowhere.
        isKept_ = true;
        setDragged({}, {});
        return;
    }
    isKept_ = true;
    for (const ShelfItem &item : items) {
        statusActions_.load(item, [this](ShelfItem loaded) { island_->shelve(std::move(loaded)); });
    }
    setDragged({}, {});
}

void BarController::removeThumbnail(bool isSlow) {
    if (!thumbnail_) {
        return;
    }
    if (isSlow) {
        isThumbnailLeaving_ = true;
        thumbnail_->leave([this, leaving = std::weak_ptr(thumbnail_)] {
            if (thumbnail_ == leaving.lock()) {
                removeThumbnail(false);
            }
        });
        return;
    }
    isThumbnailLeaving_ = false;
    thumbnail_->removeFromSuperview();
    thumbnail_.reset();
    if (const auto desktop = std::exchange(thumbnailDesktop_, nullptr)) {
        desktop->removeFromSuperview();
    }
    updateHeight();
    tellMoved();
}

void BarController::setAppearance(const Appearance &appearance) {
    // For what is made from now on, and for what has the color of its place.
    setAccent(appearance.accent);
    view()->setTintColor(accentColor());
    status_->setAppearance(appearance);
    isDark_ = appearance.isDark;
    updateHeader();
}

void BarController::setDoNotDisturb(const Quiet &quiet) {
    banners_->setQuiet(quiet.has_value());
    status_->setDoNotDisturb(quiet);
    const bool isQuiet = quiet.has_value();
    if (std::exchange(isQuiet_, isQuiet).value_or(isQuiet) != isQuiet) {
        island_->showNotice(
            "moon.fill",
            tr("Do Not Disturb"),
            isQuiet ? std::optional(morphglass::Color::systemIndigo()) : std::nullopt,
            isQuiet ? tr("On") : tr("Off")
        );
    }
}

void BarController::layoutIsland() {
    // It opens downward, from where it rests in the middle of the bar.
    static constexpr double top = 4;
    static_assert(top + IslandView::largestSize.height <= panelHeight);
    const lightmorph::Size size = island_->size();
    const lightmorph::Rect frame{
        (view()->bounds().size.width - size.width) / 2,
        // With the header, but for what it has to tell.
        isHeaderShown_ || isIslandInUse_ || island_->stage() != IslandView::Stage::Rest ? top
                                                                                        : -size.height - top,
        size.width,
        size.height
    };
    // It has a scale of its own under the pointer, which a frame would undo.
    island_->setBounds({0, 0, size.width, size.height});
    island_->setCenter({frame.origin.x + size.width / 2, frame.origin.y + size.height / 2});
    island_->bubble()->setFrame(island_->bubbleFrame(frame));
    islandFrame_ = frame;
    if (status_) {
        status_->setIsland(size.width / 2);
    }
    tellMoved();
}

void BarController::tellMoved() {
    const std::vector<lightmorph::Rect> taken{
        islandFrame_,
        banners_->takenRect(),
        thumbnail_ ? thumbnail_->takenRect() : lightmorph::Rect{},
        capture_ ? capture_->takenRect() : lightmorph::Rect{},
        island_->bubbleActivity() ? island_->bubbleFrame(islandFrame_) : lightmorph::Rect{},
        volume_ ? volume_->takenRect() : lightmorph::Rect{}
    };
    moved_(taken);
    if (!room_.fit) {
        return;
    }
    // Make room before the island or a banner opens. Their target frames shrink before the last
    // visible frame does, so keep the room through the closing animation.
    if (std::ranges::any_of(taken, [](const auto &rect) {
            return rect.origin.y + rect.size.height > restingHeight - 36;
        })) {
        if (shrinkTimer_) {
            std::exchange(shrinkTimer_, nullptr)->invalidate();
        }
        if (!std::exchange(usesPanelHeight_, true)) {
            room_.fit(panelHeight);
        }
    } else if (usesPanelHeight_ && !shrinkTimer_ && view()->window()) {
        shrinkTimer_ = morphglass::Timer::create(1, false, [weak = weak_from_this()](auto &) {
            if (const auto self = std::static_pointer_cast<BarController>(weak.lock())) {
                self->shrinkTimer_.reset();
                self->usesPanelHeight_ = false;
                self->room_.fit(restingHeight);
            }
        });
        view()->window()->eventDispatcher()->addTimer(shrinkTimer_);
    }
}

} // namespace dewmorph
