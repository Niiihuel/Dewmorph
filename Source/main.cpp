//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityWindow.h"
#include "Appearance/AppearanceService.h"
#include "Applications/ApplicationIcon.h"
#include "Applications/ApplicationService.h"
#include "Applications/PackageService.h"
#include "Audio/AudioService.h"
#include "Authorization/Pinentry.h"
#include "Bar/BarController.h"
#include "Battery/BatteryService.h"
#include "Audio/ReceiverService.h"
#include "Bluetooth/BluetoothMemory.h"
#include "Bluetooth/BluetoothService.h"
#include "Display/BrightnessService.h"
#include "Display/IdleWatch.h"
#include "Display/NightLight.h"
#include "Desktop/DesktopWindow.h"
#include "Dock/DockWindow.h"
#include "Drives/DriveService.h"
#include "Language/Language.h"
#include "Files/Folder.h"
#include "Images/ImageFile.h"
#include "Island/ShelfItem.h"
#include "Lock/FaceCheck.h"
#include "Lock/LockScreen.h"
#include "Media/MediaService.h"
#include "Media/MediaSound.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "MorphglassSDLHost.h"
#include "Network/NetworkService.h"
#include "Notifications/CenterWidgets.h"
#include "Notifications/NotificationService.h"
#include "Plugins/PluginService.h"
#include "Plugins/PluginWidgets.h"
#include "Privacy/CameraService.h"
#include "Screenshots/CaptureOptions.h"
#include "Screenshots/MarkupWindow.h"
#include "Screenshots/ScreenRecorder.h"
#include "Screenshots/ScreenshotService.h"
#include "Services/ActionService.h"
#include "Services/CapsLock.h"
#include "Services/Kept.h"
#include "Services/ServiceLoop.h"
#include "Services/SystemBus.h"
#include "Session/SessionService.h"
#include "Settings/SettingsWindow.h"
#include "Settings/ShellSettings.h"
#include "Tray/TrayService.h"
#include "Updates/UpdateService.h"
#include "Wallpaper/DesktopWallpaper.h"
#include "Windows/CompositorService.h"
#include "Windows/DragSource.h"
#include "Windows/LayerWindow.h"
#include "Windows/WindowSpace.h"
#include "Windows/PanelProgram.h"
#include "Windows/PointerImage.h"
#include "Windows/ScreenList.h"
#include "Windows/ScreenPicture.h"
#include "Welcome/WelcomeWindow.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <gio/gunixinputstream.h>
#include <map>
#include <optional>
#include <poll.h>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

namespace {

constexpr const char *lockWord = "lock";

// Without the user the screen dims, and then it is off. The computer is neither locked nor put to sleep,
// since something may be going on in it.
std::vector<std::chrono::seconds> idleTimes(int minutes) {
    return {std::chrono::minutes(minutes) - std::chrono::seconds(10), std::chrono::minutes(minutes)};
}

SDL_Rect pixels(const lightmorph::Rect &rect) {
    return {
        static_cast<int>(rect.origin.x),
        static_cast<int>(rect.origin.y),
        static_cast<int>(rect.size.width),
        static_cast<int>(rect.size.height)
    };
}

// Larger than any screen, for all of it.
// From where on black is seen better than white, as the kit takes it for its home indicator.
constexpr double lightWallpaper = 0.5;
// In place of its color, for who does not want the windows to have it.
const morphglass::Color noTint(0.25F, 0.25F, 0.25F);
constexpr SDL_Rect wholeScreen{0, 0, 1 << 16, 1 << 16};

dewmorph::PictureSubject subjectOf(const dewmorph::CaptureTarget &target, bool showsPointer) {
    return {
        .part = target.part.size.width > 0 ? pixels(target.part) : wholeScreen,
        .window = target.window,
        .showsPointer = showsPointer
    };
}

// The bell of the timer, once, or no longer.
void ring(bool isOn) {
    static GSubprocess *program = nullptr;
    if (program) {
        g_subprocess_force_exit(program);
        g_clear_object(&program);
    }
    if (isOn) {
        g_autoptr(GError) error = nullptr;
        program = g_subprocess_new(
            G_SUBPROCESS_FLAGS_STDERR_SILENCE,
            &error,
            "pw-play",
            "/usr/share/sounds/freedesktop/stereo/alarm-clock-elapsed.oga",
            nullptr
        );
        if (!program) {
            std::fprintf(stderr, "Dewmorph: the timer does not ring: %s\n", error->message);
        }
    }
}

// The first time that the user enters. Comes back once it covers the screen, for the desktop to be seen only
// when it is over.
void openWelcome() {
    constexpr int longest = 3000;
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocess) program =
        g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE, &error, "/proc/self/exe", "welcome", nullptr);
    if (!program) {
        std::fprintf(stderr, "Dewmorph: the welcome cannot be opened: %s\n", error->message);
        return;
    }
    pollfd told{
        g_unix_input_stream_get_fd(G_UNIX_INPUT_STREAM(g_subprocess_get_stdout_pipe(program))), POLLIN, 0
    };
    poll(&told, 1, longest);
}

// Of what is on the shelf of the island, for a screen of twice the points.
constexpr double shelfPictureSide = 64;

std::vector<dewmorph::ShelfItem> itemsOf(const dewmorph::DragSource::Content &content) {
    std::vector<dewmorph::ShelfItem> items;
    for (const std::string &uri : content.uris) {
        const auto file = dewmorph::ShelfItem{.uri = uri}.file();
        items.push_back(file.empty() ? dewmorph::ShelfItem::ofText(uri) : dewmorph::ShelfItem::ofFile(file));
    }
    if (!content.text.empty()) {
        items.push_back(dewmorph::ShelfItem::ofText(content.text));
    }
    return items;
}

// What a shell ends with to begin again at once, as to speak another language.
constexpr int againCode = 75;

