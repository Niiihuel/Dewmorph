//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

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
#include "Lock/LockScreen.h"
#include "Media/MediaService.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "MorphglassSDLHost.h"
#include "Network/NetworkService.h"
#include "Notifications/NotificationService.h"
#include "Privacy/CameraService.h"
#include "Screenshots/CaptureOptions.h"
#include "Screenshots/ScreenRecorder.h"
#include "Screenshots/ScreenshotService.h"
#include "Services/ActionService.h"
#include "Services/Kept.h"
#include "Services/SystemBus.h"
#include "Session/SessionService.h"
#include "Tray/TrayService.h"
#include "Windows/CompositorService.h"
#include "Windows/LayerWindow.h"
#include "Windows/PointerImage.h"
#include "Windows/ScreenPicture.h"

namespace {

// What is kept from one time to the next.
constexpr const char *quietName = "DoNotDisturbUntil";
constexpr const char *nightShiftName = "NightShift";

// Without the user: the screen dims, and then it is locked, which turns it off a little later.
const std::vector<std::chrono::seconds> idleTimes{std::chrono::seconds(290), std::chrono::minutes(5)};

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

} // namespace

int main(int count, char **words) {
    using dewmorph::BarController;
    if (count == 2 && std::string_view(words[1]) == "lock") {
        return dewmorph::lockScreen();
    }
    if (count > 3 && std::string_view(words[1]) == "greet") {
        return dewmorph::loginScreen(words[2], {words + 3, words + count});
    }
    const auto panel =
        dewmorph::LayerWindow::create("dewmorph-bar", BarController::panelHeight, BarController::height);
    if (!panel) {
        return 1;
    }
    std::unique_ptr<dewmorph::AudioService> audio;
    std::unique_ptr<dewmorph::MediaService> media;
    std::unique_ptr<dewmorph::CompositorService> compositor;
    std::unique_ptr<dewmorph::NightLight> nightLight;
    std::unique_ptr<dewmorph::CameraService> cameras;
    std::unique_ptr<dewmorph::ApplicationService> applications;
    dewmorph::ScreenshotService screenshots;
    std::unique_ptr<dewmorph::ScreenRecorder> recorder;
    dewmorph::SessionService session;
    std::shared_ptr<BarController> bar;
    dewmorph::BatteryService battery([&bar](const auto &state) { bar->status()->setBattery(state); });
    dewmorph::NetworkService network([&bar](const auto &state) { bar->status()->setNetwork(state); });
    dewmorph::BluetoothService bluetooth([&bar](const auto &state) { bar->status()->setBluetooth(state); });
    dewmorph::ReceiverService receivers([&bar](const auto &all) { bar->status()->setReceivers(all); });
    dewmorph::BrightnessService brightness([&bar](const auto &level) {
        bar->status()->setBrightness(level);
    });
    dewmorph::NotificationService notifications([&bar](const auto &all) {
        bar->status()->setNotifications(all);
        bar->banners()->setNotifications(all);
    });
    dewmorph::AppearanceService appearance([&bar](const auto &isDark) { bar->status()->setDark(isDark); });
    dewmorph::ActionService actions([&bar](const std::string &word) { bar->hear(word); });
    dewmorph::TrayService tray([&bar](const auto &items) { bar->status()->setTray(items); });
    const auto setVolume = [&audio](const std::vector<uint32_t> &nodes, double volume) {
        audio->setVolume(nodes, volume);
    };
    const dewmorph::MediaActions mediaActions{
        .setPlaying = [&media](const auto &player, bool playing) { media->setPlaying(player, playing); },
        .skip = [&media](const auto &player, bool forward) { media->skip(player, forward); },
        .seek = [&media](const auto &player, double time) { media->seek(player, time); },
        .setVolume = {}
    };
    dewmorph::CaptureActions captureActions{
        .findWindows =
            [&compositor, &panel](const auto &found) {
                SDL_Rect screen{};
                SDL_GetDisplayBounds(SDL_GetDisplayForWindow(panel->window()), &screen);
                compositor->findWindows([found, screen](std::vector<dewmorph::DesktopWindow> windows) {
                    for (auto &window : windows) {
                        window.frame.origin.x -= screen.x;
                        window.frame.origin.y -= screen.y;
                    }
                    found(std::move(windows));
                });
            },
        .point = dewmorph::showPointer,
        .keep = [](const dewmorph::CaptureOptions &options) { dewmorph::keep(options); },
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
        .load = [&screenshots](
                    const auto &file, double scale, auto loaded
                ) { screenshots.load(file, scale, std::move(loaded)); },
        .draw = [&screenshots](
                    const auto &file, auto picture, auto markup
                ) { screenshots.draw(file, std::move(picture), std::move(markup)); },
        .share = [&screenshots](
                     const auto &file, auto picture, auto markup, auto sharing
                 ) { screenshots.share(file, std::move(picture), std::move(markup), sharing); },
        .canMail = &dewmorph::ScreenshotService::canMail,
        .signatures = [] { return dewmorph::keptSignatures(); },
        .keepSignatures = [](const auto &signatures) { dewmorph::keep(signatures); },
        .showInFolder = [&screenshots](const auto &file) { screenshots.showInFolder(file); },
        .remove = [&screenshots](const auto &file) { screenshots.remove(file); }
    };
    if (dewmorph::currentCompositor() != dewmorph::Compositor::Hyprland) {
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
            .setBrightness = [&brightness](double level) { brightness.setLevel(level); },
            .setVolume = setVolume,
            .setOutput = [&audio](uint32_t node) { audio->setOutput(node); },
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
                [](const dewmorph::Quiet &quiet) {
                    dewmorph::keep(quietName, quiet ? quiet->time_since_epoch().count() : 0);
                },
            .capture = std::move(captureActions),
            .placeControls = [](const dewmorph::ControlLayout &layout) { dewmorph::keep(layout); },
            .openApplication = [&applications](const auto &id) { applications->open(id); },
            .keepRecent = [](const auto &ids) { dewmorph::keepRecent(ids); }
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
    audio = std::make_unique<dewmorph::AudioService>([&bar](const dewmorph::AudioState &state) {
        bar->status()->setAudio(state);
        bar->island()->setAudio(state, bar->status()->showsVolume());
    });
    media = std::make_unique<dewmorph::MediaService>([&bar](const std::vector<dewmorph::MediaItem> &items) {
        bar->island()->setMedia(items);
        bar->status()->setMedia(items);
    });
    compositor = std::make_unique<dewmorph::CompositorService>(
        [&bar](const auto &application) { bar->status()->setApplication(application); },
        [&bar](const std::string &word) { bar->hear(word); }
    );
    nightLight = std::make_unique<dewmorph::NightLight>(
        [&bar](const auto &isOn) {
            bar->status()->setNightShift(isOn);
            if (isOn) {
                dewmorph::keep(nightShiftName, *isOn);
            }
        },
        dewmorph::kept(nightShiftName)
    );
    cameras = std::make_unique<dewmorph::CameraService>([&bar](const auto &programs) {
        bar->status()->setCameraPrograms(programs);
    });
    bar->setRecentApplications(dewmorph::keptRecent());
    applications = std::make_unique<dewmorph::ApplicationService>([&bar](const auto &all) {
        bar->setApplications(all);
    });
    const std::chrono::local_seconds quiet{std::chrono::seconds(dewmorph::kept(quietName))};
    if (quiet > morphglass::currentCalendarDate()) {
        bar->setDoNotDisturb(quiet);
    }
    bar->status()->setControlLayout(dewmorph::keptControlLayout());
    bar->setCaptureOptions(dewmorph::keptCaptureOptions());
    auto system = std::make_unique<dewmorph::SystemBus>(std::vector<dewmorph::SystemService *>{
        &battery, &network, &bluetooth, &receivers, &session, &brightness
    });
    auto sessionBus = std::make_unique<dewmorph::SystemBus>(
        std::vector<dewmorph::SystemService *>{&notifications, &tray, &appearance, &actions},
        G_BUS_TYPE_SESSION
    );
    bool isIdle = false;
    bool isOff = false;
    const dewmorph::IdleWatch idle(panel->window(), idleTimes, true, [&](size_t passed) {
        brightness.setDimmed(passed > 0);
        isIdle = passed == idleTimes.size();
        if (!isIdle) {
            if (std::exchange(isOff, false)) {
                compositor->setScreensOn(true);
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
    });
    host->run();
    // Before the bar they tell. A video that was going on is kept.
    recorder.reset();
    sessionBus.reset();
    system.reset();
    applications.reset();
    cameras.reset();
    nightLight.reset();
    compositor.reset();
    media.reset();
    audio.reset();
    return 0;
}
