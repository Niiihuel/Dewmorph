//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Appearance/AppearanceService.h"
#include "Audio/AudioService.h"
#include "Bar/BarController.h"
#include "Battery/BatteryService.h"
#include "Bluetooth/BluetoothService.h"
#include "Display/BrightnessService.h"
#include "Display/NightLight.h"
#include "Media/MediaService.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "MorphglassSDLHost.h"
#include "Network/NetworkService.h"
#include "Notifications/NotificationService.h"
#include "Privacy/CameraService.h"
#include "Screenshots/ScreenshotService.h"
#include "Services/Kept.h"
#include "Services/SystemBus.h"
#include "Session/SessionService.h"
#include "Tray/TrayService.h"
#include "Windows/CompositorService.h"
#include "Windows/LayerWindow.h"
#include "Windows/ScreenPicture.h"

namespace {

// What is kept from one time to the next.
constexpr const char *quietName = "DoNotDisturbUntil";
constexpr const char *nightShiftName = "NightShift";

} // namespace

int main() {
    using dewmorph::BarController;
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
    dewmorph::ScreenshotService screenshots;
    dewmorph::SessionService session;
    std::shared_ptr<BarController> bar;
    dewmorph::BatteryService battery([&bar](const auto &state) { bar->status()->setBattery(state); });
    dewmorph::NetworkService network([&bar](const auto &state) { bar->status()->setNetwork(state); });
    dewmorph::BluetoothService bluetooth([&bar](const auto &state) { bar->status()->setBluetooth(state); });
    dewmorph::BrightnessService brightness([&bar](const auto &level) {
        bar->status()->setBrightness(level);
    });
    dewmorph::NotificationService notifications([&bar](const auto &all) {
        bar->status()->setNotifications(all);
        bar->banners()->setNotifications(all);
    });
    dewmorph::AppearanceService appearance([&bar](const auto &isDark) { bar->status()->setDark(isDark); });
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
            .saveScreenshot = [&screenshots](
                                  auto picture, auto saved
                              ) { screenshots.save(std::move(picture), std::move(saved)); },
            .openScreenshot = [&screenshots](const auto &file) { screenshots.open(file); },
            .placeControls =
                [](const dewmorph::ControlPlaces &places) {
                    std::vector<std::pair<std::string, int64_t>> numbers;
                    for (const auto &[control, place] : places) {
                        numbers.emplace_back(dewmorph::keptName(control), dewmorph::numberOf(place));
                    }
                    dewmorph::keep(numbers);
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
            .picture =
                [&panel](lightmorph::Rect part) {
                    return dewmorph::pictureOfScreen(
                        panel->window(),
                        {static_cast<int>(part.origin.x),
                         static_cast<int>(part.origin.y),
                         static_cast<int>(part.size.width),
                         static_cast<int>(part.size.height)}
                    );
                }
        }
    );
    morphglass::SDLHost::Options options;
    options.window = panel->window();
    const auto host = morphglass::SDLHost::create(options, [&] { return bar; });
    if (!host) {
        return 1;
    }
    audio = std::make_unique<dewmorph::AudioService>([&bar](const dewmorph::AudioState &state) {
        using Menu = dewmorph::StatusBar::Menu;
        bar->status()->setAudio(state);
        bar->island()->setAudio(state, bar->status()->openMenu() == Menu::ControlCenter);
    });
    media = std::make_unique<dewmorph::MediaService>([&bar](const std::vector<dewmorph::MediaItem> &items) {
        bar->island()->setMedia(items);
        bar->status()->setMedia(items);
    });
    compositor = std::make_unique<dewmorph::CompositorService>([&bar](const auto &application) {
        bar->status()->setApplication(application);
    });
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
    const std::chrono::local_seconds quiet{std::chrono::seconds(dewmorph::kept(quietName))};
    if (quiet > morphglass::currentCalendarDate()) {
        bar->setDoNotDisturb(quiet);
    }
    dewmorph::ControlPlaces places;
    for (const dewmorph::Control control : dewmorph::allControls) {
        if (const auto place = dewmorph::controlPlace(dewmorph::kept(dewmorph::keptName(control)))) {
            places[control] = *place;
        }
    }
    bar->status()->setControlPlaces(places);
    auto system = std::make_unique<dewmorph::SystemBus>(
        std::vector<dewmorph::SystemService *>{&battery, &network, &bluetooth, &session, &brightness}
    );
    auto sessionBus = std::make_unique<dewmorph::SystemBus>(
        std::vector<dewmorph::SystemService *>{&notifications, &tray, &appearance}, G_BUS_TYPE_SESSION
    );
    host->run();
    // Before the bar they tell.
    sessionBus.reset();
    system.reset();
    cameras.reset();
    nightLight.reset();
    compositor.reset();
    media.reset();
    audio.reset();
    return 0;
}