// On one screen. What there is once in the desktop is of the main one: the notifications, the icons of the
// programs, the passwords, the lock and what is done when nobody is there.
int runShell(const std::string &screen, bool isMain) {
    using dewmorph::BarController;
    const std::string language = dewmorph::userLanguage();
    dewmorph::speak(language);
    if (isMain && !dewmorph::keptShellSettings().isWelcomed) {
        openWelcome();
    }
    const auto panel = dewmorph::LayerWindow::create(
        "dewmorph-bar",
        dewmorph::LayerWindow::Place::Panel,
        screen,
        BarController::restingHeight,
        BarController::height
    );
    if (!panel) {
        return 1;
    }
    decltype(morphglass::SDLHost::create({}, {})) host;
    std::unique_ptr<dewmorph::DragSource> dragging;
    std::unique_ptr<dewmorph::AudioService> audio;
    std::unique_ptr<dewmorph::MediaService> media;
    std::unique_ptr<dewmorph::CompositorService> compositor;
    std::unique_ptr<dewmorph::NightLight> nightLight;
    std::unique_ptr<dewmorph::CameraService> cameras;
    std::unique_ptr<dewmorph::ApplicationService> applications;
    std::unique_ptr<dewmorph::ClipboardService> clipboard;
    std::unique_ptr<dewmorph::AuthorizationService> authorization;
    dewmorph::ScreenshotService screenshots;
    std::unique_ptr<dewmorph::ScreenRecorder> recorder;
    dewmorph::WallpaperService wallpapers(screen);
    // One that moves does it while the desktop is in view.
    bool hasWindow = false;
    bool isLocked = false;
    std::weak_ptr<dewmorph::BarController> shell;
    std::unique_ptr<dewmorph::PluginService> plugins;
    dewmorph::PanelProgram desktop("desktop", screen, [&](const std::string &word) {
        if (word == "screenshot") {
            if (const auto now = shell.lock()) {
                now->hear(word);
            }
        } else if (const auto press = dewmorph::pressOf(word)) {
            if (plugins && !press->action.empty()) {
                plugins->sendAction(press->plugin, press->action, press->value);
            }
            if (const auto now = shell.lock(); now && !press->shellAction.empty()) {
                now->hear(press->shellAction);
            }
        } else if (word == "wallpaper" || word == "display" || word == "dock") {
            compositor->focus(dewmorph::settingsIdentifier);
            dewmorph::openOwnWindow("settings", word.c_str());
        }
    });
    const auto updateWallpaper = [&] {
        wallpapers.setPlaying(!hasWindow && !isLocked);
        desktop.say("covered", hasWindow ? "1" : "0");
    };
    dewmorph::SessionService session(
        {},
        [&](bool isNow) {
            isLocked = isNow;
            updateWallpaper();
        },
        isMain
    );
    std::shared_ptr<BarController> bar;
    dewmorph::ServiceLoop pictures;
    pictures.start([] { return true; }, [] {});
    // What was last read of it, or written to it.
    dewmorph::ShellSettings settings = dewmorph::keptShellSettings();
    // What the header wants to reserve and to take, without the space that is under it.
    auto windowSpace = dewmorph::userWindowSpace();
    std::pair<int, int> headerEdge{BarController::height, BarController::height};
    const auto reserveHeader = [&] {
        const auto [reserved, taken] = headerEdge;
        const int extra = dewmorph::extraUnderHeader(windowSpace, settings.spaceUnderHeader);
        // One that hides reserves nothing.
        panel->setEdge(reserved ? std::max(0, reserved + extra) : 0, taken);
    };
    reserveHeader();
    const auto keep = [&settings](const auto &change) {
        const auto before = settings;
        change(settings);
        dewmorph::keep(settings, before);
    };
    dewmorph::BluetoothMemory bluetoothMemory(settings.isBluetoothOff);
    const auto keepBluetooth = [&] {
        if (isMain) {
            keep([&](auto &now) { now.isBluetoothOff = bluetoothMemory.isOff(); });
        }
    };
    const auto tellCharges = [&] { desktop.say("charges", dewmorph::lineOf(bar->status()->charges())); };
    dewmorph::BatteryService battery([&, tellCharges](const auto &state) {
        bar->setBattery(state);
        tellCharges();
    });
    dewmorph::EnergyWatch energy(
        [&compositor](auto found) { compositor->findApplications(std::move(found)); },
        [&bar](auto applications) { bar->status()->setHungry(std::move(applications)); }
    );
    dewmorph::NetworkService network([&bar](const auto &state) { bar->status()->setNetwork(state); });
    dewmorph::BluetoothService bluetooth([&](const auto &state) {
        bar->setBluetooth(state);
        tellCharges();
        if (isMain &&
            bluetoothMemory.mustTurnOff(state.isPresent, state.isOn, std::chrono::steady_clock::now())) {
            bluetooth.setOn(false);
        }
        keepBluetooth();
    });
    dewmorph::ReceiverService receivers([&bar](const auto &all) { bar->status()->setReceivers(all); });
    dewmorph::BrightnessService brightness([&bar](const auto &level) {
        bar->status()->setBrightness(level);
    });
    dewmorph::DriveService drives({
        .changed = [&bar](const auto &all) { bar->island()->setDrives(all); },
        .opened = [&screenshots](const auto &folder) { screenshots.open(folder); },
        .ejected = [&bar](bool isSafe) { bar->island()->showEjected(isSafe); },
    });
    dewmorph::CapsLock capsLock([&bar](bool isOn) {
        bar->island()->showNotice(
            "textformat", isOn ? dewmorph::tr("Caps Lock On") : dewmorph::tr("Caps Lock Off")
        );
    });
    dewmorph::NotificationService notifications([&bar](const auto &all) { bar->setNotifications(all); });
    const auto openSettings = [&compositor](const std::string &part) {
        compositor->focus(dewmorph::settingsIdentifier);
        dewmorph::openOwnWindow("settings", part.empty() ? nullptr : part.c_str());
    };
    dewmorph::PanelProgram dock("dock", screen, [&bar, openSettings](const std::string &word) {
        word == "settings" ? openSettings("dock") : bar->hear(word);
    });
    // shortcut: one ink for all of the header, from the wallpaper that the shell draws and the screen as it
    // was then; ask the compositor for what is behind it when another program draws the desktop.
    const auto measure = [&](const std::filesystem::path &wallpaper) {
        SDL_Rect screen{};
        if (!SDL_GetDisplayBounds(SDL_GetDisplayForWindow(panel->window()), &screen)) {
            return;
        }
        pictures.perform(
            [&bar, wallpaper, width = screen.w, height = screen.h, tints = settings.tintsWindows] {
                const auto picture = wallpaper.empty() ? nullptr : dewmorph::loadImage(wallpaper);
                const bool isLight =
                    picture && dewmorph::lightnessAbove(
                                   *picture, {double(width), double(height)}, BarController::height
                               ) > lightWallpaper;
                if (picture) {
                    dewmorph::shareAverage(tints ? dewmorph::averageOf(*picture) : noTint);
                }
                dewmorph::performOnMainThread([&bar, isLight] { bar->setOverLight(isLight); });
            }
        );
    };
    if (isMain) {
        dewmorph::keepToolkitStyle();
    }
    std::filesystem::path measured;
    const auto shareLogin = [&] {
        if (isMain) {
            pictures.perform([own = settings.lockWallpaper] {
                dewmorph::shareWithLogin(dewmorph::lockedWallpaper(own));
            });
        }
    };
    dewmorph::AppearanceService appearance([&](const dewmorph::Appearance &now) {
        bar->setAppearance(now);
        wallpapers.follow(now.wallpaper);
        if (std::exchange(measured, now.wallpaper) != now.wallpaper) {
            measure(now.wallpaper);
            shareLogin();
        }
    });
    dewmorph::UpdateService updates(
        [&notifications, openSettings, isChecking = false](const dewmorph::UpdatesState &now) mutable {
            if (std::exchange(isChecking, now.isChecking) && !now.isChecking && !now.found.empty() &&
                now.problem.empty()) {
                const size_t count = now.found.size();
                notifications.post(
                    {.application = dewmorph::tr("Software Update"),
                     .entry = dewmorph::settingsIdentifier,
                     .title = count == 1 ? dewmorph::tr("1 Update Available")
                                         : std::to_string(count) + dewmorph::tr(" Updates Available"),
                     .text = dewmorph::tr("Press to see them and install them."),
                     .image = dewmorph::applicationIcon({dewmorph::settingsIdentifier})},
                    [openSettings] { openSettings("updates"); }
                );
            }
        },
        settings.checksUpdates
    );
    // The main one hears them all, for the screen in use.
    dewmorph::ActionService actions(
        [&](const std::string &word) {
            if (word == "plugins") {
                // Some were installed or removed in the settings.
                if (plugins) {
                    plugins->reload();
                }
                return;
            }
            if (!isMain || word == lockWord || !compositor) {
                bar->hear(word);
                return;
            }
            compositor->findScreen([&, word](const std::string &used) {
                if (used.empty() || used == screen) {
                    bar->hear(word);
                } else {
                    actions.tell(used, word, [&bar, word] { bar->hear(word); });
                }
            });
        },
        isMain ? "" : screen
    );
    dewmorph::TrayService tray([&bar](const auto &items) { bar->status()->setTray(items); });
    const auto setVolume = [&audio](const std::vector<uint32_t> &nodes, double volume) {
        audio->setVolume(nodes, volume);
    };
    // The waveform is of what the island shows, and of nothing else that sounds.
    std::string heardPlayer;
    std::optional<uint32_t> heardCall;
    std::vector<dewmorph::MediaItem> players;
    std::vector<dewmorph::AudioPlayback> playbacks;
    const auto listen = [&] {
        const auto item = std::ranges::find(players, heardPlayer, &dewmorph::MediaItem::player);
        if (audio) {
            audio->listen(
                heardCall               ? heardCall
                : item == players.end() ? std::nullopt
                                        : dewmorph::soundOf(*item, playbacks)
            );
        }
    };
    const dewmorph::MediaActions mediaActions{
        .setPlaying = [&media](const auto &player, bool playing) { media->setPlaying(player, playing); },
        .skip = [&media](const auto &player, bool forward) { media->skip(player, forward); },
        .seek = [&media](const auto &player, double time) { media->seek(player, time); },
        .setVolume = {},
        .listen =
            [&](const std::string &player) {
                heardPlayer = player;
                listen();
            },
        .hearCall =
            [&](std::optional<uint32_t> node) {
                heardCall = node;
                listen();
            },
        .levels = [&audio] { return audio ? audio->levels() : dewmorph::SoundLevels::Levels{}; }
    };
    dewmorph::CaptureActions captureActions{
        .findWindows =
            [&compositor, &panel](auto picture, const auto &found) {
                SDL_Rect screen{};
                SDL_GetDisplayBounds(SDL_GetDisplayForWindow(panel->window()), &screen);
                compositor->findWindows(
                    std::move(picture), [found, screen](std::vector<dewmorph::DesktopWindow> windows) {
                        for (auto &window : windows) {
                            window.frame.origin.x -= screen.x;
                            window.frame.origin.y -= screen.y;
                        }
                        found(std::move(windows));
                    }
                );
            },
        .point = dewmorph::showPointer,
        .keep = [keep](
                    const dewmorph::CaptureOptions &options
                ) { keep([&](auto &now) { now.capture = options; }); },
        .chooseFolder = [&screenshots](auto chosen) { screenshots.chooseFolder(std::move(chosen)); },
        .picture =
            [&panel](const dewmorph::CaptureTarget &target, bool showsPointer) {
                return dewmorph::pictureOf(
                    panel->window(), subjectOf(target, showsPointer), std::chrono::seconds(1)
                );
            },
        .save = [&screenshots](
                    auto screenshot, auto saved
                ) { screenshots.save(std::move(screenshot), std::move(saved)); },
        .record =
            [&panel, &recorder](const auto &target, const auto &options, auto ended) {
                recorder = std::make_unique<dewmorph::ScreenRecorder>(
                    panel->window(),
                    subjectOf(target, true),
                    options.folder,
                    options.microphone,
                    std::move(ended)
                );
            },
        .stop = [&recorder] { recorder->stop(); },
        .open = [&screenshots](const auto &file) { screenshots.open(file); },
        .edit = [&screenshots](const auto &file) { screenshots.edit(file); },
        .showInFolder = [&screenshots](const auto &file) { screenshots.showInFolder(file); },
        .remove = [&screenshots](const auto &file) { screenshots.remove(file); }
    };
    if (const auto compositorNow = dewmorph::currentCompositor();
        compositorNow != dewmorph::Compositor::Hyprland && compositorNow != dewmorph::Compositor::Niri) {
        captureActions.findWindows = nullptr;
    }
    if (!dewmorph::ScreenRecorder::isAvailable()) {
        captureActions.record = nullptr;
    }
    bar = std::make_shared<BarController>(
        setVolume,
        mediaActions,
        dewmorph::StatusActions{
            .setPowerMode = [&battery](const auto &mode) { battery.setMode(mode); },
            .setChargeLimited = [&battery](bool isLimited) { battery.setChargeLimited(isLimited); },
            .setWiFi = [&network](bool on) { network.setOn(on); },
            .scan = [&network] { network.scan(); },
            .join = [&network](const auto &name, const auto &password) { network.join(name, password); },
            .leave = [&network] { network.leave(); },
            .forget = [&network](const auto &name) { network.forget(name); },
            .setAddresses = [&network](const auto &wanted) { network.setAddresses(wanted); },
            .setBluetooth =
                [&](bool on) {
                    bluetoothMemory.choose(on);
                    keepBluetooth();
                    bluetooth.setOn(on);
                },
            .setConnected = [&bluetooth](
                                const auto &device, bool connected
                            ) { bluetooth.setConnected(device, connected); },
            .forgetDevice = [&bluetooth](const auto &device) { bluetooth.forget(device); },
            .watchEnergy = [&energy](bool on) { energy.setWatching(on); },
            .search = [&bluetooth](bool on) { bluetooth.search(on); },
            .session =
                [&](dewmorph::SessionAction action) {
                    using Action = dewmorph::SessionAction;
                    if (action == Action::Lock && !isMain) {
                        actions.tell("", lockWord, [] {});
                        return;
                    }
                    if (!(action == Action::Lock && compositor->lock()) &&
                        !(action == Action::Sleep && compositor->sleep()) &&
                        !(action == Action::LogOut && compositor->logOut())) {
                        session.perform(action);
                    }
                },
            .window = [&compositor](dewmorph::WindowAction action) { compositor->perform(action); },
            .goToWorkspace = [&compositor](const auto &id) { compositor->goToWorkspace(id); },
            .setBrightness = [&brightness](double level) { brightness.setLevel(level); },
            .setVolume = setVolume,
            .setOutput = [&audio](uint32_t node) { audio->setOutput(node); },
            .setMuted = [&audio](const auto &nodes, bool isMuted) { audio->setMuted(nodes, isMuted); },
            .media = mediaActions,
            .notifications =
                {.open =
                     [&notifications, &compositor](const dewmorph::Notification &one) {
                         notifications.invoke(one.id, dewmorph::NotificationService::defaultAction);
                         compositor->focus(one.entry, one.processes);
                     },
                 .invoke =
                     [&notifications](uint32_t id, const auto &action) { notifications.invoke(id, action); },
                 .remove = [&notifications](uint32_t id) { notifications.remove(id); },
                 .expire = [&notifications](uint32_t id) { notifications.expire(id); },
                 .removeAll = [&notifications] { notifications.removeAll(); }},
            .tray =
                {.open = [&tray](uint32_t item) { tray.activate(item); },
                 .show = [&tray](uint32_t item, int row) { tray.show(item, row); },
                 .choose = [&tray](uint32_t item, int row) { tray.choose(item, row); }},
            .plugins =
                {.click = [&plugins](const std::string &id) {
                     if (plugins) plugins->sendClick(id);
                 },
                 .invoke = [&plugins](const std::string &id, const std::string &action, const std::string &value) {
                     if (plugins) plugins->sendAction(id, action, value);
                 },
                 .setPopoverOpen = [&plugins](const std::string &id, bool isOpen) {
                     if (plugins) plugins->setPopoverOpen(id, isOpen);
                 },
                 .setEnabled = [keep](const std::string &id, bool isEnabled) {
                     keep([&](auto &now) { now.plugins[id] = isEnabled; });
                 }},
            .setDark = [&appearance](bool isDark) { appearance.setDark(isDark); },
            .setNightShift =
                [&, keep](bool on) {
                    if (nightLight) {
                        nightLight->setOn(on);
                        return;
                    }
                    // The main one sees it there.
                    keep([&](auto &now) { now.isNightShift = on; });
                    bar->status()->setNightShift(on);
                },
            .setDoNotDisturb =
                [keep](const dewmorph::Quiet &quiet) { keep([&](auto &now) { now.quiet = quiet; }); },
            .capture = std::move(captureActions),
            .placeControls = [keep](
                                 const dewmorph::ControlLayout &layout
                             ) { keep([&](auto &now) { now.layout = layout; }); },
            .arrangeCenter = [keep](
                                 const dewmorph::CenterLayout &layout
                             ) { keep([&](auto &now) { now.center = layout; }); },
            .openApplication = [&applications](const auto &id) { applications->open(id); },
            .keepRecent = [](const auto &ids) { dewmorph::keepRecent(ids); },
            .veilDock = [&dock](bool isThere) { dock.say("veil", isThere ? "1" : "0"); },
            .keepApplicationList =
                [keep](bool isList) { keep([&](auto &now) { now.listsApplications = isList; }); },
            .authorize = [&authorization](
                             uint32_t request, const auto &password
                         ) { authorization->answer(request, password); },
            .refuseToAuthorize = [&authorization](uint32_t request) { authorization->cancel(request); },
            .copy = [&clipboard](const auto &clipping) { clipboard->copy(clipping); },
            .keys = [] { return dewmorph::keyBindings(dewmorph::niriConfig()); },
            .openSettings = openSettings,
            .openActivity =
                [&compositor] {
                    compositor->focus(dewmorph::activityIdentifier);
                    dewmorph::openOwnWindow("activity");
                },
            .wallpapers =
                {.find = [&wallpapers](auto found) { wallpapers.find(std::move(found)); },
                 .prepare = [&wallpapers](const auto &file) { wallpapers.prepare(file); },
                 .load = [&wallpapers](
                             const auto &file, double side, auto loaded
                         ) { wallpapers.load(file, side, std::move(loaded)); },
                 .show = [&wallpapers](const auto &file) { wallpapers.show(file); },
                 .end = [&wallpapers] { wallpapers.end(); }},
            .ring = ring,
            .openDrive = [&drives](const auto &drive) { drives.show(drive); },
            .ejectDrive = [&drives](const auto &drive) { drives.eject(drive); },
            .drag =
                [&](const dewmorph::ShelfItem &item, auto ended) {
                    dewmorph::DragSource::Content content{.uris = {}, .text = item.text};
                    if (!item.uri.empty()) {
                        content.uris.push_back(item.uri);
                    }
                    const bool begins = dragging->begin(content, item.picture, std::move(ended));
                    if (begins) {
                        // The compositor has the pointer from now on, and SDL is not told when it is let go.
                        dewmorph::performOnMainThread([&] { host->windowScene()->cancelAllPointers(); });
                    }
                    return begins;
                },
            .load =
                [&pictures](dewmorph::ShelfItem item, auto loaded) {
                    pictures.perform([item = std::move(item), loaded = std::move(loaded)]() mutable {
                        if (item.isPicture() && !item.file().empty()) {
                            item.picture =
                                dewmorph::shrunk(dewmorph::loadImage(item.file()), shelfPictureSide);
                        }
                        dewmorph::performOnMainThread([item, loaded] { loaded(item); });
                    });
                },
            .openUri = [](const std::string &uri) { dewmorph::openFile(uri); },
            .showCall =
                [&compositor](const dewmorph::Call &call) {
                    compositor->findApplications([&compositor, call](const auto &windows) {
                        // By its process, or by the first of its names that has a window.
                        for (const uint32_t process : call.processes) {
                            if (const auto own = windows.find(process); own != windows.end()) {
                                compositor->focus(own->second);
                                return;
                            }
                        }
                        for (const std::string &name : call.names) {
                            for (const auto &[process, window] : windows) {
                                if (g_ascii_strcasecmp(window.c_str(), name.c_str()) == 0) {
                                    compositor->focus(window);
                                    return;
                                }
                            }
                        }
                    });
                }
        },
        [&panel](const std::vector<lightmorph::Rect> &taken) {
            std::vector<SDL_FRect> rects;
            for (const lightmorph::Rect &rect : taken) {
                rects.push_back(
                    {static_cast<float>(rect.origin.x),
                     static_cast<float>(rect.origin.y),
                     static_cast<float>(rect.size.width),
                     static_cast<float>(rect.size.height)}
                );
            }
            panel->setInputRects(std::move(rects));
        },
        dewmorph::StatusBar::Room{
            .capture = [&panel](bool capturing) { panel->setCapturing(capturing); },
            .grow = [&panel](bool tall) { panel->setTall(tall); },
            .edge =
                [&](int reserved, int taken) {
                    headerEdge = {reserved, taken};
                    reserveHeader();
                },
            .picture = [&panel](
                           lightmorph::Rect part
                       ) { return dewmorph::pictureOf(panel->window(), {.part = pixels(part)}); },
            .behind = [&panel](
                          lightmorph::Rect part
                      ) { return dewmorph::pictureBehind(panel->window(), pixels(part)); },
            .fit = [&panel](int depth) { panel->setRestingDepth(depth); }
        }
    );
    morphglass::SDLHost::Options options;
    options.window = panel->window();
    options.pipelines = morphglass::SDLHost::Pipelines::FirstFrame;
    shell = bar;
    host = morphglass::SDLHost::create(options, [&] { return bar; });
    if (!host) {
        return 1;
    }
    dragging = std::make_unique<dewmorph::DragSource>(
        panel->window(),
        dewmorph::DragSource::Watch{
            .moved =
                [&bar](const auto &place, const auto &content) { bar->setDragged(place, itemsOf(content)); },
            .dropped = [&bar](const auto &content) { bar->drop(itemsOf(content)); }
        }
    );
    audio = std::make_unique<dewmorph::AudioService>([&](const dewmorph::AudioState &state) {
        playbacks = state.playbacks;
        listen();
        bar->setAudio(state);
    });
    media = std::make_unique<dewmorph::MediaService>([&](const std::vector<dewmorph::MediaItem> &items) {
        players = items;
        bar->island()->setMedia(items, bar->status()->controls() != nullptr);
        bar->status()->setMedia(items);
    });
    compositor = std::make_unique<dewmorph::CompositorService>(
        [&](const auto &application, const auto &workspaces) {
            bar->status()->setApplication(application);
            bar->status()->setWorkspaces(workspaces);
            hasWindow = !application.name.empty();
            updateWallpaper();
        },
        [&](const std::string &word, const std::string &used) {
            // All of them hear it.
            if (word == lockWord || used.empty() ? isMain : used == screen) {
                bar->hear(word);
            }
        },
        screen
    );
    if (isMain) {
        nightLight = std::make_unique<dewmorph::NightLight>(
            [&bar, keep](const auto &isOn) {
                bar->status()->setNightShift(isOn);
                if (isOn) {
                    keep([&](auto &now) { now.isNightShift = *isOn; });
                }
            },
            settings.isNightShift,
            settings.nightShiftStrength / 100.0
        );
    } else {
        bar->status()->setNightShift(settings.isNightShift);
    }
    cameras = std::make_unique<dewmorph::CameraService>([&bar](const auto &programs) {
        bar->status()->setCameraPrograms(programs);
    });
    bar->setRecentApplications(dewmorph::keptRecent());
    applications = std::make_unique<dewmorph::ApplicationService>([&bar](const auto &all) {
        bar->setApplications(all);
    });
    if (isMain) {
        authorization =
            std::make_unique<dewmorph::AuthorizationService>(dewmorph::AuthorizationService::Handlers{
                .asked = [&bar](const auto &request) { bar->setAuthorization(request); },
                .refused =
                    [&bar](const std::string &message) {
                        if (bar->authorization()) {
                            bar->authorization()->refuse(message);
                        }
                    },
                .faced =
                    [&bar](bool isKnown) {
                        if (bar->authorization()) {
                            bar->authorization()->showFace(isKnown);
                        }
                    }
            });
    }
    clipboard =
        std::make_unique<dewmorph::ClipboardService>([&bar](const auto &one) { bar->addClipping(one); });
    bar->setDoNotDisturb(settings.quiet);
    bar->status()->setControlLayout(settings.layout);
    bar->status()->setCenterLayout(settings.center);
    bar->setCaptureOptions(settings.capture);
    bar->banners()->setSilent(settings.silent);
    bar->status()->setUpdates(settings.updates);
    bar->setHidesHeader(settings.hidesHeader);
    bar->setHeaderBackground(settings.hasHeaderBackground);
    bar->status()->setControlsBackground(settings.hasControlsBackground);
    bar->status()->setGlassWidgets(settings.hasGlassWidgets);
    const auto setLauncher = [&] {
        const auto &dock = settings.dock;
        const bool isThere = dock.isShown && !dock.hides;
        const double lap =
            isThere
                ? std::max(0, -dewmorph::extraBesideDock(windowSpace, dock.edge, settings.spaceBesideDock))
                : 0;
        bar->setLauncher(
            settings.usesLaunchpad,
            settings.listsApplications,
            {.left = dock.edge == morphglass::DockEdge::Left ? lap : 0,
             .bottom = dock.edge == morphglass::DockEdge::Bottom ? lap : 0,
             .right = dock.edge == morphglass::DockEdge::Right ? lap : 0}
        );
    };
    setLauncher();
    // How many times each one had changed its own settings, the last time that they were kept.
    std::map<std::string, uint32_t> pluginChanges;
    plugins = std::make_unique<dewmorph::PluginService>([&](const auto &items) {
        bar->status()->setWidgetPlugins(items);
        std::vector<dewmorph::PluginManifest> withWidgets;
        for (const dewmorph::PluginItem &item : items) {
            for (const auto &each : item.manifest.widgets) {
                if (const auto content = item.widgets.find(each.id); content != item.widgets.end()) {
                    desktop.say(dewmorph::PluginWidgets::kindOf(item.manifest, each), content->second);
                }
            }
            if (!item.manifest.widgets.empty()) {
                withWidgets.push_back(item.manifest);
            }
        }
        desktop.say("plugins", dewmorph::lineOfFolders(withWidgets));
        auto shown = items;
        std::erase_if(shown, [](const auto &item) { return !item.visible || item.segments.empty(); });
        bar->status()->setPlugins(std::move(shown));
        for (const dewmorph::PluginItem &item : items) {
            if (auto &known = pluginChanges[item.manifest.id]; known != item.changes) {
                known = item.changes;
                keep([&](auto &now) { now.pluginValues[item.manifest.id] = item.values; });
                plugins->setValues(settings.pluginValues);
            }
        }
    });
    plugins->setValues(settings.pluginValues);
    plugins->setEnabledOverrides(settings.plugins);
    // Dark at night, for who wants that. Who changes it by hand has it so until the next time.
    std::optional<bool> followedNight;
    const auto followNight = [&] {
        if (!isMain || !settings.isAutomatic) {
            followedNight.reset();
            return;
        }
        const std::time_t now = std::time(nullptr);
        const bool isNight = dewmorph::isNight(std::localtime(&now)->tm_hour);
        if (std::exchange(followedNight, isNight) != isNight) {
            appearance.setDark(isNight);
        }
    };
    // The same with the warm colors, at the hours of the user.
    std::optional<bool> followedHours;
    const auto followHours = [&] {
        if (!nightLight || !settings.isNightShiftScheduled) {
            followedHours.reset();
            return;
        }
        const std::time_t now = std::time(nullptr);
        const std::tm *time = std::localtime(&now);
        const bool isOn = dewmorph::isBetween(
            time->tm_hour * 60 + time->tm_min, settings.nightShiftStart, settings.nightShiftEnd
        );
        if (std::exchange(followedHours, isOn) != isOn) {
            nightLight->setOn(isOn);
        }
    };
    // What was chosen in the welcome.
    std::unique_ptr<dewmorph::PackageService> packages;
    const auto installWanted = [&] {
        if (!isMain || settings.wantedPackages.empty() || packages) {
            return;
        }
        std::vector<std::string> names;
        std::istringstream wanted(settings.wantedPackages);
        for (std::string name; std::getline(wanted, name, ':');) {
            names.push_back(name);
        }
        keep([](auto &now) { now.wantedPackages.clear(); });
        const std::string title = names.size() == 1
                                      ? dewmorph::tr("1 Application")
                                      : std::to_string(names.size()) + dewmorph::tr(" Applications");
        packages = std::make_unique<dewmorph::PackageService>(
            [&, title, isBegun = false](const dewmorph::PackagesState &now) mutable {
                if (!now.changing.empty()) {
                    isBegun = true;
                    bar->island()->setInstalling(
                        dewmorph::tr("Installing ") + title,
                        now.step.empty() ? dewmorph::tr("Waiting") : now.step,
                        now.progress
                    );
                } else if (std::exchange(isBegun, false)) {
                    bar->island()->setInstalling({});
                    if (now.wasRefused) {
                        // Who did not give the password knows it.
                    } else if (now.problem.empty()) {
                        notifications.post(
                            {.application = dewmorph::tr("Applications"),
                             .entry = dewmorph::settingsIdentifier,
                             .title = dewmorph::tr("Installed: ") + title,
                             .text = dewmorph::tr("They are with the rest of them."),
                             .image = dewmorph::applicationIcon({"system-software-install"})},
                            [&bar] { bar->hear("applications"); }
                        );
                    } else {
                        notifications.post(
                            {.application = dewmorph::tr("Applications"),
                             .entry = dewmorph::settingsIdentifier,
                             .title = dewmorph::tr("Not Installed: ") + title,
                             .text = now.problem,
                             .image = dewmorph::applicationIcon({"system-software-install"})},
                            [openSettings] { openSettings(""); }
                        );
                    }
                    // Not from inside of what it calls.
                    dewmorph::performOnMainThread([&packages] { packages.reset(); });
                }
            }
        );
        packages->install(names);
    };
    std::optional<dewmorph::IdleWatch> idle;
    std::function<void()> watchIdle;
    dewmorph::WindowSpaceWatch spaceWatch([&](const auto &now) {
        windowSpace = now;
        reserveHeader();
        setLauncher();
    });
    // What the window of the settings changes.
    dewmorph::KeptWatch keptWatch([&] {
        const auto before = std::exchange(settings, dewmorph::keptShellSettings());
        if (settings.quiet != before.quiet) {
            bar->setDoNotDisturb(settings.quiet);
        }
        if (settings.isNightShift != before.isNightShift) {
            if (nightLight) {
                nightLight->setOn(settings.isNightShift);
            } else {
                bar->status()->setNightShift(settings.isNightShift);
            }
        }
        if (nightLight && settings.nightShiftStrength != before.nightShiftStrength) {
            nightLight->setStrength(settings.nightShiftStrength / 100.0);
        }
        if (settings.isNightShiftScheduled != before.isNightShiftScheduled ||
            settings.nightShiftStart != before.nightShiftStart ||
            settings.nightShiftEnd != before.nightShiftEnd) {
            followedHours.reset();
            followHours();
        }
        reserveHeader();
        // What is already written stays as it is, so it is made again.
        if (dewmorph::userLanguage() != language) {
            host->close();
            return;
        }
        followNight();
        installWanted();
        if (settings.tintsWindows != before.tintsWindows) {
            measure(measured);
        }
        if (settings.lockWallpaper != before.lockWallpaper) {
            shareLogin();
        }
        if (settings.hidesHeader != before.hidesHeader) {
            bar->setHidesHeader(settings.hidesHeader);
        }
        setLauncher();
        bar->setHeaderBackground(settings.hasHeaderBackground);
        bar->status()->setControlsBackground(settings.hasControlsBackground);
        bar->status()->setGlassWidgets(settings.hasGlassWidgets);
        if (settings.layout != before.layout) {
            bar->status()->setControlLayout(settings.layout);
        }
        if (settings.plugins != before.plugins && plugins) {
            plugins->setEnabledOverrides(settings.plugins);
        }
        if (settings.pluginValues != before.pluginValues && plugins) {
            plugins->setValues(settings.pluginValues);
        }
        if (settings.center != before.center) {
            bar->status()->setCenterLayout(settings.center);
        }
        if (settings.capture != before.capture) {
            bar->setCaptureOptions(settings.capture);
        }
        if (settings.silent != before.silent) {
            bar->banners()->setSilent(settings.silent);
        }
        if (settings.updates != before.updates) {
            bar->status()->setUpdates(settings.updates);
        }
        if (settings.checksUpdates != before.checksUpdates) {
            updates.setDaily(settings.checksUpdates);
        }
        if (isMain && settings.idleMinutes != before.idleMinutes) {
            watchIdle();
        }
        if (isMain) {
            dock.setShown(settings.dock.isShown);
        }
    });
    std::vector<dewmorph::SystemService *> ofSystem{
        &battery, &network, &bluetooth, &receivers, &session, &brightness, &drives
    };
    std::vector<dewmorph::SystemService *> ofSession{&appearance, &actions, &keptWatch, &spaceWatch};
    if (isMain) {
        ofSystem.push_back(&capsLock);
        ofSystem.push_back(&updates);
        ofSession.push_back(&notifications);
        ofSession.push_back(&tray);
    }
    auto system = std::make_unique<dewmorph::SystemBus>(std::move(ofSystem));
    auto sessionBus = std::make_unique<dewmorph::SystemBus>(std::move(ofSession), G_BUS_TYPE_SESSION);
    desktop.setShown(true);
    if (isMain) {
        dock.setShown(settings.dock.isShown);
    }
    followNight();
    followHours();
    installWanted();
    const auto minute = morphglass::Timer::create(60, true, [&](morphglass::Timer &) {
        followNight();
        followHours();
    });
    bar->view()->window()->eventDispatcher()->addTimer(minute);
    bool isOff = false;
    const auto leave = [&](size_t passed) {
        brightness.setDimmed(passed > 0);
        const bool isIdle = passed > 1;
        capsLock.setWatching(!isIdle);
        if (std::exchange(isOff, isIdle) != isIdle) {
            compositor->setScreensOn(!isIdle);
        }
    };
    watchIdle = [&] { idle.emplace(panel->window(), idleTimes(settings.idleMinutes), true, leave); };
    if (isMain) {
        watchIdle();
    }
    host->run();
    // Its screen is gone, and there is no other, as with the lid closed: the computer may be about to sleep,
    // with nobody left to lock it.
    if (isMain && dewmorph::countScreens() == 0) {
        bool isDone = false;
        session.lock([&isDone](bool) { isDone = true; });
        for (int left = 300; !isDone && left > 0; --left) {
            SDL_PumpEvents();
            SDL_Delay(10);
        }
    }
    // Before the bar they tell. A video that was going on is kept.
    plugins.reset();
    recorder.reset();
    sessionBus.reset();
    system.reset();
    authorization.reset();
    clipboard.reset();
    applications.reset();
    cameras.reset();
    nightLight.reset();
    compositor.reset();
    media.reset();
    audio.reset();
    return dewmorph::userLanguage() != language ? againCode : 0;
}

