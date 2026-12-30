//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityWindow.h"
#include "Appearance/AppearanceService.h"
#include "Applications/ApplicationService.h"
#include "Audio/AudioService.h"
#include "Bar/BarController.h"
#include "Battery/BatteryService.h"
#include "Audio/ReceiverService.h"
#include "Bluetooth/BluetoothService.h"
#include "Display/BrightnessService.h"
#include "Display/IdleWatch.h"
#include "Display/NightLight.h"
#include "Drives/DriveService.h"
#include "Lock/FaceCheck.h"
#include "Lock/LockScreen.h"
#include "Media/MediaService.h"
#include "Media/MediaSound.h"
#include "MorphglassSDLHost.h"
#include "Network/NetworkService.h"
#include "Notifications/NotificationService.h"
#include "Privacy/CameraService.h"
#include "Screenshots/CaptureOptions.h"
#include "Screenshots/MarkupWindow.h"
#include "Screenshots/ScreenRecorder.h"
#include "Screenshots/ScreenshotService.h"
#include "Services/ActionService.h"
#include "Services/CapsLock.h"
#include "Services/Kept.h"
#include "Services/SystemBus.h"
#include "Session/SessionService.h"
#include "Settings/SettingsWindow.h"
#include "Settings/ShellSettings.h"
#include "Tray/TrayService.h"
#include "Wallpaper/DesktopWallpaper.h"
#include "Windows/CompositorService.h"
#include "Windows/LayerWindow.h"
#include "Windows/PointerImage.h"
#include "Windows/ScreenPicture.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <optional>
#include <sys/wait.h>
#include <unistd.h>