volatile std::sig_atomic_t isAskedToEnd = 0;

struct Shell {
    // 0 while it does not run.
    pid_t process = 0;
    bool isMain = false;
    // It was told to end, to be the main one.
    bool isLeaving = false;
    std::chrono::steady_clock::time_point started{};
    // Not again before this.
    std::chrono::steady_clock::time_point next{};
};

// Keeps one on each screen, as they come and go. Without them nothing locks the session or turns the screens
// off, and no compositor starts them again.
int keepShells() {
    using Clock = std::chrono::steady_clock;
    auto screens = dewmorph::ScreenList::connect();
    if (!screens) {
        // It tells what is missing.
        return runShell("", true);
    }
    // They only come while this waits.
    constexpr std::array watched{SIGTERM, SIGINT, SIGCHLD};
    sigset_t blocked;
    sigset_t before;
    sigemptyset(&blocked);
    struct sigaction heard{};
    heard.sa_handler = [](int signal) { isAskedToEnd = isAskedToEnd || signal != SIGCHLD; };
    struct sigaction usual{};
    usual.sa_handler = SIG_DFL;
    for (const int signal : watched) {
        sigaddset(&blocked, signal);
        sigaction(signal, &heard, nullptr);
    }
    sigprocmask(SIG_BLOCK, &blocked, &before);

    std::map<std::string, Shell> shells;
    std::optional<std::string> main;
    int result = EXIT_FAILURE;
    bool hasStarted = false;
    // Whether one of them told that it cannot be here, as in a compositor without a layer shell.
    bool isHopeless = false;
    const auto read = [&](int options) {
        int status = 0;
        for (pid_t ended = 0; (ended = waitpid(-1, &status, options)) > 0;) {
            const auto found =
                std::ranges::find_if(shells, [&](const auto &each) { return each.second.process == ended; });
            if (found == shells.end()) {
                continue;
            }
            Shell &shell = found->second;
            const int code = WIFEXITED(status) ? WEXITSTATUS(status) : EXIT_FAILURE;
            const bool wasShort = Clock::now() - shell.started < std::chrono::seconds(5);
            if (shell.isMain) {
                result = code;
                isHopeless = isHopeless || (!hasStarted && wasShort && WIFEXITED(status) &&
                                            code != EXIT_SUCCESS && code != againCode);
                hasStarted = true;
            }
            // One that falls as it starts would take all of the processor.
            const bool isAtOnce = shell.isLeaving || code == againCode;
            shell.next = Clock::now() + std::chrono::seconds(isAtOnce ? 0 : wasShort ? 10 : 1);
            shell.process = 0;
            shell.isLeaving = false;
        }
    };
    for (bool isThere = true; isThere && !isAskedToEnd && !isHopeless;) {
        const auto names = screens->names();
        if (!names.empty()) {
            main = dewmorph::mainScreen(names, main);
        }
        // Those without a screen end by themselves: the main one may have to lock the session first.
        std::erase_if(shells, [&](const auto &each) {
            return !each.second.process && std::ranges::find(names, each.first) == names.end();
        });
        const auto now = Clock::now();
        std::optional<Clock::time_point> next;
        for (const std::string &name : names) {
            Shell &shell = shells[name];
            const bool isMain = name == main;
            if (shell.process) {
                if (shell.isMain != isMain && !std::exchange(shell.isLeaving, true)) {
                    kill(shell.process, SIGTERM);
                }
                continue;
            }
            if (shell.next > now) {
                next = std::min(next.value_or(shell.next), shell.next);
                continue;
            }
            if (shell.started != Clock::time_point{}) {
                std::fprintf(stderr, "Dewmorph: the shell of %s starts again\n", name.c_str());
            }
            const pid_t started = fork();
            if (started == 0) {
                screens->abandon();
                for (const int signal : watched) {
                    sigaction(signal, &usual, nullptr);
                }
                sigprocmask(SIG_SETMASK, &before, nullptr);
                return runShell(name, isMain);
            }
            shell.isMain = isMain;
            shell.started = now;
            shell.process = std::max(started, 0);
            if (started < 0) {
                shell.next = now + std::chrono::seconds(10);
                next = std::min(next.value_or(shell.next), shell.next);
            }
        }
        timespec left{};
        if (next) {
            const auto time = std::chrono::ceil<std::chrono::milliseconds>(*next - now);
            left = {.tv_sec = time.count() / 1000, .tv_nsec = time.count() % 1000 * 1'000'000};
        }
        isThere = screens->wait(next ? &left : nullptr);
        read(WNOHANG);
    }
    for (const auto &[name, shell] : shells) {
        if (shell.process) {
            kill(shell.process, SIGTERM);
        }
    }
    read(0);
    return result;
}

} // namespace

int main(int count, char **words) {
    // Each shell sees to its own, as it can change while they are kept.
    dewmorph::speak(dewmorph::userLanguage());
    if (count == 2 && std::string_view(words[1]) == "lock") {
        return dewmorph::lockScreen();
    }
    if (count == 2 && std::string_view(words[1]) == "face") {
        return static_cast<int>(dewmorph::checkFace());
    }
    if ((count == 2 || count == 3) && std::string_view(words[1]) == "wallpaper") {
        return dewmorph::drawWallpaper(count == 3 ? words[2] : "");
    }
    if ((count == 2 || count == 3) && std::string_view(words[1]) == "desktop") {
        return dewmorph::showDesktop(count == 3 ? words[2] : "");
    }
    if ((count == 2 || count == 3) && std::string_view(words[1]) == "dock") {
        return dewmorph::showDock(count == 3 ? words[2] : "");
    }
    if ((count == 2 || count == 3) && std::string_view(words[1]) == "settings") {
        return dewmorph::showSettings(count == 3 ? words[2] : "");
    }
    // Whatever it is told after that, it finds out by itself.
    if (count >= 2 && std::string_view(words[1]) == "pinentry") {
        if (count == 3 && std::string_view(words[2]) == "--check") {
            return dewmorph::canAskForPins() ? EXIT_SUCCESS : EXIT_FAILURE;
        }
        return dewmorph::runPinentry();
    }
    if (count == 2 && std::string_view(words[1]) == "welcome") {
        return dewmorph::showWelcome();
    }
    if (count == 2 && std::string_view(words[1]) == "activity") {
        return dewmorph::showActivity();
    }
    if (count == 3 && std::string_view(words[1]) == "markup") {
        return dewmorph::markUp(words[2]);
    }
    if (count > 3 && std::string_view(words[1]) == "greet") {
        return dewmorph::loginScreen(words[2], {words + 3, words + count});
    }
    return keepShells();
}