namespace {

// Without the user: the screen dims, then it is locked, which turns it off a little later, and at last the
// computer hibernates on its battery.
std::vector<std::chrono::seconds> idleTimes(int minutes) {
    return {
        std::chrono::minutes(minutes) - std::chrono::seconds(10),
        std::chrono::minutes(minutes),
        // Never before it is locked.
        std::chrono::minutes(std::max(15, minutes + 5))
    };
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

int runShell() {
    using dewmorph::BarController;
    const auto panel = dewmorph::LayerWindow::create(
        "dewmorph-bar", dewmorph::LayerWindow::Place::Panel, BarController::panelHeight, BarController::height
    );
    if (!panel) {
        return 1;
    }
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
    dewmorph::WallpaperService wallpapers;
    // One that moves does it while the desktop is in view.
    bool hasWindow = false;
    bool isLocked = false;
    const auto updateWallpaper = [&] { wallpapers.setPlaying(!hasWindow && !isLocked); };
    dewmorph::SessionService session({}, [&](bool isNow) {
        isLocked = isNow;
        updateWallpaper();
    });
    std::shared_ptr<BarController> bar;
    bool isOnBattery = false;
    dewmorph::BatteryService battery([&](const auto &state) {
        isOnBattery = state.isPresent && !state.isPluggedIn;
        bar->setBattery(state);
    });
    dewmorph::NetworkService network([&bar](const auto &state) { bar->status()->setNetwork(state); });
    dewmorph::BluetoothService bluetooth([&bar](const auto &state) { bar->setBluetooth(state); });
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
        bar->island()->showNotice("textformat", isOn ? "Caps Lock On" : "Caps Lock Off");
    });
    dewmorph::NotificationService notifications([&bar](const auto &all) {
        bar->status()->setNotifications(all);
        bar->banners()->setNotifications(all);
    });
    dewmorph::AppearanceService appearance([&bar, &wallpapers](const dewmorph::Appearance &now) {
        bar->setAppearance(now);
        wallpapers.follow(now.wallpaper);
    });
    // What was last read of it, or written to it.
    dewmorph::ShellSettings settings = dewmorph::keptShellSettings();
    const auto keep = [&settings](const auto &change) {
        const auto before = settings;
        change(settings);
        dewmorph::keep(settings, before);
    };
    dewmorph::ActionService actions([&bar](const std::string &word) { bar->hear(word); });
    dewmorph::TrayService tray([&bar](const auto &items) { bar->status()->setTray(items); });
    const auto setVolume = [&audio](const std::vector<uint32_t> &nodes, double volume) {
        audio->setVolume(nodes, volume);
    };
    // The waveform is of what the island shows, and of nothing else that sounds.
    std::string heardPlayer;
    std::vector<dewmorph::MediaItem> players;
    std::vector<dewmorph::AudioPlayback> playbacks;
    const auto listen = [&] {
        const auto item = std::ranges::find(players, heardPlayer, &dewmorph::MediaItem::player);
        if (audio) {
            audio->listen(item == players.end() ? std::nullopt : dewmorph::soundOf(*item, playbacks));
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
            .setWiFi = [&network](bool on) { network.setOn(on); },
            .scan = [&network] { network.scan(); },
            .join = [&network](const auto &name, const auto &password) { network.join(name, password); },
            .leave = [&network] { network.leave(); },
            .forget = [&network](const auto &name) { network.forget(name); },
            .setBluetooth = [&bluetooth](bool on) { bluetooth.setOn(on); },
            .setConnected = [&bluetooth](
                                const auto &device, bool connected
                            ) { bluetooth.setConnected(device, connected); },
            .search = [&bluetooth](bool on) { bluetooth.search(on); },
            .session =
                [&compositor, &session](dewmorph::SessionAction action) {
                    using Action = dewmorph::SessionAction;
                    if (!(action == Action::Lock && compositor->lock()) &&
                        !(action == Action::Sleep && compositor->sleep())) {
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
                         compositor->focus(one.entry);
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
            .setDark = [&appearance](bool isDark) { appearance.setDark(isDark); },
            .setNightShift = [&nightLight](bool on) { nightLight->setOn(on); },
            .setDoNotDisturb =
                [keep](const dewmorph::Quiet &quiet) { keep([&](auto &now) { now.quiet = quiet; }); },
            .capture = std::move(captureActions),
            .placeControls = [keep](
                                 const dewmorph::ControlLayout &layout
                             ) { keep([&](auto &now) { now.layout = layout; }); },
            .openApplication = [&applications](const auto &id) { applications->open(id); },
            .keepRecent = [](const auto &ids) { dewmorph::keepRecent(ids); },
            .authorize = [&authorization](
                             uint32_t request, const auto &password
                         ) { authorization->answer(request, password); },
            .refuseToAuthorize = [&authorization](uint32_t request) { authorization->cancel(request); },
            .copy = [&clipboard](const auto &clipping) { clipboard->copy(clipping); },
            .openSettings =
                [&compositor] {
                    compositor->focus(dewmorph::settingsIdentifier);
                    dewmorph::openOwnWindow("settings");
                },
            .openActivity =
                [&compositor] {
                    compositor->focus(dewmorph::activityIdentifier);
                    dewmorph::openOwnWindow("activity");
                },
            .wallpapers =
                {.find = [&wallpapers](auto found) { wallpapers.find(std::move(found)); },
                 .prepare = [&wallpapers](const auto &file) { wallpapers.prepare(file); },
                 .show = [&wallpapers](const auto &file, const auto &from) { wallpapers.show(file, from); },
                 .end = [&wallpapers] { wallpapers.end(); }},
            .ring = ring,
            .openDrive = [&drives](const auto &drive) { drives.show(drive); },
            .ejectDrive = [&drives](const auto &drive) { drives.eject(drive); }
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
            .picture = [&panel](
                           lightmorph::Rect part
                       ) { return dewmorph::pictureOf(panel->window(), {.part = pixels(part)}); }
        }
    );
    morphglass::SDLHost::Options options;
    options.window = panel->window();
    const auto host = morphglass::SDLHost::create(options, [&] { return bar; });
    if (!host) {
        return 1;
    }
    audio = std::make_unique<dewmorph::AudioService>([&](const dewmorph::AudioState &state) {
        playbacks = state.playbacks;
        listen();
        bar->status()->setAudio(state);
        bar->island()->setAudio(state, bar->status()->showsVolume());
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
        [&bar](const std::string &word) { bar->hear(word); }
    );
    nightLight = std::make_unique<dewmorph::NightLight>(
        [&bar, keep](const auto &isOn) {
            bar->status()->setNightShift(isOn);
            if (isOn) {
                keep([&](auto &now) { now.isNightShift = *isOn; });
            }
        },
        settings.isNightShift
    );
    cameras = std::make_unique<dewmorph::CameraService>([&bar](const auto &programs) {
        bar->status()->setCameraPrograms(programs);
    });
    bar->setRecentApplications(dewmorph::keptRecent());
    applications = std::make_unique<dewmorph::ApplicationService>([&bar](const auto &all) {
        bar->setApplications(all);
    });
    authorization = std::make_unique<dewmorph::AuthorizationService>(dewmorph::AuthorizationService::Handlers{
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
    clipboard =
        std::make_unique<dewmorph::ClipboardService>([&bar](const auto &one) { bar->addClipping(one); });
    bar->setDoNotDisturb(settings.quiet);
    bar->status()->setControlLayout(settings.layout);
    bar->setCaptureOptions(settings.capture);
    bar->banners()->setSilent(settings.silent);
    std::optional<dewmorph::IdleWatch> idle;
    std::function<void()> watchIdle;
    // What the window of the settings changes.
    dewmorph::KeptWatch keptWatch([&] {
        const auto before = std::exchange(settings, dewmorph::keptShellSettings());
        if (settings.quiet != before.quiet) {
            bar->setDoNotDisturb(settings.quiet);
        }
        if (settings.isNightShift != before.isNightShift) {
            nightLight->setOn(settings.isNightShift);
        }
        if (settings.layout != before.layout) {
            bar->status()->setControlLayout(settings.layout);
        }
        if (settings.capture != before.capture) {
            bar->setCaptureOptions(settings.capture);
        }
        if (settings.silent != before.silent) {
            bar->banners()->setSilent(settings.silent);
        }
        if (settings.idleMinutes != before.idleMinutes) {
            watchIdle();
        }
    });
    auto system = std::make_unique<dewmorph::SystemBus>(std::vector<dewmorph::SystemService *>{
        &battery, &network, &bluetooth, &receivers, &session, &brightness, &capsLock, &drives
    });
    auto sessionBus = std::make_unique<dewmorph::SystemBus>(
        std::vector<dewmorph::SystemService *>{&notifications, &tray, &appearance, &actions, &keptWatch},
        G_BUS_TYPE_SESSION
    );
    bool isIdle = false;
    bool isOff = false;
    const auto leave = [&](size_t passed) {
        brightness.setDimmed(passed > 0);
        isIdle = passed > 1;
        capsLock.setWatching(!isIdle);
        if (!isIdle) {
            if (std::exchange(isOff, false)) {
                compositor->setScreensOn(true);
            }
            return;
        }
        if (passed > 2) {
            // shortcut: one that is unplugged after this time stays on until the user is back and leaves
            // again.
            if (isOnBattery) {
                session.perform(dewmorph::SessionAction::Hibernate);
            }
            return;
        }
        // What locks the screen turns it off too, or it is done here. The user may be back by then.
        const auto end = [&](bool isLocked) {
            if (isIdle && !isLocked) {
                isOff = true;
                compositor->setScreensOn(false);
            }
        };
        if (compositor->lock()) {
            end(false);
        } else {
            session.lock(end);
        }
    };
    watchIdle = [&] { idle.emplace(panel->window(), idleTimes(settings.idleMinutes), true, leave); };
    watchIdle();
    host->run();
    // Its screen is gone, and there is no other, as with the lid closed: the computer may be about to sleep,
    // with nobody left to lock it.
    if (dewmorph::countScreens() == 0) {
        bool isDone = false;
        session.lock([&isDone](bool) { isDone = true; });
        for (int left = 300; !isDone && left > 0; --left) {
            SDL_PumpEvents();
            SDL_Delay(10);
        }
    }
    // Before the bar they tell. A video that was going on is kept.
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
    return 0;
}

// The process of the shell.
volatile std::sig_atomic_t shell = 0;
volatile std::sig_atomic_t isAskedToEnd = 0;

// Without the shell nothing locks the session or turns the screens off, and no compositor starts it again. It
// ends too when the screen of the header is gone.
int keepShell() {
    struct sigaction end{};
    end.sa_handler = [](int signal) {
        isAskedToEnd = 1;
        if (shell > 0) {
            kill(shell, signal);
        }
    };
    struct sigaction usual{};
    usual.sa_handler = SIG_DFL;
    sigaction(SIGTERM, &end, nullptr);
    sigaction(SIGINT, &end, nullptr);
    int result = EXIT_FAILURE;
    for (bool isFirst = true;; isFirst = false) {
        int screens = 0;
        while (!isAskedToEnd && (screens = dewmorph::countScreens()) == 0) {
            sleep(1);
        }
        // The compositor has ended. At first it is for the shell to tell what is missing.
        if (isAskedToEnd || (screens < 0 && !isFirst)) {
            return result;
        }
        if (!isFirst) {
            std::fprintf(stderr, "Dewmorph: the shell ended, and starts again\n");
        }
        const auto start = std::chrono::steady_clock::now();
        const pid_t started = fork();
        if (started == 0) {
            sigaction(SIGTERM, &usual, nullptr);
            sigaction(SIGINT, &usual, nullptr);
            return runShell();
        }
        shell = started;
        if (isAskedToEnd && started > 0) {
            kill(started, SIGTERM);
        }
        int status = EXIT_FAILURE;
        while (started > 0 && waitpid(started, &status, 0) < 0 && errno == EINTR) {
        }
        shell = 0;
        result = WIFEXITED(status) ? WEXITSTATUS(status) : EXIT_FAILURE;
        const bool wasShort = std::chrono::steady_clock::now() - start < std::chrono::seconds(5);
        // It cannot be here, as in a compositor without a layer shell.
        if (isFirst && wasShort && WIFEXITED(status) && result != EXIT_SUCCESS) {
            return result;
        }
        // One that falls as it starts would take all of the processor.
        for (unsigned left = wasShort ? 10 : 1; left > 0 && !isAskedToEnd;) {
            left = sleep(left);
        }
    }
}

} // namespace

int main(int count, char **words) {
    if (count == 2 && std::string_view(words[1]) == "lock") {
        return dewmorph::lockScreen();
    }
    if (count == 2 && std::string_view(words[1]) == "face") {
        return static_cast<int>(dewmorph::checkFace());
    }
    if (count == 2 && std::string_view(words[1]) == "wallpaper") {
        return dewmorph::drawWallpaper();
    }
    if (count == 2 && std::string_view(words[1]) == "settings") {
        return dewmorph::showSettings();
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
    return keepShell();
}
