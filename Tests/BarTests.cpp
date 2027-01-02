//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Updates/NotesView.h"
#include "Updates/ReleaseNotes.h"
#include "Applications/PackageService.h"
#include "Language/Language.h"
#include "Welcome/WelcomeAssistant.h"
#include "Bluetooth/BluetoothMemory.h"
#include "Bluetooth/DevicePicture.h"
#include "Activity/ActivityController.h"
#include "Activity/NetworkReader.h"
#include "Appearance/AppearanceService.h"
#include "Authorization/Pinentry.h"
#include "Bar/BarController.h"
#include "Bar/VolumeView.h"
#include "Windows/WindowSpace.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Media/MediaSound.h"
#include "Notifications/NotificationHistory.h"
#include "Plugins/PluginService.h"
#include "Plugins/PluginView.h"
#include "Plugins/PluginWidgets.h"
#include "Services/CapsLock.h"
#include "Storage/StorageController.h"
#include "Player/PlayerController.h"
#include "Screenshots/MarkupView.h"
#include "ControlCenter/MixerView.h"
#include "ControlCenter/PanelContent.h"
#include "ControlCenter/SliderRow.h"
#include "Desktop/DesktopController.h"
#include "Display/BrightnessService.h"
#include "Display/NightLight.h"
#include "Calculator/CalculatorController.h"
#include "Editor/EditorController.h"
#include "Dock/DockController.h"
#include "Dock/DockItems.h"
#include "Files/Archives.h"
#include "Files/FileInfo.h"
#include "Files/FilesController.h"
#include "Images/ImageFile.h"
#include "Images/Orientation.h"
#include "Images/Pixels.h"
#include "Lock/FaceCheck.h"
#include "Lock/LockView.h"
#include "Lock/Password.h"
#include "Lock/SignIn.h"
#include "Menus/MenuController.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/ContextMenuConfiguration/ContextMenuConfiguration.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Charts/Chart.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Canvas/Canvas.h"
#include "Morphglass/Views/CalendarView/CalendarView.h"
#include "Morphglass/Views/Gauge/Gauge.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/ContentUnavailable/ContentUnavailableView.h"
#include "Morphglass/Views/ControlTile/ControlSlider.h"
#include "Morphglass/Views/FaceScanView/FaceScanView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ControlTile/ControlTile.h"
#include "Morphglass/Views/ListContent/ListContentView.h"
#include "Morphglass/Views/NowPlayingView/NowPlayingView.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TableView/TableView.h"
#include "Morphglass/Views/TableView/TableViewCell.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Applications/ApplicationIcon.h"
#include "Applications/ApplicationService.h"
#include "Privacy/CameraService.h"
#include "Screenshots/ShapeRecognizer.h"
#include "Screenshots/SoundTrack.h"
#include "Services/Kept.h"
#include "Settings/SettingsController.h"
#include "Settings/SettingsViews.h"
#include "Settings/Shortcuts.h"
#include "Status/WorkspacesView.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Status/Clock.h"
#include "Status/StatusIcons.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include "Morphglass/Views/WaveformView/WaveformView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/ScrollInput.h"
#include "Tests/Support/TestMediaPlayer.h"
#include "Viewer/ViewerController.h"
#include "Wallpaper/Wallpaper.h"
#include "Wallpaper/WallpaperView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Windows/ScreenList.h"
#include <SDL3/SDL.h>
#include <archive.h>
#include <archive_entry.h>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numbers>
#include <set>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <sys/stat.h>
#include <arpa/inet.h>
#include <thread>
#include <unistd.h>

namespace {
using namespace dewmorph;
using morphglass::testing::near;
using morphglass::testing::require;
using Stage = IslandView::Stage;

// Of the icon of a program.
StatusBar::Menu menuOf(uint32_t item) {
    return static_cast<StatusBar::Menu>(static_cast<uint32_t>(StatusBar::Menu::Program) + item);
}

// Someone at a computer.
struct Hands {
    morphglass::testing::ComponentScene scene;

    explicit Hands(lightmorph::Size size) : scene(size) {
        // As the kit's host has them, also for what is not in a window yet.
        auto traits = scene.scene->traitCollection();
        traits.userInterfaceIdiom = morphglass::UserInterfaceIdiom::Mac;
        traits.horizontalSizeClass = morphglass::UserInterfaceSizeClass::Regular;
        traits.preferredContentSizeCategory = morphglass::ContentSizeCategory::Large;
        traits.displayScale = 1;
        morphglass::Application::setBaseFallbackTraitCollection(traits);
        scene.scene->setTraitCollection(traits);
    }

    void hover(lightmorph::Point point, bool exited = false) {
        scene.scene->dispatchHover({point, exited, 0, scene.time});
        scene.advance(0.8);
    }

    void tap(const std::shared_ptr<morphglass::View> &view) {
        require(view != nullptr, "There is nothing to press");
        scene.tap(scene.centerOf(view));
        scene.advance(0.6);
    }

    // With the other button of the mouse.
    void ask(const std::shared_ptr<morphglass::View> &view) {
        require(view != nullptr, "There is nothing to press");
        askAt(scene.centerOf(view));
    }

    void askAt(lightmorph::Point point) {
        for (const auto phase : {morphglass::PointerPhase::Began, morphglass::PointerPhase::Ended}) {
            const bool isDown = phase == morphglass::PointerPhase::Began;
            scene.scene->sendEvent(
                morphglass::TouchesFrame{
                    .timestamp = scene.time,
                    .contacts =
                        {{.identifier = 7,
                          .phase = phase,
                          .location = point,
                          .kind = morphglass::PointerKind::Mouse}},
                    .buttonMask =
                        isDown ? morphglass::EventButtonMask::Secondary : morphglass::EventButtonMask::None
                }
            );
            scene.advance();
        }
        scene.advance(0.6);
    }

    void key(morphglass::Key key) {
        morphglass::KeyEvent event;
        event.key = key;
        event.pressed = true;
        scene.scene->dispatchKey(event);
        event.pressed = false;
        scene.scene->dispatchKey(event);
        scene.advance(0.6);
    }

    // For a bar, which looks at it between the two.
    void press(lightmorph::Point point) {
        morphglass::PointerEvent press;
        press.identifier = 1;
        press.kind = morphglass::PointerKind::Mouse;
        press.location = point;
        for (const auto phase : {morphglass::PointerPhase::Began, morphglass::PointerPhase::Ended}) {
            press.phase = phase;
            press.buttons = phase == morphglass::PointerPhase::Began ? 1 : 0;
            press.timestamp = scene.time;
            morphglass::testing::sendTouch(scene.scene, press);
            scene.advance();
        }
    }
};

std::shared_ptr<const morphglass::Image> plain(size_t width, size_t height, uint32_t color);

struct Desktop : Hands {
    std::vector<uint32_t> changedNodes;
    double changedVolume = -1;
    bool isSearching = false;
    bool isWatchingEnergy = false;
    std::string asked;
    std::vector<std::string> pluginEvents;
    // A plus each time that the timer rings, and a minus once it no longer does.
    std::string rings;
    Quiet kept;
    // Whether a menu was, when a command was asked for.
    bool wasOpen = false;
    double changedBrightness = -1;
    lightmorph::Rect input;
    lightmorph::Rect bannerInput;
    lightmorph::Rect thumbnailInput;
    std::function<void(bool isTaken)> dragEnded;
    ScreenshotService::Handler saved;
    ControlPlaces placed;
    ControlLayout layout;
    CenterLayout center;
    std::vector<std::string> recent;
    WallpaperActions::Found foundWallpapers;
    std::string loads;
    double loadedSide = 0;
    bool captures = false;
    bool isTall = false;
    bool isDockVeiled = false;
    int restingHeight = BarController::restingHeight;
    std::pair<int, int> edge{BarController::height, BarController::height};
    std::shared_ptr<const morphglass::Image> picture;
    std::vector<lightmorph::Rect> pictured;
    std::vector<DesktopWindow> windows{
        {.identifier = "front", .frame = {300, 200, 400, 300}, .cornerRadius = 10},
        {.identifier = "back", .frame = {500, 300, 600, 400}, .cornerRadius = 10}
    };
    Pointer pointer = Pointer::Arrow;
    CaptureOptions keptCapture;
    std::function<void(const std::filesystem::path &folder)> chooseFolder;
    std::optional<CaptureTarget> taken;
    Screenshot screenshot;
    lightmorph::Rect captureInput;
    lightmorph::Rect bubbleInput;
    lightmorph::Rect volumeInput;
    std::shared_ptr<BarController> bar;
    AudioState audio{AudioStream{{40}, "Speakers", {}, 0.5, false}, {}};

    explicit Desktop(double width = 1512, double height = BarController::panelHeight)
        : Hands({width, height}) {
        bar = std::make_shared<BarController>(
            [this](const auto &nodes, double volume) {
                changedNodes = nodes;
                changedVolume = volume;
            },
            MediaActions{
                .setPlaying = [this](
                                  const auto &player, bool playing
                              ) { asked = player + (playing ? " play" : " pause"); },
                .skip = [this](
                            const auto &player, bool forward
                        ) { asked = player + (forward ? " next" : " previous"); },
                .seek = [this](
                            const auto &player, double time
                        ) { asked = player + " " + std::to_string(std::lround(time)); },
                .setVolume = {}
            },
            StatusActions{
                .setPowerMode = [this](const auto &mode) { asked = "mode " + mode; },
                .setChargeLimited = [this](bool on) { asked = on ? "limit on" : "limit off"; },
                .setWiFi = [this](bool on) { asked = on ? "wifi on" : "wifi off"; },
                .scan = [this] { asked = "scan"; },
                .join = [this](
                            const auto &network, const auto &password
                        ) { asked = "join " + network + " " + password; },
                .leave = [this] { asked = "leave"; },
                .forget = [this](const auto &network) { asked = "forget " + network; },
                .setAddresses =
                    [this](const auto &wanted) {
                        asked = wanted.path + (wanted.isManual ? " manual " : " automatic ") +
                                wanted.address + " " + wanted.mask + " " + wanted.router + " " +
                                wanted.servers;
                    },
                .setBluetooth = [this](bool on) { asked = on ? "bluetooth on" : "bluetooth off"; },
                .setConnected = [this](
                                    const auto &device, bool connected
                                ) { asked = (connected ? "connect " : "disconnect ") + device; },
                .forgetDevice = [this](const auto &device) { asked = "forget device " + device; },
                .watchEnergy = [this](bool on) { isWatchingEnergy = on; },
                .search = [this](bool on) { isSearching = on; },
                .session =
                    [this](SessionAction action) {
                        asked = "session " + std::to_string(static_cast<int>(action));
                        wasOpen = status().openMenu().has_value();
                    },
                .window =
                    [this](WindowAction action) {
                        asked = "window " + std::to_string(static_cast<int>(action));
                        wasOpen = status().openMenu().has_value();
                    },
                .goToWorkspace = [this](const std::string &id) { asked = "workspace " + id; },
                .setBrightness = [this](double level) { changedBrightness = level; },
                .setVolume =
                    [this](const auto &nodes, double volume) {
                        changedNodes = nodes;
                        changedVolume = volume;
                    },
                .setOutput = [this](uint32_t node) { asked = "output " + std::to_string(node); },
                .setMuted = [this](
                                const auto &nodes, bool isMuted
                            ) { asked = (isMuted ? "mute " : "unmute ") + std::to_string(nodes.front()); },
                .media =
                    {.setPlaying = [this](
                                       const auto &player, bool playing
                                   ) { asked = player + (playing ? " play" : " pause"); },
                     .skip = [this](
                                 const auto &player, bool forward
                             ) { asked = player + (forward ? " next" : " previous"); },
                     .seek = {},
                     .setVolume = {}},
                .notifications =
                    {.open =
                         [this](const Notification &one) {
                             asked = "open " + std::to_string(one.id);
                             wasOpen = status().openMenu().has_value();
                         },
                     .invoke = [this](
                                   uint32_t id, const auto &action
                               ) { asked = "invoke " + std::to_string(id) + " " + action; },
                     .remove = [this](uint32_t id) { asked = "remove " + std::to_string(id); },
                     .expire = [this](uint32_t id) { asked = "expire " + std::to_string(id); },
                     .removeAll = [this] { asked = "remove all"; }},
                .tray =
                    {.open =
                         [this](uint32_t item) {
                             asked = "open " + std::to_string(item);
                             wasOpen = status().openMenu().has_value();
                         },
                     .show = [this](
                                 uint32_t item, int row
                             ) { asked = "show " + std::to_string(item) + " " + std::to_string(row); },
                     .choose =
                         [this](uint32_t item, int row) {
                             asked = "choose " + std::to_string(item) + " " + std::to_string(row);
                             wasOpen = status().openMenu().has_value();
                         }},
                .plugins =
                    {.click =
                         [this](const std::string &id) {
                             asked = "plugin-click " + id;
                             pluginEvents.push_back(asked);
                         },
                     .invoke =
                         [this](const std::string &id, const std::string &action, const std::string &value) {
                             asked = "plugin-invoke " + id + " " + action +
                                     (value.empty() ? "" : " " + value);
                             pluginEvents.push_back(asked);
                             wasOpen = status().openMenu().has_value();
                         },
                     .setPopoverOpen =
                         [this](const std::string &id, bool isOpen) {
                             asked = std::string(isOpen ? "popover-open " : "popover-close ") + id;
                             pluginEvents.push_back(asked);
                         },
                     .setEnabled =
                         [this](const std::string &id, bool isEnabled) {
                             asked = std::string(isEnabled ? "plugin-enable " : "plugin-disable ") + id;
                             pluginEvents.push_back(asked);
                         }},
                .setDark = [this](bool isDark) { asked = isDark ? "dark" : "light"; },
                .setNightShift = [this](bool on) { asked = on ? "night on" : "night off"; },
                .setDoNotDisturb = [this](const Quiet &quiet) { kept = quiet; },
                .capture =
                    {.findWindows = [this](const auto &, const auto &found) { found(windows); },
                     .point = [this](Pointer shown) { pointer = shown; },
                     .keep = [this](const CaptureOptions &options) { keptCapture = options; },
                     .chooseFolder =
                         [this](auto chosen) {
                             asked = "choose a folder";
                             chooseFolder = std::move(chosen);
                         },
                     .picture =
                         [this](const CaptureTarget &target, bool) {
                             taken = target;
                             wasOpen = bar->capture() != nullptr;
                             return picture;
                         },
                     .save =
                         [this](const Screenshot &one, auto handler) {
                             asked = "screenshot";
                             screenshot = one;
                             saved = std::move(handler);
                         },
                     .record =
                         [this](const CaptureTarget &target, const CaptureOptions &, auto handler) {
                             asked = "record";
                             taken = target;
                             saved = std::move(handler);
                         },
                     .stop = [this] { asked = "stop"; },
                     .open = [this](const auto &file) { asked = "open " + file.string(); },
                     .edit = [this](const auto &file) { asked = "edit " + file.string(); },
                     .showInFolder = [this](const auto &file) { asked = "show " + file.string(); },
                     .remove = [this](const auto &file) { asked = "remove " + file.string(); }},
                .placeControls =
                    [this](const ControlLayout &changed) {
                        layout = changed;
                        placed = changed.panels[0];
                    },
                .arrangeCenter = [this](const CenterLayout &changed) { center = changed; },
                .openApplication = [this](const auto &id) { asked = "application " + id; },
                .keepRecent = [this](const auto &ids) { recent = ids; },
                .veilDock = [this](bool isThere) { isDockVeiled = isThere; },
                .keepApplicationList = [this](bool isList) { asked = isList ? "as a list" : "as a grid"; },
                .authorize = [this](
                                 uint32_t request, const auto &password
                             ) { asked = "authorize " + std::to_string(request) + " " + password; },
                .refuseToAuthorize =
                    [this](uint32_t request) { asked = "do not authorize " + std::to_string(request); },
                .copy = [this](const auto &clipping) { asked = "copy " + *clipping.data; },
                .keys =
                    [] {
                        std::vector<KeyBinding> keys;
                        for (int index = 0; index < 20; ++index) {
                            keys.push_back(
                                {"Super + " + std::to_string(index), "Does " + std::to_string(index)}
                            );
                        }
                        return keys;
                    },
                .wallpapers =
                    {.find = [this](auto found) { foundWallpapers = std::move(found); },
                     .prepare = [this](const auto &file) { asked = "prepare " + file.string(); },
                     .load =
                         [this](const auto &file, double side, auto loaded) {
                             loads += file.string() + " ";
                             loadedSide = side;
                             loaded(plain(32, 18, 0xff0000ff));
                         },
                     .show = [this](const auto &file) { asked = "show " + file.string(); },
                     .end = [this] { asked = "end"; }},
                .ring = [this](bool isOn) { rings += isOn ? '+' : '-'; },
                .openDrive = [this](const auto &drive) { asked = "open " + drive; },
                .ejectDrive = [this](const auto &drive) { asked = "eject " + drive; },
                .drag =
                    [this](const ShelfItem &item, auto ended) {
                        asked = "drag " + item.name;
                        dragEnded = std::move(ended);
                        return true;
                    },
                .load =
                    [](ShelfItem item, auto loaded) {
                        item.picture = item.isPicture() ? plain(32, 18, 0xff0000ff) : nullptr;
                        loaded(std::move(item));
                    },
                .openUri = [this](const auto &uri) { asked = "open " + uri; },
                .showCall = [this](const Call &call) { asked = "call " + call.program; }
            },
            [this](const std::vector<lightmorph::Rect> &parts) {
                input = parts[0];
                bannerInput = parts[1];
                thumbnailInput = parts[2];
                captureInput = parts[3];
                bubbleInput = parts[4];
                volumeInput = parts[5];
            },
            StatusBar::Room{
                .capture = [this](bool on) { captures = on; },
                .grow = [this](bool on) { isTall = on; },
                .edge = [this](int reserved, int taken) { edge = {reserved, taken}; },
                .picture =
                    [this](lightmorph::Rect part) {
                        pictured.push_back(part);
                        return picture;
                    },
                .behind =
                    [this](lightmorph::Rect part) {
                        pictured.push_back(part);
                        return picture;
                    },
                .fit = [this](int height) { restingHeight = height; }
            }
        );
        scene.window->setRootViewController(bar);
        island().setTime([this] { return scene.time; });
        scene.advance();
    }

    IslandView &island() const {
        return *bar->island();
    }

    void show(double seconds = 0.8) {
        bar->setAudio(audio);
        scene.advance(seconds);
    }

    StatusBar &status() const {
        return *bar->status();
    }

    void requireMenu(std::optional<StatusBar::Menu> menu, const std::string &when) const {
        require(status().openMenu() == menu, "Another menu is open " + when);
        require(
            captures == menu.has_value() && isTall == menu.has_value(), "The panel is left behind " + when
        );
        require((status().menu() != nullptr) == menu.has_value(), "A menu stays " + when);
        if (menu) {
            const auto shown = status().menu()->view();
            const auto origin = *shown->convertPointToView({}, bar->view());
            const auto frame = shown->bounds().size;
            const auto size = bar->view()->bounds().size;
            require(
                origin.x >= 6 && origin.x + frame.width <= size.width - 6 &&
                    origin.y >= BarController::height && origin.y + frame.height <= size.height &&
                    frame.width == 308,
                "The menu is out of its place " + when + ": " + std::to_string(origin.x) + ", " +
                    std::to_string(origin.y) + ", " + std::to_string(frame.width) + " x " +
                    std::to_string(frame.height)
            );
        }
    }

    // A step of a mouse's.
    void wheel(lightmorph::Point point, lightmorph::Point distance) {
        for (const auto phase : {morphglass::InputPhase::Began, morphglass::InputPhase::Ended}) {
            const bool moves = phase == morphglass::InputPhase::Began;
            scene.scene->dispatchScroll(
                morphglass::testing::wheelScroll(
                    point, moves ? distance : lightmorph::Point{}, scene.time, phase
                )
            );
            scene.advance();
        }
        scene.advance(0.8);
    }

    void requireIsland(Stage stage, double width, double height, const std::string &when) const {
        // Without what it grows under the pointer.
        const auto size = island().bounds().size;
        const auto center = island().center();
        const lightmorph::Rect frame{
            center.x - size.width / 2, center.y - size.height / 2, size.width, size.height
        };
        require(
            island().stage() == stage && near(frame.size.width, width, 0.5) &&
                near(frame.size.height, height, 0.5),
            "The island is not as it should be " + when + ": " + std::to_string(frame.size.width) + " x " +
                std::to_string(frame.size.height)
        );
        require(
            near(frame.origin.x * 2 + frame.size.width, bar->view()->bounds().size.width, 0.5) &&
                near(frame.origin.y, 4, 0.5),
            "The island is out of its place " + when
        );
        require(
            near(input.size.width, width) && near(input.size.height, height), "The pointer is missed " + when
        );
    }
};

void rest() {
    for (const double width : {800.0, 1265.0, 1512.0, 2560.0, 3840.0}) {
        const Desktop desktop(width);
        desktop.requireIsland(Stage::Rest, 124, 30, "at rest");
    }

    Desktop desktop;
    const double middle = desktop.bar->view()->bounds().size.width / 2;
    desktop.hover({middle, 19});
    desktop.scene.advance(1);
    require(near(desktop.island().frame().size.width, 124 * 1.06, 0.5), "It does not grow under the pointer");
    desktop.requireIsland(Stage::Rest, 124, 30, "under the pointer");
    desktop.hover({middle, 400}, true);
    desktop.scene.advance(1);
    require(near(desktop.island().frame().size.width, 124, 0.5), "It stays larger without the pointer");
}

// It comes to the left edge when the volume changes, not when it is learned, and goes away on its own. The
// island has nothing to do with it.
void volume() {
    Desktop desktop(1512, 900);
    desktop.show();
    const auto &view = desktop.bar->volume();
    require(!view, "The volume is there before a change");
    desktop.audio.output->volume = 0.55;
    desktop.show();
    desktop.requireIsland(Stage::Rest, 124, 30, "after a change");
    require(view && near(view->slider()->value(), 0.55), "It does not show the volume");
    const auto frame = view->frame();
    require(
        near(frame.origin.x, 16, 0.5) && frame.size.width < frame.size.height &&
            near(frame.origin.y + frame.size.height / 2, desktop.bar->view()->bounds().size.height / 2, 0.5),
        "The volume is not at the middle of the left edge: " + std::to_string(frame.origin.x) + ", " +
            std::to_string(frame.origin.y) + " of " +
            std::to_string(desktop.bar->view()->bounds().size.height)
    );
    require(desktop.volumeInput == frame, "The pointer goes through the volume");
    // Another change keeps it there.
    desktop.audio.output->muted = true;
    desktop.show(1.2);
    require(view && view->slider()->value() == 0, "It does not show that it is muted");
    desktop.audio.output->muted = false;
    desktop.show(1);

    // It is dragged, and stays while it is under the pointer.
    const auto middle = desktop.scene.centerOf(view);
    desktop.hover(middle);
    desktop.press({middle.x, middle.y + 40});
    desktop.scene.advance(3);
    require(view != nullptr, "It goes away from under the pointer");
    desktop.hover({}, true);
    desktop.scene.advance(3);
    require(!view && desktop.volumeInput.size.width == 0, "The volume does not go away");

    // Another output, and none.
    desktop.audio.output = AudioStream{{50}, "Headphones", {}, 0.2, false};
    desktop.show();
    require(!view, "It comes for another output");
    desktop.audio.output->volume = 0.3;
    desktop.show();
    desktop.audio.output.reset();
    desktop.show(3);
    require(!view, "It stays without an output");
}

// While it opens and closes, what it shows keeps its place in it.
void movement() {
    Desktop desktop;
    desktop.show();
    desktop.island().showLight(0.6);
    for (int step = 0; step < 180; ++step) {
        desktop.scene.advance();
        const auto frame = desktop.island().frame();
        const auto bar = desktop.scene.centerOf(desktop.island().light()->slider());
        const double scale = frame.size.width / 228;
        require(
            near(bar.x - frame.origin.x, 95 * scale, 0.1) && near(bar.y - frame.origin.y, 22 * scale, 0.1),
            "The light is out of its place in step " + std::to_string(step)
        );
    }
    desktop.requireIsland(Stage::Rest, 124, 30, "after it opened and closed");
}

MediaItem song(std::string player, bool playing = true) {
    MediaItem item;
    item.title = "Song of " + player;
    item.artist = "Artist";
    item.player = std::move(player);
    item.playing = playing;
    item.recent = playing;
    item.duration = 200;
    item.position = 50;
    item.canSeek = item.canGoNext = true;
    return item;
}

// What the waveform shows is what sounds.
void soundLevels() {
    constexpr double rate = 48000;
    const auto hear = [](SoundLevels &levels, double hertz, double strength, double seconds) {
        std::vector<float> samples(1024);
        for (size_t start = 0; static_cast<double>(start) < seconds * rate; start += samples.size()) {
            for (size_t index = 0; index < samples.size(); ++index) {
                const double time = static_cast<double>(start + index) / rate;
                samples[index] = static_cast<float>(strength * std::sin(2 * std::numbers::pi * hertz * time));
            }
            levels.add(samples, rate);
        }
        return levels.levels();
    };
    const std::array<double, SoundLevels::bandCount> tones{80, 200, 500, 1200, 3000, 7000};
    SoundLevels smooth;
    require(hear(smooth, 500, 0.5, 0.02)[2] < 0.5, "A bar jumps");
    require(hear(smooth, 500, 0.5, 0.3)[2] > 0.9, "A bar is slow to rise");
    for (size_t band = 0; band < tones.size(); ++band) {
        SoundLevels levels;
        const auto heard = hear(levels, tones[band], 0.5, 1);
        for (size_t index = 0; index < heard.size(); ++index) {
            require(
                index == band ? heard[index] > 0.9 : heard[index] < heard[band],
                "A tone is not in its bar: " + std::to_string(band) + ", " + std::to_string(heard[index])
            );
        }
    }
    SoundLevels levels;
    require(hear(levels, 500, 0.01, 1)[2] > 0.9, "What is played low is not seen");
    require(hear(levels, 500, 0, 1)[2] < 0.01, "The silence moves the bars");
    SoundLevels noise;
    require(hear(noise, 500, 1e-5, 1)[2] < 0.01, "What nobody hears moves the bars");
}

// It is of the song or the video, and never of a call.
void soundsOfPlayers() {
    MediaItem item;
    item.process = 100;
    item.iconNames = {"org.mozilla.firefox", "Mozilla Firefox"};
    item.title = "A video";
    const AudioPlayback video{
        .node = 1, .order = 1, .processes = {130, 100, 2}, .title = "A video - YouTube", .isRunning = true
    };
    const AudioPlayback other{
        .node = 2, .order = 2, .processes = {200}, .names = {"Discord"}, .isRunning = true
    };
    AudioPlayback call{
        .node = 3, .order = 3, .processes = {130, 100}, .role = "Communication", .isRunning = true
    };
    require(soundOf(item, {video, other, call}) == 1, "It hears a call, or another program");
    require(!soundOf(item, {other, call}), "Without a video it hears something else");
    call.role.clear();
    require(soundOf(item, {video, call}) == 1, "It does not know a video by its name");
    item.title = "Something else";
    require(soundOf(item, {video, call}) == 3, "It does not take the last one that began");
    AudioPlayback paused = video;
    paused.isRunning = false;
    require(!soundOf(item, {paused}), "It hears one that is paused");
    const AudioPlayback sandboxed{.node = 4, .processes = {300}, .names = {"Firefox"}, .isRunning = true};
    require(soundOf(item, {sandboxed, other}) == 4, "It does not know one in a sandbox by its name");
}

// Those with a symbol, whose words come from the compositor.
void keysWithSymbols() {
    Desktop desktop;
    desktop.audio.input = AudioStream{{80}, "Microphone", {}, 1, false};
    const auto hear = [&](const char *word) {
        desktop.asked.clear();
        desktop.changedVolume = desktop.changedBrightness = -1;
        desktop.bar->hear(word);
        desktop.scene.advance(0.8);
    };
    for (const char *word : {"volume-up", "mute", "mute-microphone", "brightness-up", "play", "next"}) {
        hear(word);
        require(
            desktop.asked.empty() && desktop.changedVolume == -1 && desktop.changedBrightness == -1,
            std::string("There is nothing to change with ") + word
        );
    }
    const auto sound = [&] {
        desktop.status().setAudio(desktop.audio);
        desktop.show();
    };
    sound();
    hear("volume-up");
    require(near(desktop.changedVolume, 9.0 / 16) && desktop.changedNodes.front() == 40, "It is not louder");
    require(desktop.bar->volume() != nullptr, "The key of the volume does not show it");
    hear("mute");
    require(desktop.asked == "mute 40", "It is not muted: " + desktop.asked);
    desktop.audio.output->muted = true;
    sound();
    hear("mute");
    require(desktop.asked == "unmute 40", "It stays muted: " + desktop.asked);
    hear("volume-down");
    require(near(desktop.changedVolume, 7.0 / 16), "It forgets the volume from before it was muted");
    desktop.audio.output->volume = 1.4;
    sound();
    hear("volume-up");
    require(desktop.changedVolume == 1, "It goes over the most");

    hear("mute-microphone");
    require(desktop.asked == "mute 80", "The microphone stays on: " + desktop.asked);
    desktop.audio.input->muted = true;
    sound();
    desktop.requireIsland(Stage::Notice, 228, 44, "after the microphone is muted");
    require(desktop.island().notice() == "Microphone Off", "It says something else of the microphone");
    desktop.scene.advance(2.5);
    desktop.requireIsland(Stage::Rest, 124, 30, "a while after a notice");

    desktop.status().setBrightness(0.5);
    hear("brightness-down");
    require(near(desktop.changedBrightness, 7.0 / 16), "The screen does not get darker");
    desktop.requireIsland(Stage::Light, 228, 44, "after the key of the light");
    require(near(desktop.island().light()->slider()->value(), 7.0 / 16), "It does not show the light");
    desktop.island().showNotice("textformat", "Caps Lock On");
    desktop.scene.advance(0.8);
    require(near(desktop.island().light()->alpha(), 0), "The light is under the notice");

    // Once at each level, and again after it charges.
    const auto lowers = [&](double level, bool isPluggedIn = false) {
        desktop.island().showNotice("textformat", "Before");
        desktop.bar->setBattery({.isPresent = true, .level = level, .isPluggedIn = isPluggedIn});
        return desktop.island().notice();
    };
    require(lowers(0.21) == "Before" && lowers(0.2) == "Low Battery 20%", "It does not tell of the battery");
    require(lowers(0.19) == "Before" && lowers(0.04) == "Low Battery 4%", "It tells too much of the battery");
    require(
        lowers(0.05) == "Before" && lowers(0.05, true) == "Plugged In 5%", "It does not tell that it charges"
    );
    require(lowers(0.06, true) == "Before", "It tells again of one that charges");

    // The same colors wherever a battery is drawn.
    const BatteryState low{.isPresent = true, .level = 0.1};
    BatteryState held = low;
    held.isPluggedIn = true;
    BatteryState charges = held;
    charges.isCharging = true;
    BatteryState saves = charges;
    saves.mode = "power-saver";
    using morphglass::UserInterfaceStyle;
    const auto colorOver = [&](const BatteryState &state, UserInterfaceStyle style) {
        morphglass::TraitCollection traits;
        traits.userInterfaceStyle = style;
        return batteryColor(state).resolvedColor(traits);
    };
    require(
        batteryColor(low) == morphglass::Color::systemRed() &&
            colorOver(held, UserInterfaceStyle::Dark) == morphglass::Color::white() &&
            colorOver(held, UserInterfaceStyle::Light) == morphglass::Color::black() &&
            colorOver(charges, UserInterfaceStyle::Dark) == morphglass::Color::white() &&
            batteryColor(saves) == morphglass::Color::systemYellow(),
        "The battery has the color of something else"
    );
    require(lowers(0.09) == "Low Battery 9%", "It does not tell again");

    desktop.bar->status()->setMedia({song("music")});
    hear("play");
    require(desktop.asked == "music pause", "The song goes on: " + desktop.asked);
    hear("previous");
    require(desktop.asked == "music previous", "It is not the song before: " + desktop.asked);
}

// What is told once, when it changes and not when it is learned.
void notices() {
    Desktop desktop;
    const auto after = [&](const auto &change) {
        desktop.island().showNotice("textformat", "Before");
        change();
        return desktop.island().notice();
    };
    const auto plug = [&](bool isPluggedIn) {
        return after([&] {
            desktop.bar->setBattery({.isPresent = true, .level = 0.5, .isPluggedIn = isPluggedIn});
        });
    };
    require(plug(true) == "Before", "It tells of a charger that was there");
    require(plug(false) == "Before", "It tells of one that is taken out");
    require(plug(true) == "Plugged In 50%", "It does not tell of the charger");

    const auto quiet = [&](const Quiet &value) {
        return after([&] { desktop.bar->setDoNotDisturb(value); });
    };
    const Quiet until = std::chrono::local_seconds::max();
    require(quiet({}) == "Before", "It tells of what is learned at first");
    require(quiet(until) == "Do Not Disturb On" && quiet(until) == "Before", "It does not tell of the quiet");
    require(quiet({}) == "Do Not Disturb Off", "It does not tell that the quiet is over");

    desktop.scene.advance(2.5);
    desktop.requireIsland(Stage::Rest, 124, 30, "after the notices");
}

// In the pill while it lasts, and open while it rings.
void timer() {
    using State = ActivityView::State;
    Desktop desktop;
    IslandView &island = desktop.island();
    const auto press = [&](size_t index) {
        const auto buttons = island.timer()->buttons();
        require(index < buttons.size(), "The timer does not have its buttons");
        desktop.tap(buttons[index]);
    };
    const auto requireState = [&](State state, const std::string &time, const std::string &when) {
        require(
            island.timer()->state() == state && island.timer()->time() == time,
            "The timer is not as it should be " + when + ": " + island.timer()->time()
        );
    };
    require(
        passingText(5) == "0:05" && passingText(600) == "10:00" && passingText(3905) == "1:05:05",
        "The time is written in another way"
    );

    desktop.hover({756, 19});
    desktop.bar->hear("timer");
    desktop.scene.advance(0.8);
    desktop.requireIsland(Stage::ActivityCard, 326, 84, "when it is asked for");
    require(island.timer()->buttons().size() == 3, "There are other times to choose");
    desktop.scene.advance(3);
    desktop.requireIsland(Stage::ActivityCard, 326, 84, "under the pointer");
    press(0);
    desktop.scene.advance(1.5);
    requireState(State::Running, "4:58", "after two seconds");
    desktop.requireIsland(Stage::Activity, 168, 30, "once a time is chosen");
    desktop.hover({}, true);
    require(island.timer()->mode() == ActivityView::Mode::Pill, "The pill does not have the timer");

    desktop.scene.tap({756, 19});
    desktop.scene.advance(0.8);
    press(0);
    const std::string left = island.timer()->time();
    desktop.scene.advance(5);
    requireState(State::Paused, left, "while it is paused");
    desktop.requireIsland(Stage::Activity, 168, 30, "while it is paused");
    desktop.scene.tap({756, 19});
    desktop.scene.advance(0.8);
    press(0);
    require(island.timer()->state() == State::Running, "It does not go on");
    desktop.scene.advance(2);
    desktop.scene.tap({756, 19});
    desktop.scene.advance(0.8);
    press(1);
    require(island.timer()->state() == State::Idle && desktop.rings.empty(), "It does not stop");
    desktop.scene.advance(2);
    desktop.requireIsland(Stage::Rest, 124, 30, "after it is stopped");

    // It opens by itself, and stays, also after a notice.
    island.startTimer(3);
    desktop.scene.advance(2.5);
    requireState(State::Running, "0:01", "before it ends");
    desktop.scene.advance(1.5);
    requireState(State::Done, "0:00", "when it ends");
    desktop.requireIsland(Stage::ActivityCard, 326, 84, "when it ends");
    require(desktop.rings == "+", "It does not ring once: " + desktop.rings);
    island.showNotice("textformat", "Caps Lock On");
    desktop.scene.advance(3);
    desktop.requireIsland(Stage::ActivityCard, 326, 84, "after a notice");
    desktop.scene.advance(4);
    require(desktop.rings == "++", "It does not ring again: " + desktop.rings);
    press(0);
    requireState(State::Running, "0:03", "when it is repeated");
    require(desktop.rings == "++-", "It goes on ringing: " + desktop.rings);

    // Nobody hears it.
    desktop.scene.advance(4);
    require(island.timer()->state() == State::Done, "The second one does not end");
    desktop.scene.advance(62);
    require(island.timer()->state() == State::Idle && desktop.rings.ends_with("+-"), "It rings forever");
    desktop.requireIsland(Stage::Rest, 124, 30, "after it rang for a minute");
}

// The header that hides itself comes with the pointer, with a menu and with what the island has to tell.
void hidingHeader() {
    constexpr int whole = BarController::height;
    Desktop desktop(1512, 900);
    desktop.picture = plain(1512, 38, 0xff204060);
    const auto top = [&](const morphglass::View &view) {
        return view.convertPointToView({}, desktop.bar->view())->y;
    };
    const auto expect = [&](bool isShown, const std::string &when) {
        const bool isThere = top(desktop.status()) == 0 && top(desktop.island()) > 0;
        const bool isAway = top(desktop.status()) == -whole && top(desktop.island()) < 0;
        require(
            desktop.bar->isHeaderShown() == isShown && (isShown ? isThere : isAway) &&
                desktop.edge == std::pair(0, isShown ? whole : 1),
            "The header is not " + std::string(isShown ? "there " : "away ") + when
        );
    };
    desktop.bar->setHidesHeader(true);
    desktop.scene.advance(1);
    expect(false, "when it hides itself");
    desktop.hover({400, 0});
    expect(true, "with the pointer at the edge");
    desktop.hover({400, 30});
    expect(true, "with the pointer in it");
    desktop.scene.scene->dispatchHover({{400, 200}, false, 0, desktop.scene.time});
    desktop.scene.advance(0.2);
    desktop.hover({400, 20});
    expect(true, "when the pointer comes back");
    desktop.hover({400, 200});
    desktop.scene.advance(0.5);
    expect(false, "without the pointer");
    require(
        morphglass::testing::all<morphglass::VisualEffectView>(desktop.bar->view()).empty(),
        "What is behind the header stays"
    );

    desktop.bar->hear("controls");
    desktop.scene.advance(1);
    expect(true, "with a menu");
    desktop.bar->hear("controls");
    desktop.scene.advance(1);
    expect(false, "after a menu");

    desktop.show();
    desktop.audio.output->volume = 0.6;
    desktop.show(0.5);
    require(
        desktop.bar->volume() && !desktop.bar->isHeaderShown(),
        "The volume is not seen without the header"
    );
    desktop.scene.advance(5);
    expect(false, "after the volume");

    desktop.bar->setHidesHeader(false);
    desktop.scene.advance(1);
    require(
        top(desktop.status()) == 0 && desktop.edge == std::pair(whole, whole),
        "It does not come back for good"
    );

    const auto hasBackground = [&] {
        const auto first = desktop.bar->view()->subviews().front();
        return first.get() != &desktop.status() && first->frame() == desktop.status().frame() &&
               first->backgroundColor().components(first->traitCollection()).alpha == 1;
    };
    require(!hasBackground(), "The header has a background that nobody asked for");
    desktop.bar->setHeaderBackground(true);
    desktop.scene.advance(1);
    require(hasBackground(), "The header has no background");
    desktop.bar->setHeaderBackground(false);
    desktop.scene.advance(1);
    require(!hasBackground(), "The background of the header stays");
}

// The pill that has nothing opens into the search, which goes back to it.
void searchInIsland() {
    using Key = morphglass::Key;
    require(
        typedSeconds("15 min") == 900 && typedSeconds("1h 30m") == 5400 &&
            typedSeconds(" 45 segundos ") == 45 && typedSeconds("2 HORAS") == 7200,
        "A time is not understood"
    );
    for (const char *text :
         {"", "15", "min", "5 minecraft", "30 m 1 h", "5 m 5 m", "25 h", "0 min", "99999999999 s"}) {
        require(!typedSeconds(text), "This is not a time: " + std::string(text));
    }

    Desktop desktop(1512, 900);
    IslandView &island = desktop.island();
    desktop.bar->setApplications({{.id = "A", .name = "Files"}, {.id = "B", .name = "Firefox"}});
    const auto launcher = [&]() -> LauncherView & {
        require(desktop.bar->launcher() != nullptr, "The search is not there");
        return *desktop.bar->launcher();
    };
    const auto press = [&] {
        desktop.scene.tap({756, 19});
        desktop.scene.advance(0.8);
    };
    const auto type = [&](const char *text) {
        morphglass::testing::all<morphglass::TextField>(desktop.bar->launcher()).front()->insertText(text);
        desktop.scene.advance(0.8);
    };
    const auto pill = island.frame();
    press();
    const auto field = launcher().panel()->frame();
    require(
        launcher().isOfIsland() && near(field.origin.y, pill.origin.y) && near(field.size.height, 44) &&
            near(field.origin.x + field.size.width / 2, 756) && desktop.captures,
        "The field does not come out of the island"
    );
    type("fi");
    require(launcher().shown() == std::vector<std::string>{"A", "B"}, "It does not find");
    const auto list = launcher().panel()->frame();
    require(
        near(list.origin.y, field.origin.y) && list.size.height > 100 && list.size.height < 200,
        "The list does not hang from the field"
    );
    for (const auto &kind : launcher().kindButtons()) {
        require(kind->isHidden(), "The island has the kinds");
    }
    // All of it is drawn smaller, which the kit takes for a part that is out of sight.
    for (const auto &scroll : morphglass::testing::all<morphglass::ScrollView>(launcher().panel())) {
        const double unseen =
            scroll->automaticallyAdjustsScrollIndicatorInsets() ? scroll->safeAreaInsets().right : 0;
        require(
            unseen + scroll->verticalScrollIndicatorInsets().right < 10,
            "The indicator of the list is not at its edge"
        );
    }
    type("zz");
    require(
        near(launcher().panel()->frame().size.height, field.size.height) &&
            launcher().completion()->text() == " — No Results" && !launcher().completion()->isHidden(),
        "It opens for nothing"
    );
    desktop.key(Key::Escape);
    require(launcher().shown().empty(), "Escape does not forget what was typed");
    desktop.key(Key::Escape);
    desktop.scene.advance(0.8);
    require(!desktop.bar->launcher() && !desktop.captures && !desktop.isTall, "Escape does not close it");
    desktop.requireIsland(Stage::Rest, 124, 30, "after the search");

    // A time that is typed.
    press();
    type("1h 5 min");
    require(
        launcher().completion()->text() == " — Start Timer", "It says " + launcher().completion()->text()
    );
    desktop.key(Key::Return);
    desktop.scene.advance(1);
    require(
        !desktop.bar->launcher() && island.timer()->state() == ActivityView::State::Running &&
            island.timer()->time().starts_with("1:04:"),
        "The timer does not start: " + island.timer()->time()
    );
    desktop.requireIsland(Stage::Activity, 168, 30, "with the timer");
    // It has something now, which is what opens.
    press();
    require(!desktop.bar->launcher() && island.stage() == Stage::ActivityCard, "The timer does not open");
}

// With its word, and all of it with the keys.
void timerWithKeys() {
    using Key = morphglass::Key;
    Desktop desktop(1512, 900);
    IslandView &island = desktop.island();
    const auto say = [&](const char *word) {
        desktop.bar->hear(word);
        desktop.scene.advance(0.8);
    };
    const auto requireOpen = [&](bool isOpen, const std::string &when) {
        require(
            island.isSummoned() == isOpen && desktop.captures == isOpen && desktop.isTall == isOpen &&
                (island.stage() == Stage::ActivityCard) == isOpen,
            "The keyboard is not where it should be " + when
        );
    };
    say("timer");
    requireOpen(true, "after the word");
    desktop.scene.advance(3);
    requireOpen(true, "a while after the word");
    say("timer");
    requireOpen(false, "after the word again");
    say("timer");
    desktop.key(Key::Escape);
    requireOpen(false, "after Escape");
    say("timer");
    desktop.scene.tap({200, 600});
    desktop.scene.advance(0.8);
    requireOpen(false, "after a press elsewhere");

    say("timer");
    desktop.key(Key::Tab);
    desktop.key(Key::Space);
    require(
        island.timer()->state() == ActivityView::State::Running && island.timer()->time().starts_with("15:"),
        "The second one is not chosen: " + island.timer()->time()
    );
    require(!island.isSummoned() && !desktop.captures, "It keeps the keyboard once it is chosen");
    desktop.scene.advance(2);
    desktop.requireIsland(Stage::Activity, 168, 30, "after it is chosen with the keys");

    // From a menu, and to the launcher.
    desktop.tap(desktop.status().icon(StatusBar::Menu::System));
    say("timer");
    desktop.scene.advance(0.8);
    require(!desktop.status().openMenu(), "The menu is still there");
    requireOpen(true, "after a menu");
    say("search");
    require(
        desktop.bar->launcher() && !island.isSummoned() && desktop.captures && desktop.isTall,
        "The launcher does not take its place"
    );
}

// A disk opens the island when it is plugged in, and is in the circle until it can be taken away.
void drives() {
    using Key = morphglass::Key;
    Desktop desktop(1512, 900);
    IslandView &island = desktop.island();
    const Drive old{.path = "/old", .name = "Backups", .size = 2'000'000'000'000};
    Drive stick{.path = "/stick", .name = "KINGSTON", .size = 32'000'000'000};
    const auto set = [&](const std::vector<Drive> &all) {
        island.setDrives(all);
        desktop.scene.advance(0.8);
    };
    set({old});
    desktop.requireIsland(Stage::Rest, 124, 30, "with a disk that was already there");
    require(island.bubbleActivity() == island.drives()[0], "The disk is not in the circle");

    set({old, stick});
    desktop.requireIsland(Stage::ActivityCard, 326, 84, "when a disk is plugged in");
    const auto view = island.drives().at(0);
    require(view->mode() == ActivityView::Mode::Card && view->buttons().size() == 2, "Its card is not there");
    desktop.scene.advance(3);
    desktop.requireIsland(Stage::ActivityCard, 326, 84, "while the hand comes");
    desktop.scene.advance(4);
    desktop.requireIsland(Stage::Rest, 124, 30, "a while after it is plugged in");
    set({stick});
    require(island.bubbleActivity() == view, "The circle keeps the one that is gone");

    desktop.scene.tap(desktop.scene.centerOf(island.bubble()));
    desktop.scene.advance(0.8);
    desktop.tap(view->buttons()[0]);
    require(desktop.asked == "open /stick", "Its files do not open: " + desktop.asked);
    desktop.scene.advance(0.8);
    desktop.requireIsland(Stage::Rest, 124, 30, "after its files open");

    // It cannot be asked for twice, and says when it is done.
    desktop.bar->hear("disk");
    desktop.scene.advance(0.8);
    require(island.isSummoned() && desktop.captures, "The word does not open it");
    desktop.key(Key::Tab);
    desktop.key(Key::Space);
    require(desktop.asked == "eject /stick", "It is not ejected: " + desktop.asked);
    stick.isEjecting = true;
    set({stick});
    require(view->buttons().empty() && view->time() == "Ejecting…", "It does not say that it is on its way");
    stick.isEjecting = false;
    set({stick});
    island.showEjected(false);
    require(island.notice() == "Disk in Use" && view->buttons().size() == 2, "It cannot be tried again");
    set({});
    island.showEjected(true);
    desktop.scene.advance(0.8);
    desktop.requireIsland(Stage::Notice, 228, 44, "when it can be taken away");
    require(island.notice() == "Safe to Remove" && !desktop.captures, "It does not say so");
    desktop.scene.advance(3);
    desktop.requireIsland(Stage::Rest, 124, 30, "without disks");
    require(!island.bubbleActivity(), "The circle stays without a disk");

    // The song stays in the pill, and the player open.
    island.setMedia({song("music")});
    desktop.scene.advance(0.8);
    desktop.scene.tap({756, 19});
    desktop.scene.advance(0.8);
    desktop.hover({756, 19});
    set({stick});
    require(island.stage() == Stage::Card, "The disk takes the place of what the user opened");
}

// What is dropped on the island stays in it until it is dragged to another place.
void shelf() {
    const auto photo = ShelfItem::ofFile("/tmp/A photo.png");
    const auto link = ShelfItem::ofText("https://example.com/a\n");
    const auto text = ShelfItem::ofText("  two\nhttps://lines.com");
    require(
        photo.isPicture() && photo.uri == "file:///tmp/A%20photo.png" && photo.file() == "/tmp/A photo.png",
        "A photo is not one"
    );
    require(link.uri == "https://example.com/a" && link.name == "example.com/a", "A link is not one");
    require(text.uri.empty() && text.name == "two" && link.file().empty(), "A text is taken for a link");

    Desktop desktop(1512, 900);
    IslandView &island = desktop.island();
    BarController &bar = *desktop.bar;
    const auto wait = [&](double seconds = 0.8) { desktop.scene.advance(seconds); };
    bar.setDragged(lightmorph::Point{300, 20}, {});
    wait(5);
    desktop.requireIsland(Stage::Notice, 228, 44, "while something is dragged over the bar");
    require(island.notice() == "Add to the Island", "It does not say what it does");
    bar.setDragged(lightmorph::Point{300, 20}, {photo});
    require(island.notice() == "Add Photo", "It does not say that it is a photo: " + island.notice());
    bar.setDragged(lightmorph::Point{300, 400}, {photo});
    wait();
    desktop.requireIsland(Stage::Rest, 124, 30, "once it is far from the bar");
    bar.drop({photo});
    require(island.shelved().empty(), "It takes what was dropped elsewhere");

    const auto drop = [&](const ShelfItem &item) {
        bar.setDragged(lightmorph::Point{756, 20}, {item});
        bar.drop({item});
        wait(2);
    };
    drop(photo);
    drop(photo);
    require(island.shelved().size() == 1 && island.stage() == Stage::Activity, "It is not there once");
    desktop.scene.tap({756, 19});
    wait();
    desktop.requireIsland(Stage::ActivityCard, 326, 84, "when it is pressed");

    // A drag takes one away once someone has it, and not before.
    const auto &view = island.shelf();
    const auto drag = [&](size_t index) {
        const auto place = desktop.scene.centerOf(view->buttons()[index]);
        desktop.scene.drag(place, {place.x, place.y + 60});
        wait(0.1);
    };
    drag(0);
    require(desktop.asked == "drag A photo.png", "It cannot be dragged: " + desktop.asked);
    desktop.dragEnded(false);
    require(island.shelved().size() == 1, "It is lost when nobody takes it");
    bar.hear("shelf");
    wait();
    require(island.isSummoned() && view->mode() == ActivityView::Mode::Card, "The word does not open it");
    drag(0);
    bar.setDragged(lightmorph::Point{756, 20}, {photo});
    bar.drop({photo});
    desktop.dragEnded(true);
    require(island.shelved().size() == 1, "It is lost when it comes back");
    drop(link);
    drop(text);
    drop(ShelfItem::ofFile("/tmp/notes.pdf"));
    bar.hear("shelf");
    wait();
    desktop.requireIsland(Stage::ActivityCard, 326, 148, "with a second row");
    desktop.tap(view->buttons()[1]);
    require(desktop.asked == "open https://example.com/a", "The link does not open: " + desktop.asked);
    bar.hear("shelf");
    wait();
    drag(0);
    desktop.dragEnded(true);
    require(island.shelved().size() == 3, "It stays after it is taken");
    bar.hear("shelf");
    wait();
    desktop.tap(view->buttons().back());
    wait();
    require(island.shelved().empty() && !desktop.captures, "It is not emptied");
    desktop.requireIsland(Stage::Rest, 124, 30, "when it is empty");
    for (size_t index = 0; index <= ActivityView::mostItems; ++index) {
        island.shelve(ShelfItem::ofText(std::to_string(index)));
    }
    require(
        island.shelved().size() == ActivityView::mostItems && island.notice() == "The Shelf Is Full",
        "It has no end"
    );
    require(view->size().height <= IslandView::largestSize.height, "Full, it does not fit");
}

// What is connected, with its picture, and what has little left.
void connectedDevices() {
    Desktop desktop;
    const IslandView &island = desktop.island();
    BluetoothState bluetooth{.isPresent = true, .isOn = true};
    bluetooth.devices = {
        {.path = "/1", .name = "Headphones", .iconName = "audio-headset", .isConnected = true},
        {.path = "/2", .name = "Earbuds", .iconName = "audio-headphones", .model = "v004Cp201B"},
        {.path = "/3", .name = "Mouse", .iconName = "input-mouse"}
    };
    const auto told = [&](size_t index, bool isConnected, std::optional<int> battery = {}) -> const News * {
        desktop.scene.advance(4.5);
        desktop.requireIsland(Stage::Rest, 124, 30, "before a device");
        bluetooth.devices[index].isConnected = isConnected;
        bluetooth.devices[index].battery = battery;
        desktop.bar->setBluetooth(bluetooth);
        return island.news();
    };
    require(!told(0, true), "It tells of headphones that were there");
    const News *news = told(1, true);
    require(news && news->title == "Earbuds" && news->line == "Connected" && !news->part, "It does not tell");
    desktop.scene.advance(0.8);
    desktop.requireIsland(Stage::News, 326, 76, "with a device");
    // Their battery comes a moment later, and its changes are not told.
    bluetooth.devices[1].battery = 70;
    desktop.bar->setBluetooth(bluetooth);
    news = island.news();
    require(news && news->line == "Connected" && near(news->part.value_or(0), 0.7), "It has no battery");
    require(!told(1, true, 60) && !told(1, true, 21), "It tells each time that their battery changes");
    news = told(1, true, 20);
    require(news && news->line == "Low Battery" && news->color, "It does not say that there is little left");
    require(
        !told(1, true, 15) && told(1, true, 9) && !told(1, true, 8), "It does not tell once at each level"
    );
    require(!told(1, false), "It tells of headphones that go away");
    require(told(2, true) && island.news()->title == "Mouse", "It does not tell of a mouse");

    // The model first, and then its kind, in the folder of the user before the one of the shell.
    const auto &earbuds = bluetooth.devices[1];
    require(
        deviceKind(earbuds) == "airpods" && deviceKind(bluetooth.devices[0]) == "headphones" &&
            deviceKind({.name = "Galaxy Buds2", .iconName = "audio-headset"}) == "earbuds" &&
            deviceKind({.iconName = "input-gaming", .model = "v054Cp09CC"}) == "dualshock" &&
            deviceKind({.iconName = "input-gaming", .model = "v045Ep0B13"}) == "gamepad" &&
            deviceKind({.iconName = "printer"}).empty(),
        "A device is taken for another"
    );
    const auto root =
        std::filesystem::temp_directory_path() / ("dewmorph-devices-" + std::to_string(getpid()));
    std::filesystem::create_directories(root / "own");
    std::filesystem::create_directories(root / "user");
    const std::vector folders{root / "user", root / "own"};
    const auto found = [&] { return devicePictureFile(earbuds, folders); };
    const bool hasNone = found().empty();
    std::ofstream(root / "own" / "airpods.svg") << "x";
    const bool hasKind = found() == root / "own" / "airpods.svg";
    std::ofstream(root / "user" / "v004Cp201B.png") << "x";
    const bool hasModel = found() == root / "user" / "v004Cp201B.png";
    std::filesystem::remove_all(root);
    require(hasNone && hasKind && hasModel, "The picture of a device is another one");
}

// From what sounds and who hears the microphone.
void soundsOfCalls() {
    const AudioPlayback voice{
        .node = 7, .processes = {50}, .names = {"discord"}, .program = "Discord", .isRunning = true
    };
    const AudioPlayback microphone{.node = 8, .processes = {50}, .names = {"discord"}, .program = "Discord"};
    AudioState audio{.playbacks = {voice}};
    require(!callOf(audio, {}), "What sounds is taken for a call");
    audio.captures = {microphone};
    const auto call = callOf(audio, {});
    require(call && call->program == "Discord" && call->node == 7, "It does not know a call");
    audio.captures.clear();
    require(callOf(audio, call) == call, "It is over once it is muted");
    audio.playbacks.clear();
    require(!callOf(audio, call), "It never ends");
    audio.captures = {microphone};
    require(!callOf(audio, {}), "A program that only hears is in a call");

    AudioPlayback page{.node = 9, .processes = {60}, .names = {"firefox"}, .program = "Firefox"};
    AudioPlayback sound = page;
    sound.node = 10;
    sound.isRunning = true;
    audio = {.playbacks = {voice, sound}, .captures = {page}};
    const auto meeting = callOf(audio, {});
    require(meeting && meeting->node == 10, "It does not know a call of a browser");
    audio.captures.clear();
    require(!callOf(audio, meeting), "A video goes on as a call");
    // One that records a voice is none.
    page.names = sound.names = {"audacity"};
    page.program = sound.program = "Audacity";
    require(!callOf({.playbacks = {sound}, .captures = {page}}, {}), "A recorder is in a call");
}

// The notifications that are of a call, and those that only speak of one.
void wordsOfCalls() {
    const Notification ring{
        .id = 3,
        .application = "Discord",
        .entry = "discord",
        .title = "Ana",
        .text = "Incoming Call",
        .actions = {{"default", "Open"}, {"no", "Decline"}, {"yes", "Accept"}}
    };
    const auto call = incomingCallOf(ring);
    require(
        call && call->caller == "Ana" && call->accept == "yes" && call->decline == "no",
        "It does not know who calls"
    );
    Notification other = ring;
    other.text = "Llamada entrante";
    other.actions.clear();
    const auto plain = incomingCallOf(other);
    require(plain && plain->accept.empty() && plain->decline.empty(), "A call without buttons is none");
    other.text = "<a href=\"https://discord.com/\">discord.com</a>\n\nIncoming call";
    other.application = "Chromium";
    require(incomingCallOf(other).has_value(), "It does not know a call of a page");
    other.application = ring.application;
    other.text = "I was in the middle of an incoming call when you wrote, can we talk tomorrow?";
    require(!incomingCallOf(other), "A message is taken for a call");
    other.text = "Hello";
    require(!incomingCallOf(other), "Any message is a call");
    other = ring;
    other.application = other.entry = "Mail";
    require(!incomingCallOf(other), "Another program calls");
    other.category = "call.incoming";
    require(incomingCallOf(other).has_value(), "It does not hear what a notification says that it is");
    other.category = "call.unanswered";
    require(!incomingCallOf(other), "It rings for a call that is over");
}

// It rings until it is answered, and then it has the pill.
void calls() {
    using State = ActivityView::State;
    Desktop desktop;
    const IslandView &island = desktop.island();
    Notification ring{
        .id = 3,
        .arrival = 1,
        .application = "Discord",
        .entry = "discord",
        .title = "Ana",
        .text = "Incoming Call",
        .actions = {{"no", "Decline"}, {"yes", "Accept"}}
    };
    const auto tell = [&](const std::vector<Notification> &all) {
        desktop.bar->setNotifications(all);
        desktop.scene.advance(0.8);
    };
    const auto press = [&](size_t index) {
        const auto buttons = island.call()->buttons();
        require(buttons.size() == 2, "A call has other buttons: " + std::to_string(buttons.size()));
        desktop.tap(buttons[index]);
    };
    tell({ring});
    desktop.requireIsland(Stage::ActivityCard, 326, 84, "when somebody calls");
    require(desktop.bar->banners()->banners().empty(), "It is told twice");
    desktop.scene.advance(5);
    desktop.requireIsland(Stage::ActivityCard, 326, 84, "while it rings");
    desktop.island().showNotice("textformat", "Caps Lock On");
    desktop.scene.advance(3);
    desktop.requireIsland(Stage::ActivityCard, 326, 84, "after a notice");
    press(1);
    require(desktop.asked == "invoke 3 yes", "It is not answered: " + desktop.asked);
    tell({});

    // Its name stays, and its time begins.
    const AudioPlayback voice{
        .node = 7, .processes = {50}, .names = {"discord"}, .program = "Discord", .isRunning = true
    };
    desktop.audio.playbacks = desktop.audio.captures = {voice};
    desktop.audio.input = AudioStream{.nodes = {30}, .name = "Microphone", .volume = 1};
    desktop.show();
    desktop.requireIsland(Stage::Activity, 168, 30, "in a call");
    desktop.scene.advance(4);
    require(island.call()->state() == State::Running && island.call()->time().ends_with("0:04"), "No time");
    require(island.call()->call().name == "Ana", "It forgets who it is with: " + island.call()->call().name);
    desktop.hover({756, 19});
    desktop.scene.tap({756, 19});
    desktop.scene.advance(0.8);
    press(0);
    require(desktop.asked == "mute 30", "It is not muted: " + desktop.asked);
    desktop.audio.input->muted = true;
    desktop.show(0.3);
    desktop.requireIsland(Stage::ActivityCard, 326, 84, "once it is muted");
    press(0);
    require(desktop.asked == "unmute 30", "It stays muted: " + desktop.asked);
    press(1);
    require(desktop.asked == "call Discord", "Its window is not shown: " + desktop.asked);
    desktop.hover({}, true);
    desktop.scene.advance(0.8);

    // A song has the pill, and the call the circle.
    desktop.island().setMedia({song("music")});
    desktop.scene.advance(0.8);
    require(
        island.stage() == Stage::Media && island.bubbleActivity() == island.call(), "The song loses its pill"
    );
    desktop.island().setMedia({});

    // Not for a moment without sound.
    const auto sounds = std::exchange(desktop.audio.playbacks, {});
    desktop.audio.captures.clear();
    desktop.show(2);
    require(island.call()->state() == State::Running, "It is over too soon");
    desktop.audio.playbacks = desktop.audio.captures = sounds;
    desktop.show(6);
    require(island.call()->state() == State::Running, "It is over when it sounds again");
    desktop.audio.playbacks.clear();
    desktop.audio.captures.clear();
    desktop.show(6);
    require(island.call()->state() == State::Idle, "It is never over");
    desktop.requireIsland(Stage::Rest, 124, 30, "after a call");

    // Refused, without an answer, and while nothing is to be heard.
    ring.arrival = 2;
    tell({ring});
    press(0);
    require(desktop.asked == "invoke 3 no", "It is not refused: " + desktop.asked);
    tell({ring});
    desktop.requireIsland(Stage::Rest, 124, 30, "once it is refused");
    ring.arrival = 3;
    ring.actions.clear();
    tell({ring});
    press(0);
    require(desktop.asked == "remove 3", "It is not silenced: " + desktop.asked);
    ring.arrival = 4;
    tell({ring});
    desktop.scene.advance(46);
    desktop.requireIsland(Stage::Rest, 124, 30, "when nobody answers");
    tell({});
    desktop.bar->setDoNotDisturb(Quiet(std::chrono::local_seconds::max()));
    desktop.scene.advance(3);
    ring.arrival = 5;
    tell({ring});
    desktop.requireIsland(Stage::Rest, 124, 30, "while nothing is to be heard");
}

// The video of the screen, and the circle that has what is not in the pill.
void activities() {
    Desktop desktop(1512, 900);
    IslandView &island = desktop.island();
    const auto requireBubble = [&](const std::shared_ptr<ActivityView> &activity, const std::string &when) {
        const auto frame = island.bubble()->frame();
        const auto pill = island.frame();
        require(island.bubbleActivity() == activity, "The circle has something else " + when);
        require(near(island.bubble()->alpha(), activity ? 1 : 0), "The circle is not seen as such " + when);
        require(near(desktop.bubbleInput.size.width, activity ? 30 : 0), "The pointer misses it " + when);
        require(
            !activity || (near(frame.origin.x, pill.origin.x + pill.size.width + 6, 0.5) &&
                          near(frame.size.width, 30, 0.5) && near(frame.origin.y, pill.origin.y, 0.5)),
            "The circle is out of its place " + when
        );
    };
    desktop.picture = morphglass::Image::fromSource(
        std::make_shared<Pixels>(1512, 900, std::vector<uint32_t>(size_t{1512} * 900, 0xff3060c0), true), 1
    );
    desktop.bar->hear("screenshot");
    desktop.scene.advance(0.6);
    for (const auto &button : morphglass::testing::all<morphglass::Button>(desktop.bar->capture())) {
        if (button->accessibilityLabel() == "Record Entire Screen") {
            desktop.tap(button);
            break;
        }
    }
    desktop.key(morphglass::Key::Return);
    desktop.scene.advance(1);
    require(desktop.asked == "record", "Nothing is recorded: " + desktop.asked);
    desktop.requireIsland(Stage::Activity, 168, 30, "during a video");
    require(island.recording()->mode() == ActivityView::Mode::Pill, "The pill does not have the video");
    requireBubble(nullptr, "with only a video");
    const std::string before = island.recording()->time();
    desktop.scene.advance(3);
    require(
        before.starts_with("0:0") && island.recording()->time() > before,
        "The time of the video does not go on: " + island.recording()->time()
    );

    // The timer goes before it, and a song before both.
    island.startTimer(300);
    desktop.scene.advance(0.8);
    require(island.timer()->mode() == ActivityView::Mode::Pill, "The timer is not in the pill");
    requireBubble(island.recording(), "with a timer and a video");
    desktop.scene.tap(desktop.scene.centerOf(island.bubble()));
    desktop.scene.advance(0.8);
    require(
        island.stage() == Stage::ActivityCard && island.recording()->mode() == ActivityView::Mode::Card,
        "The circle does not open the video"
    );
    requireBubble(nullptr, "while something is open");
    desktop.asked.clear();
    desktop.tap(island.recording()->buttons().front());
    require(desktop.asked == "stop", "The video does not end: " + desktop.asked);
    desktop.saved("one.mov", desktop.picture);
    desktop.scene.advance(0.8);
    require(island.news() && island.news()->line.starts_with("● 0:0"), "It does not tell that it was kept");
    desktop.scene.advance(4);
    require(island.recording()->state() == ActivityView::State::Idle, "The video is still there");
    require(island.stage() == Stage::Activity, "The timer does not come back");
    requireBubble(nullptr, "after the video");
    island.setMedia({song("music")});
    desktop.scene.advance(0.8);
    require(island.stage() == Stage::Media, "The song is not in the pill");
    requireBubble(island.timer(), "with a song and a timer");
}

// From the light of any keyboard, and only once it changes.
void capitals() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / ("dewmorph-leds-" + std::to_string(getpid()));
    fs::create_directories(folder / "input3::capslock");
    fs::create_directories(folder / "input3::numlock");
    const auto light = [&](const char *name, int value) {
        std::ofstream(folder / name / "brightness") << value;
    };
    light("input3::capslock", 0);
    light("input3::numlock", 1);
    require(isCapsLocked(folder) == false, "The light of the numbers is taken for that of the capitals");
    light("input3::capslock", 1);
    require(isCapsLocked(folder) == true, "The capitals are not locked");
    fs::remove_all(folder);
    require(!isCapsLocked(folder), "There is a light without a keyboard");
}

// The song that plays is in the pill, and the card opens when that is pressed.
void media() {
    Desktop desktop;
    desktop.show();
    IslandView &island = desktop.island();
    const auto play = [&](std::vector<MediaItem> items) {
        island.setMedia(items);
        desktop.scene.advance(0.8);
    };
    play({song("music", false)});
    desktop.requireIsland(Stage::Rest, 124, 30, "with a song that was paused long ago");
    play({song("music")});
    desktop.requireIsland(Stage::Media, 168, 30, "while something plays");
    // Only what is seen is there, that of the pill or that of the card.
    const auto waveforms = [&] { return morphglass::testing::all<morphglass::WaveformView>(island.media()); };
    require(waveforms().size() == 1, "The card is there while it is closed");
    const auto waveform = waveforms().front();
    require(waveform->isPlaying(), "The waveform is still");
    require(
        near(desktop.scene.centerOf(waveform).x, 756 + 84 - 16.5, 0.1), "The waveform is out of the pill"
    );

    // The next one says its name, for longer than the volume shows, and not for a pause or its picture.
    MediaItem next = song("music");
    const auto follow = [&](const std::string &title, bool isShown = false) {
        next.title = title;
        island.setMedia({next}, isShown);
        desktop.scene.advance(0.8);
    };
    follow("Another");
    desktop.requireIsland(Stage::Song, 340, 64, "when another song begins");
    require(waveforms().size() == 1, "The card is there with the name of the song");
    desktop.scene.advance(1.5);
    require(island.stage() == Stage::Song, "The name of the song goes too soon");
    desktop.scene.advance(1.2);
    desktop.requireIsland(Stage::Media, 168, 30, "after the name of the song");
    next.awaitsArtwork = true;
    follow("One with a picture");
    desktop.requireIsland(Stage::Media, 168, 30, "before the song has its picture");
    next.awaitsArtwork = false;
    follow("One with a picture");
    desktop.requireIsland(Stage::Song, 340, 64, "once the song has its picture");
    desktop.scene.advance(2.7);
    desktop.requireIsland(Stage::Media, 168, 30, "after the name of the song with a picture");
    next.playing = false;
    follow("Another");
    next.playing = true;
    follow("Another");
    desktop.requireIsland(Stage::Media, 168, 30, "when the same song goes on");
    follow("A third one", true);
    desktop.requireIsland(Stage::Media, 168, 30, "when the controls have the song");
    follow("The last one");
    desktop.scene.tap({756, 19});
    desktop.scene.advance(0.8);
    require(island.stage() == Stage::Card, "The name of the song does not open its card");
    desktop.scene.advance(1.5);
    play({song("music")});
    desktop.scene.advance(4);

    // The volume leaves it as it is.
    desktop.audio.output->volume = 0.7;
    desktop.show();
    require(desktop.bar->volume() != nullptr, "The volume is not seen with a song");
    desktop.scene.advance(1.5);
    desktop.requireIsland(Stage::Media, 168, 30, "after the volume over a song");

    desktop.hover({756, 19});
    desktop.requireIsland(Stage::Media, 168, 30, "with the pointer over a song");
    desktop.scene.tap({756, 19});
    desktop.scene.advance(0.8);
    desktop.requireIsland(Stage::Card, 326, 183, "when a song is pressed");
    const auto place = [&](double x, double y) { return lightmorph::Point{756 - 163 + x, 4 + y}; };
    desktop.scene.tap(place(163, 142));
    require(
        desktop.asked == "music pause" && waveforms().size() == 1 && !waveforms().front()->isPlaying(),
        "It does not pause: " + desktop.asked
    );
    desktop.scene.tap(place(163 + 61.6, 142));
    require(desktop.asked == "music next", "It does not go to the next song: " + desktop.asked);
    desktop.press(
        desktop.scene.centerOf(morphglass::testing::all<morphglass::Slider>(island.media()).front())
    );
    require(desktop.asked == "music 100", "It does not move in the song: " + desktop.asked);

    // In the card the volume has a row.
    desktop.audio.output->volume = 0.5;
    desktop.show();
    desktop.requireIsland(Stage::Card, 326, 215.2, "when the volume changes in the card");
    desktop.press(place(38.4 + (326 - 38.4 - 48) / 4, 183));
    require(
        desktop.changedNodes == std::vector<uint32_t>{40} && near(desktop.changedVolume, 0.25, 0.01),
        "The card does not change the volume: " + std::to_string(desktop.changedVolume)
    );
    desktop.scene.advance(3);
    require(island.stage() == Stage::Card, "It closes under the pointer");
    desktop.hover({}, true);
    desktop.scene.advance(2);
    desktop.requireIsland(Stage::Media, 168, 30, "once the pointer leaves the card");
    play({});
    desktop.requireIsland(Stage::Rest, 124, 30, "when the player is gone");
}

// The wheel goes from player to player, and to the volumes when it is open.
void turns() {
    Desktop desktop;
    desktop.show();
    IslandView &island = desktop.island();
    const auto play = [&](std::vector<MediaItem> items) {
        island.setMedia(items);
        desktop.scene.advance(0.8);
    };
    const lightmorph::Point point{756, 20};
    const auto requireSong = [&](Stage stage, const std::string &player, const std::string &when) {
        require(
            island.stage() == stage && island.media()->item().player == player, "Another is shown " + when
        );
        for (const auto &view : morphglass::testing::all<MediaView>(desktop.bar->view())) {
            const bool isHidden = view->mode() == MediaView::Mode::Hidden;
            require(isHidden == (view != island.media()), "Two songs are shown " + when);
        }
    };
    play({song("music")});
    desktop.wheel(point, {0, -16});
    requireSong(Stage::Media, "music", "with one player");
    play({song("video"), song("music")});
    requireSong(Stage::Media, "video", "after it starts");
    desktop.wheel(point, {0, -16});
    requireSong(Stage::Media, "music", "after the wheel");
    play({song("video"), song("music")});
    requireSong(Stage::Media, "music", "after the players say something");
    desktop.wheel(point, {-16, 0});
    requireSong(Stage::Media, "video", "after the wheel goes around");

    desktop.hover(point);
    desktop.scene.tap(point);
    desktop.scene.advance(0.8);
    requireSong(Stage::Card, "video", "when it opens");
    desktop.wheel(point, {0, -16});
    requireSong(Stage::Card, "music", "after the wheel in the card");
    desktop.wheel(point, {0, -16});
    require(
        island.stage() == Stage::ActivityCard && island.timer()->mode() == ActivityView::Mode::Card,
        "The timer is not after the players"
    );
    desktop.wheel(point, {0, -16});
    requireSong(Stage::Card, "video", "after the timer");
    desktop.wheel(point, {0, 16});
    require(island.stage() == Stage::ActivityCard, "The wheel does not go back");
    desktop.wheel(point, {0, 16});
    requireSong(Stage::Card, "music", "before the timer");
    play({song("video")});
    requireSong(Stage::Card, "video", "when the one that was open is gone");
}

NetworkState wifi() {
    NetworkState state{.isPresent = true, .isOn = true};
    state.networks = {
        {.name = "home", .strength = 3, .isSecured = true, .isKnown = true, .isJoined = true},
        {.name = "work", .strength = 2, .isSecured = true, .isKnown = true},
        {.name = "coffee", .strength = 3},
        {.name = "company", .strength = 2, .isSecured = true, .canJoin = false},
        {.name = "secret", .strength = 1, .isSecured = true}
    };
    return state;
}

// What a page tells and does, beyond what its row did.
void pages() {
    Desktop desktop(1512, 900);
    using Menu = StatusBar::Menu;
    StatusBar &status = desktop.status();
    const auto cell = [&](const std::string &id) { return status.menu()->cell(id); };
    const auto value = [&](const std::string &id) {
        const auto found = status.menu()->rows().find(id);
        return found == status.menu()->rows().end() ? "" : found->second.value;
    };
    const auto press = [&](const std::string &id) {
        desktop.tap(cell(id));
        desktop.scene.advance(0.4);
    };
    NetworkState state = wifi();
    state.networks[0].security = "WPA2 Personal";
    state.networks[0].address = "192.168.1.34";
    status.setNetwork(state);
    desktop.scene.advance();
    desktop.tap(status.icon(Menu::WiFi));
    desktop.ask(cell("network home"));
    require(
        cell("leave") && cell("Security") && value("Security") == "WPA2 Personal" &&
            value("Signal") == "Strong" && value("IP Address") == "192.168.1.34" && !cell("Router"),
        "The network does not tell what it is like"
    );
    const auto isOnCard = [&](const std::string &id) {
        return cell(id)->backgroundConfiguration()->backgroundColor != morphglass::Color::clear();
    };
    require(isOnCard("leave") && isOnCard("Security") && !isOnCard("back"), "What a page tells has no card");
    press("back");
    press("others");
    press("network secret");
    require(cell("password") && !cell("Signal") && !cell("forget"), "Something is beside the password");
    press("back");

    // It is asked for twice, and the page of a network that is not known anymore asks for its password.
    desktop.ask(cell("network work"));
    press("forget");
    require(desktop.asked == "scan" && cell("confirm"), "It forgets at once: " + desktop.asked);
    press("back");
    require(cell("forget") && !cell("confirm"), "It does not go back to the network");
    press("forget");
    desktop.tap(cell("confirm"));
    require(desktop.asked == "forget work", "It does not forget: " + desktop.asked);
    state.networks[1].isKnown = false;
    status.setNetwork(state);
    desktop.scene.advance(1);
    require(cell("password") && !cell("confirm"), "The network stays as it was");
    // What is under the pages closes them all.
    state = wifi();
    status.setNetwork(state);
    desktop.scene.advance(0.6);
    press("forget");
    state.isOn = false;
    status.setNetwork(state);
    desktop.scene.advance(1);
    require(status.menu()->rows().size() == 2, "A page stays once the Wi-Fi is off");
    state.isOn = true;
    status.setNetwork(state);
    desktop.scene.advance(0.1);
    require(cell("network home") && cell("others"), "The networks come once the menu has grown");
    desktop.key(morphglass::Key::Escape);

    BluetoothState bluetooth{.isPresent = true, .isOn = true};
    bluetooth.devices = {
        {.path = "/1",
         .name = "Headphones",
         .iconName = "audio-headset",
         .isConnected = true,
         .address = "38:18:4C:00:00:00",
         .battery = 80}
    };
    status.setBluetooth(bluetooth);
    desktop.scene.advance();
    desktop.tap(status.icon(Menu::Bluetooth));
    desktop.asked.clear();
    const auto openDevice = [&] {
        desktop.ask(cell("device /1"));
        desktop.scene.advance(1);
    };
    openDevice();
    require(desktop.asked.empty(), "The button of a device also asks for something: " + desktop.asked);
    require(
        cell("connect") && value("Battery") == "80%" && value("Address") == "38:18:4C:00:00:00",
        "The device does not tell what it is like"
    );
    press("connect");
    require(desktop.asked == "disconnect /1", "The device stays: " + desktop.asked);
    bluetooth.devices[0].isConnected = false;
    bluetooth.devices[0].battery.reset();
    bluetooth.devices[0].hasFailed = true;
    status.setBluetooth(bluetooth);
    desktop.scene.advance(0.6);
    require(
        status.menu()->rows().at("connect").title == "Connect" && !cell("Battery"),
        "The page of a device does not follow it"
    );
    desktop.asked.clear();
    press("forget");
    require(desktop.asked.empty() && cell("confirm"), "It forgets a device at once: " + desktop.asked);
    press("back");
    require(cell("connect") && !cell("confirm"), "It does not go back to the device");
    press("forget");
    desktop.tap(cell("confirm"));
    require(desktop.asked == "forget device /1", "It does not forget the device: " + desktop.asked);
    // It is still near, and no longer paired.
    bluetooth.devices[0].isPaired = false;
    status.setBluetooth(bluetooth);
    desktop.scene.advance(1);
    require(!cell("back") && !cell("confirm"), "The page of a device that is gone stays");
    desktop.key(morphglass::Key::Escape);

    BatteryState battery{.isPresent = true, .level = 0.64, .health = 0.87, .fullCharge = 63.45, .power = 9.3};
    status.setBattery(battery);
    desktop.scene.advance();
    desktop.tap(status.icon(Menu::Battery));
    require(desktop.isWatchingEnergy && cell("hungry"), "It does not look for what takes of the battery");
    status.setHungry({{.application = "game", .name = "Game"}});
    desktop.scene.advance(0.5);
    require(cell("hungry game") && !cell("hungry"), "It does not tell what takes of the battery");
    status.setHungry({});
    desktop.scene.advance(0.5);
    require(cell("hungry") && !cell("hungry game"), "What no longer takes of it stays");
    desktop.key(morphglass::Key::Escape);
    require(!desktop.isWatchingEnergy, "It goes on looking once nobody sees it");

    std::map<std::string, std::string> facts;
    for (const MenuSection &section : batteryPage(battery, {})) {
        for (const MenuRow &each : section.rows) {
            facts[each.id] = each.value;
        }
    }
    require(
        facts["Maximum Capacity"] == "87%" && facts["Full Charge"] == "63.5 Wh" &&
            facts["Power in Use"] == "9.3 W" && !facts.contains("Cycle Count"),
        "The battery does not tell what it is like: " + facts["Full Charge"]
    );
}

// Each icon is there while the computer has what it stands for, and opens its menu.
void icons() {
    Desktop desktop;
    using Menu = StatusBar::Menu;
    StatusBar &status = desktop.status();
    for (const auto menu : {Menu::Bluetooth, Menu::Battery, Menu::WiFi}) {
        require(status.icon(menu)->isHidden(), "An icon is there with nothing behind it");
    }
    require(!status.hitTest({1300, 100}), "What is under the bar cannot be pressed");
    BatteryState battery{.isPresent = true, .level = 0.64, .minutesLeft = 252};
    battery.modes = {"power-saver", "balanced", "performance"};
    battery.mode = "balanced";
    status.setBattery(battery);
    status.setNetwork(wifi());
    BluetoothState bluetooth{.isPresent = true, .isOn = true};
    bluetooth.devices = {
        {.path = "/1", .name = "Headphones", .iconName = "audio-headset", .isConnected = true, .battery = 80},
        {.path = "/2", .name = "Mouse", .iconName = "input-mouse"}
    };
    status.setBluetooth(bluetooth);
    desktop.scene.advance();
    const auto x = [&](Menu menu) { return desktop.scene.centerOf(status.icon(menu)).x; };
    require(
        x(Menu::Bluetooth) < x(Menu::Battery) && x(Menu::Battery) < x(Menu::WiFi) && x(Menu::WiFi) < 1512,
        "The icons are not in their order"
    );
    desktop.requireMenu({}, "before a press");

    desktop.tap(status.icon(Menu::Battery));
    desktop.requireMenu(Menu::Battery, "after its icon is pressed");
    const auto row = [&](const std::string &id) { return status.menu()->rows().at(id); };
    require(
        row("title").value == "64%" && row("title").detail.ends_with("\n4:12 remaining"),
        "The battery is not told"
    );
    desktop.tap(status.menu()->cell("mode power-saver"));
    require(desktop.asked == "mode power-saver", "The mode is not chosen: " + desktop.asked);
    require(!row("mode power-saver").isOn, "It is checked before it is so");
    battery.mode = "power-saver";
    status.setBattery(battery);
    desktop.scene.advance(0.5);
    const auto isChecked = [&](const std::string &id) {
        const auto cell =
            std::static_pointer_cast<morphglass::CollectionViewListCell>(status.menu()->cell(id));
        return status.menu()->rows().at(id).isOn && !cell->accessories().empty();
    };
    require(isChecked("mode power-saver") && !isChecked("mode balanced"), "It is not checked once it is so");

    // It stops before it is full, for it to last, and tells when it gets there.
    require(!status.menu()->rows().contains("limit"), "It limits a charge that it cannot");
    BatteryState limited = battery;
    limited.canLimitCharge = true;
    limited.chargeLimit = 0.8;
    limited.level = 0.5;
    limited.isPluggedIn = limited.isCharging = true;
    limited.minutesLeft = 100;
    status.setBattery(limited);
    desktop.scene.advance(0.5);
    // It is asked for in the settings, as on a Mac.
    require(
        !status.menu()->rows().contains("limit") && row("title").detail.ends_with("\n1:40 until full"),
        "It does not tell when it is full"
    );
    limited.isChargeLimited = true;
    status.setBattery(limited);
    desktop.scene.advance(0.5);
    require(row("title").detail.ends_with("\n1:00 until 80%"), "It is told as full: " + row("title").detail);
    limited.level = 0.8;
    limited.isCharging = false;
    status.setBattery(limited);
    desktop.scene.advance(0.5);
    require(row("title").detail.ends_with("\nCharging on Hold"), "It does not tell why it stops");
    status.setBattery(battery);
    desktop.scene.advance(0.5);

    // Over another icon it goes there, and with nothing open it does not.
    desktop.hover(desktop.scene.centerOf(status.icon(Menu::Bluetooth)));
    desktop.requireMenu(Menu::Bluetooth, "after the pointer goes to another icon");
    desktop.tap(status.menu()->cell("device /1"));
    require(desktop.asked == "disconnect /1", "The device stays: " + desktop.asked);
    desktop.tap(status.menu()->cell("device /2"));
    require(desktop.asked == "connect /2", "The device does not come: " + desktop.asked);
    desktop.tap(morphglass::testing::all<morphglass::Switch>(status.menu()->view()).front());
    require(desktop.asked == "bluetooth off", "It does not turn off: " + desktop.asked);
    bluetooth.isOn = false;
    bluetooth.devices.clear();
    status.setBluetooth(bluetooth);
    require(
        status.menu()->rows().size() == 2 && row("settings").title == "Bluetooth Settings…",
        "Something is left once it is off"
    );
    desktop.tap(status.icon(Menu::Bluetooth));
    desktop.requireMenu({}, "after its icon is pressed again");
    desktop.hover(desktop.scene.centerOf(status.icon(Menu::Battery)));
    desktop.requireMenu({}, "with the pointer over an icon");

    // A popover opens to its end, and then the last one that was asked for is there.
    desktop.scene.tap(desktop.scene.centerOf(status.icon(Menu::Battery)));
    desktop.scene.advance(0.1);
    for (const auto menu : {Menu::Bluetooth, Menu::WiFi}) {
        desktop.scene.scene->dispatchHover(
            {desktop.scene.centerOf(status.icon(menu)), false, 0, desktop.scene.time}
        );
        desktop.scene.advance(0.05);
    }
    desktop.scene.advance(1.2);
    desktop.requireMenu(Menu::WiFi, "after the pointer crosses the icons");
    require(row("title").title == "Wi-Fi", "It has another menu");
    desktop.scene.tap(desktop.scene.centerOf(status.icon(Menu::WiFi)));
    desktop.scene.advance(0.1);
    desktop.scene.tap(desktop.scene.centerOf(status.icon(Menu::WiFi)));
    desktop.scene.advance(1.2);

    // What is pressed elsewhere only closes it.
    desktop.tap(status.icon(Menu::Battery));
    desktop.scene.tap({300, 250});
    desktop.scene.advance(0.6);
    desktop.requireMenu({}, "after a press elsewhere");
    desktop.tap(status.icon(Menu::Battery));
    desktop.key(morphglass::Key::Escape);
    desktop.requireMenu({}, "after Escape");
    desktop.tap(status.icon(Menu::Battery));
    battery.isPresent = false;
    status.setBattery(battery);
    desktop.scene.advance(0.6);
    desktop.requireMenu({}, "after the battery is taken out");
    require(!status.hitTest({1300, 100}), "What is under the bar cannot be pressed after a menu");
}

// A menu grows out of its icon and goes back into it, but for one that takes another's place, which slides.
void menuMotion() {
    using Menu = StatusBar::Menu;
    Desktop desktop;
    StatusBar &status = desktop.status();
    status.setBattery({.isPresent = true, .level = 0.5});
    status.setNetwork(wifi());
    desktop.picture = morphglass::Image::systemNamed("wifi");
    desktop.scene.advance();
    const auto panel = [&] {
        return status.menu()->navigationController()->popoverPresentationController()->presentedView();
    };
    // Of its width, as it is seen.
    const auto scale = [&](const std::shared_ptr<morphglass::View> &view) {
        const auto left = *view->convertPointToView({}, desktop.bar->view());
        const auto right = *view->convertPointToView({view->bounds().size.width, 0}, desktop.bar->view());
        return (right.x - left.x) / view->bounds().size.width;
    };
    desktop.scene.tap(desktop.scene.centerOf(status.icon(Menu::WiFi)));
    desktop.scene.advance(0.08);
    require(scale(panel()) > 0.2 && scale(panel()) < 0.95 && panel()->alpha() < 1, "It does not grow");
    desktop.scene.advance(0.5);
    require(near(scale(panel()), 1, 0.001) && panel()->alpha() == 1, "It is not whole");

    // From one to another, and back before it is there: what is seen goes on from where it is.
    const auto point = [&](Menu menu) {
        desktop.scene.scene->dispatchHover(
            {desktop.scene.centerOf(status.icon(menu)), false, 0, desktop.scene.time}
        );
    };
    const auto left = [&] { return panel()->convertPointToView({}, desktop.bar->view())->x; };
    const auto height = [&] { return panel()->bounds().size.height; };
    const auto requireWhole = [&](const std::string &when) {
        require(near(scale(panel()), 1, 0.001) && panel()->alpha() == 1, "It is not whole " + when);
    };
    const double wifiLeft = left();
    const double wifiHeight = height();
    point(Menu::Battery);
    desktop.scene.advance(0.08);
    desktop.requireMenu(Menu::Battery, "after the pointer goes to it");
    requireWhole("on its way");
    const double between = left();
    const double betweenHeight = height();
    desktop.scene.advance(0.8);
    const double batteryLeft = left();
    const double batteryHeight = height();
    const auto isBetween = [](double value, double one, double other) {
        return value > std::min(one, other) + 1 && value < std::max(one, other) - 1;
    };
    require(isBetween(between, wifiLeft, batteryLeft), "It does not slide to its place");
    require(isBetween(betweenHeight, wifiHeight, batteryHeight), "It does not slide to its size");
    point(Menu::WiFi);
    desktop.scene.advance(0.08);
    const double turned = left();
    point(Menu::Battery);
    desktop.scene.advance(1.0 / 60);
    require(
        std::abs(left() - turned) < std::abs(wifiLeft - batteryLeft) / 3,
        "It jumps when the pointer goes back"
    );
    desktop.scene.advance(0.8);
    desktop.requireMenu(Menu::Battery, "after the pointer goes back");
    require(near(left(), batteryLeft, 0.5) && near(height(), batteryHeight, 0.5), "It is not in its place");
    requireWhole("in its place");
    require(
        near(
            panel()->bounds().size.height,
            status.menu()->navigationController()->view()->bounds().size.height,
            0.5
        ),
        "Its rows are not of its size"
    );

    const auto leaving = panel();
    desktop.scene.tap(desktop.scene.centerOf(status.icon(Menu::Battery)));
    desktop.scene.advance(0.08);
    require(scale(leaving) < 0.95 && leaving->alpha() < 1, "It does not go back into its icon");
    desktop.scene.advance(0.5);
    desktop.requireMenu({}, "after it is gone");

    // A press on another icon has both of them move, also after the notifications and in a hurry.
    const auto press = [&](Menu menu) { desktop.scene.tap(desktop.scene.centerOf(status.icon(menu))); };
    const auto requireGrowth = [&](Menu menu, const std::string &when) {
        bool grew = false;
        for (int step = 0; step < 60; ++step) {
            desktop.scene.advance(1.0 / 60);
            grew = grew || (status.menu() && status.openMenu() == menu && scale(panel()) > 0.2 &&
                            scale(panel()) < 0.9);
        }
        require(grew, "It does not grow " + when);
        desktop.requireMenu(menu, when);
        require(near(scale(panel()), 1, 0.001) && panel()->alpha() == 1, "It is not whole " + when);
    };
    press(Menu::WiFi);
    desktop.scene.advance(0.6);
    const auto first = panel();
    press(Menu::Battery);
    desktop.scene.advance(0.08);
    require(scale(first) < 0.95 && first->alpha() < 1, "The one before does not leave");
    requireGrowth(Menu::Battery, "after another menu");
    press(Menu::Clock);
    desktop.scene.advance(1);
    require(status.notificationCenter() != nullptr, "The notifications do not come after a menu");
    press(Menu::WiFi);
    requireGrowth(Menu::WiFi, "after the notifications");
    press(Menu::Clock);
    desktop.scene.advance(1);
    press(Menu::Clock);
    desktop.scene.advance(0.05);
    press(Menu::WiFi);
    requireGrowth(Menu::WiFi, "while the notifications leave");
    for (const Menu menu : {Menu::Battery, Menu::Clock, Menu::WiFi, Menu::Battery}) {
        press(menu);
        desktop.scene.advance(0.05);
    }
    requireGrowth(Menu::Battery, "after many in a hurry");
    require(status.notificationCenter() == nullptr, "The notifications stay under a menu");
}

// The menus are of glass while the screen can be seen, and of a material while it cannot.
void glass() {
    using Menu = StatusBar::Menu;
    for (const bool isSeen : {true, false}) {
        Desktop desktop;
        StatusBar &status = desktop.status();
        status.setBattery({.isPresent = true, .level = 0.5});
        status.setNetwork(wifi());
        desktop.scene.advance();
        if (isSeen) {
            desktop.picture = morphglass::Image::systemNamed("wifi");
            require(desktop.picture != nullptr, "The kit's symbols are not beside the test");
        }
        const auto source = [&] {
            return std::dynamic_pointer_cast<morphglass::BackdropSourceView>(
                desktop.bar->view()->subviews().front()
            );
        };
        const auto requireSurface = [&](const std::string &when) {
            const auto popover = status.menu()->navigationController()->popoverPresentationController();
            require(
                (popover->backgroundEffect() == nullptr) == isSeen &&
                    popover->backdropGroupName().has_value() == isSeen && (source() != nullptr) == isSeen,
                "The menu is not of what it should be " + when
            );
        };
        desktop.tap(status.icon(Menu::WiFi));
        requireSurface("when it opens");
        const auto part = desktop.pictured.at(0);
        const auto menu = status.menu()->view();
        const auto origin = *menu->convertPointToView({}, desktop.bar->view());
        require(
            part.origin.x + 60 <= origin.x && part.origin.x + part.size.width == 1512 &&
                part.origin.y + part.size.height >= origin.y + menu->bounds().size.height + 60,
            "The glass reaches out of the picture"
        );
        desktop.hover(desktop.scene.centerOf(status.icon(Menu::Battery)));
        desktop.requireMenu(Menu::Battery, "after the pointer goes to it");
        requireSurface("after another one");
        // One of now would have the menu that was there.
        require(!isSeen || desktop.pictured.size() == 1, "Another picture is taken while there is a menu");
        desktop.key(morphglass::Key::Escape);
        desktop.requireMenu({}, "after Escape");
        require(!source(), "The picture of the screen is kept");
    }
}

void networks() {
    // As tall as the panel is for a menu.
    Desktop desktop(1512, 900);
    StatusBar &status = desktop.status();
    NetworkState state = wifi();
    status.setNetwork(state);
    desktop.scene.advance();
    const auto open = [&] { desktop.tap(status.icon(StatusBar::Menu::WiFi)); };
    const auto cell = [&](const std::string &id) { return status.menu()->cell(id); };
    open();
    desktop.requireMenu(StatusBar::Menu::WiFi, "after its icon is pressed");
    require(desktop.asked == "scan", "It does not look for networks");
    // What looks for them again has a spinner while it does, as the icon tells it.
    const auto isSearching = [&] {
        return !morphglass::testing::all<morphglass::ActivityIndicatorView>(cell("search")).empty() &&
               morphglass::testing::all<WiFiIcon>(status.icon(StatusBar::Menu::WiFi)).front()->isSearching();
    };
    require(!isSearching(), "It looks for networks from the start");
    desktop.asked.clear();
    desktop.tap(cell("search"));
    require(desktop.asked == "scan", "It does not look for them again");
    state.isScanning = true;
    status.setNetwork(state);
    desktop.scene.advance(0.6);
    desktop.asked.clear();
    desktop.tap(cell("search"));
    require(isSearching() && desktop.asked.empty(), "It does not tell that it looks for networks");
    state.isScanning = false;
    status.setNetwork(state);
    desktop.scene.advance(0.6);
    require(!isSearching(), "It looks for networks forever");
    // Each network has a page with what can be done, and the popover goes to its size.
    const auto height = [&] { return status.menu()->view()->bounds().size.height; };
    const double whole = height();
    desktop.asked.clear();
    desktop.ask(cell("network work"));
    require(cell("back") && !cell("network home"), "The network has no page of its own");
    require(!near(height(), whole, 1), "The popover keeps the size of the networks");
    require(desktop.asked.empty(), "It joins before it is asked to");
    desktop.requireMenu(StatusBar::Menu::WiFi, "with the page of a network");
    desktop.tap(cell("join"));
    require(desktop.asked == "join work ", "A known network is not joined: " + desktop.asked);
    const auto back = [&] {
        desktop.tap(cell("back"));
        desktop.scene.advance(0.4);
        require(cell("network home") && near(height(), whole, 1), "It does not go back to the networks");
    };
    const auto visit = [&](const std::string &network) {
        desktop.ask(cell("network " + network));
        desktop.scene.advance(0.4);
    };
    back();
    // A press does at once what there is to do, but for what wants a password.
    desktop.asked.clear();
    desktop.tap(cell("network work"));
    require(!cell("back") && desktop.asked == "join work ", "A press does not join it: " + desktop.asked);
    desktop.tap(cell("network home"));
    require(!cell("back") && desktop.asked == "leave", "A press does not leave it: " + desktop.asked);
    // Those that are not known are put away until they are asked for.
    require(cell("others") && !cell("network coffee"), "All the networks are there from the start");
    desktop.tap(cell("others"));
    desktop.scene.advance(0.4);
    desktop.tap(cell("network coffee"));
    require(!cell("back") && desktop.asked == "join coffee ", "An open one is not joined: " + desktop.asked);
    visit("company");
    require(!cell("back"), "It opens what it cannot join");
    const double opened = height();
    desktop.tap(cell("others"));
    desktop.scene.advance(0.4);
    require(!cell("network coffee") && near(height(), whole, 1), "They are not put away again");
    visit("home");
    desktop.tap(cell("leave"));
    require(desktop.asked == "leave", "It does not leave: " + desktop.asked);
    back();
    desktop.tap(cell("others"));
    desktop.scene.advance(0.4);

    // The popover goes to the size of a page, and presses that come meanwhile leave one of them, whole.
    desktop.scene.tap(desktop.scene.centerOf(cell("network secret")));
    require(height() <= opened, "The popover grows before it goes to the page");
    desktop.scene.advance(0.1);
    require(height() < opened - 1, "The popover does not go to the size of the page");
    if (cell("back")) {
        desktop.scene.tap(desktop.scene.centerOf(cell("back")));
    }
    desktop.scene.advance(1);
    if (cell("back")) {
        desktop.tap(cell("back"));
        desktop.scene.advance(0.4);
    }

    // A row that changes keeps its circle and its text in their places.
    const auto places = [&] {
        const auto row = std::static_pointer_cast<morphglass::CollectionViewListCell>(cell("network work"));
        const auto circle = row->accessories().front().view;
        const auto text = row->contentViewIfLoaded();
        const auto size = circle->bounds().size;
        const auto middle = *circle->convertPointToView({size.width / 2, size.height / 2}, row);
        require(
            near(middle.y, row->bounds().size.height / 2, 1), "The circle is not in the middle of its row"
        );
        return std::pair(middle.x, text->convertPointToView({}, row)->x);
    };
    const auto before = places();
    state.networks[1].isJoining = true;
    status.setNetwork(state);
    desktop.scene.advance(0.6);
    require(
        morphglass::testing::all<morphglass::ActivityIndicatorView>(cell("network work")).size() == 1,
        "It does not tell that it is connecting"
    );
    const auto after = places();
    require(
        near(after.first, before.first, 0.5) && near(after.second, before.second, 0.5),
        "The row moves when it changes: " + std::to_string(after.first) + ", " +
            std::to_string(after.second) + " from " + std::to_string(before.first) + ", " +
            std::to_string(before.second)
    );
    state = wifi();
    status.setNetwork(state);
    desktop.scene.advance(0.6);

    // A password is asked for, kept while the networks change, and given with Return or with the button.
    desktop.asked.clear();
    visit("secret");
    require(cell("password") != nullptr, "It does not ask for the password");
    const auto field = [&] {
        return morphglass::testing::all<morphglass::TextField>(status.menu()->view()).front();
    };
    const auto first = field();
    require(first->isSecureTextEntry() && first->isFirstResponder(), "The password cannot be written");
    desktop.key(morphglass::Key::Return);
    desktop.tap(cell("join"));
    require(desktop.asked.empty(), "It joins without a password");
    first->setText("12345678");
    std::ranges::reverse(state.networks);
    status.setNetwork(state);
    desktop.scene.advance(0.5);
    require(
        field() == first && first->text() == "12345678" && first->isFirstResponder(),
        "The password is lost when the networks change"
    );
    desktop.key(morphglass::Key::Return);
    require(desktop.asked == "join secret 12345678", "Return does not give the password: " + desktop.asked);
    desktop.asked.clear();
    desktop.tap(cell("join"));
    require(desktop.asked == "join secret 12345678", "The button does not: " + desktop.asked);

    // The page tells how it goes, and asks again for one that was wrong.
    state = wifi();
    state.networks.back().isJoining = true;
    status.setNetwork(state);
    desktop.scene.advance(0.5);
    require(!cell("password") && !status.menu()->rows().at("join").isEnabled, "It does not wait");
    state.networks.back().isJoining = false;
    state.networks.back().hasFailed = true;
    status.setNetwork(state);
    desktop.scene.advance(0.5);
    require(cell("password") && field()->text().empty(), "It does not ask for another password");
    require(field()->isFirstResponder(), "The other password cannot be written");
    desktop.key(morphglass::Key::Escape);
    desktop.requireMenu({}, "after Escape in the password");
    open();
    require(!cell("back"), "It remembers the page that was open");

    // With the Wi-Fi off there is no page.
    visit("work");
    state.isOn = false;
    status.setNetwork(state);
    desktop.scene.advance(0.8);
    require(!cell("back") && status.menu()->rows().size() == 2, "There are networks while it is off");
    state.isOn = true;
    status.setNetwork(state);
    desktop.scene.advance(0.5);

    // More than fit are scrolled.
    for (int index = 0; index < 40; ++index) {
        state.networks.push_back({.name = std::to_string(index), .isKnown = true});
    }
    status.setNetwork(state);
    desktop.scene.advance(0.5);
    desktop.requireMenu(StatusBar::Menu::WiFi, "with many networks");
    const auto scroll = morphglass::testing::all<morphglass::ScrollView>(status.menu()->view()).front();
    const double beyond = scroll->contentSize().height - scroll->bounds().size.height;
    require(near(scroll->bounds().size.height, 520, 1), "A long menu does not stop growing");
    require(beyond > 100, "There is nothing to scroll");

    // The list stays where it was while a page is open.
    scroll->setContentOffset({0, scroll->contentSize().height - scroll->bounds().size.height});
    desktop.scene.advance(1);
    const double end = scroll->contentOffset().y;
    const std::string last = "network " + state.networks.back().name;
    require(cell(last) != nullptr, "The last network is not at the end");
    desktop.ask(cell(last));
    desktop.tap(cell("back"));
    desktop.scene.advance(0.4);
    require(end > 100 && near(scroll->contentOffset().y, end, 1), "The list moves while a page is open");
}

void clocks() {
    using namespace std::chrono;
    morphglass::CalendarLocale dates;
    const local_seconds date = local_days(2026y / December / 28) + 21h + 5min + 59s;
    dates.dateOrder = morphglass::CalendarLocale::DateOrder::DayMonthYear;
    dates.uses24HourClock = true;
    require(clockText(date, dates) == "Mon 28 Dec  21:05", "The clock is wrong: " + clockText(date, dates));
    dates.dateOrder = morphglass::CalendarLocale::DateOrder::MonthDayYear;
    dates.uses24HourClock = false;
    const std::string text = clockText(date, dates);
    require(
        momentText(date - 21h, date, dates).starts_with("12:05") &&
            momentText(date - 22h, date, dates) == "Dec 27",
        "When something was is wrong"
    );
    require(text.starts_with("Mon Dec 28  9:05") && text.ends_with("PM"), "It has no 12 hours: " + text);
    require(faceText(date, dates) == "9:05", "The time of the lock screen is " + faceText(date, dates));
    require(dateText(date, dates) == "Mon Dec 28", "The date of the lock screen is " + dateText(date, dates));
    dates.uses24HourClock = true;
    require(faceText(date, dates) == "21:05", "It has no 24 hours: " + faceText(date, dates));
    require(
        clockText(date, dates, false) == "21:05" && clockText(date, dates, false, true) == "21:05:59",
        "The clock shows what the user took away: " + clockText(date, dates, false, true)
    );
}

// The lock screen, without what locks the session.
void lockScreen() {
    using Key = morphglass::Key;
    morphglass::testing::ComponentScene scene({1440, 900});
    std::vector<std::string> entered;
    const auto view = LockView::create(
        {.wallpaper = nullptr, .face = nullptr, .name = "Someone"},
        [&](const auto &password) { entered.push_back(password); }
    );
    view->setFrame({0, 0, 1440, 900});
    scene.root->view()->addSubview(view);
    scene.advance(0.1);
    int arrivals = 0;
    view->arrive([&arrivals] { ++arrivals; });
    scene.advance(0.3);
    require(arrivals == 0, "It is all there at once");
    scene.advance(0.4);
    require(arrivals == 1, "It does not tell that nothing of the desktop is left");
    int nights = 0;
    const auto dark = [&nights] { ++nights; };
    view->setDark(true, dark);
    scene.advance(0.5);
    view->setDark(false);
    scene.advance(2);
    require(nights == 0, "The screen goes off with the user back");
    view->setDark(true, dark);
    scene.advance(1.2);
    require(nights == 1, "The screen never goes off");
    view->setDark(false);
    scene.advance(1);
    const auto &field = *view->field();
    const auto press = [&](Key key, uint32_t modifiers = 0) {
        morphglass::KeyEvent event;
        event.key = key;
        event.pressed = true;
        event.modifiers = modifiers;
        scene.scene->dispatchKey(event);
        scene.advance(0.3);
    };
    const auto type = [&](const char *text) {
        view->field()->insertText(text);
        scene.advance(0.3);
    };
    require(field.isEditing() && field.isSecureTextEntry(), "What is typed at once is lost, or seen");
    require(!view->isAsking(), "The field is there before it is needed");
    press(Key::Return);
    require(entered.empty() && view->isAsking(), "An empty password is tried, or a key does not ask for one");
    press(Key::Escape);
    require(!view->isAsking(), "Escape does not go back");
    scene.tap({700, 400});
    require(view->isAsking() && field.isEditing(), "A press does not ask for the password");
    type("wrong");
    press(Key::Escape);
    require(field.text().empty() && !view->isAsking(), "Escape does not forget what was typed");
    type("wrong");
    require(view->isAsking(), "What is typed is not seen");
    press(Key::Return);
    require(entered == std::vector<std::string>{"wrong"}, "The password is not tried");
    press(Key::Return);
    require(entered.size() == 1 && !field.isEnabled(), "It is tried again before there is an answer");
    view->refuse("Too many tries");
    scene.advance(1);
    require(
        field.text().empty() && field.isEditing() && field.isEnabled() &&
            view->message()->text() == "Too many tries",
        "It cannot be tried again after a wrong one"
    );
    press(Key::Left, morphglass::CapsLock);
    require(view->message()->text() == "Caps Lock is on", "It does not tell of Caps Lock");
    type("right");
    press(Key::Return);
    require(entered.back() == "right", "The second password is not tried");
    view->setBattery({.isPresent = true, .level = 0.61});
    view->setNetwork({.isPresent = true, .isOn = true});
    scene.advance();
    bool hasLeft = false;
    view->leave([&hasLeft] { hasLeft = true; });
    scene.advance(1);
    require(hasLeft, "It never leaves");
}

// The camera looks when the user comes back or presses something, and never as the screen is locked.
void faces() {
    morphglass::testing::ComponentScene scene({1440, 900});
    const auto view =
        LockView::create({.wallpaper = nullptr, .face = nullptr, .name = "Someone"}, [](const auto &) {});
    std::string asked;
    view->setFaceHandler([&](bool looks) { asked += looks ? '+' : '-'; });
    view->setFrame({0, 0, 1440, 900});
    scene.root->view()->addSubview(view);
    scene.advance(0.1);
    view->arrive([] {});
    scene.advance(1);
    require(asked.empty(), "The camera is on as soon as it is locked, with the user still there");
    const auto press = [&](morphglass::Key key) {
        morphglass::KeyEvent event;
        event.key = key;
        event.pressed = true;
        scene.scene->dispatchKey(event);
        scene.advance(0.6);
    };
    press(morphglass::Key::Left);
    require(asked == "+" && view->isLooking(), "A key does not look for the face: " + asked);
    const auto scan = scene.centerOf(view->faceScan());
    require(near(scan.x, 720, 0.5) && near(scan.y, 43, 0.5), "The face is out of its place");
    int opened = 0;
    const auto open = [&opened] { ++opened; };
    view->showFace(FaceAnswer::Unseen, open);
    scene.advance(1);
    press(morphglass::Key::Left);
    require(asked == "+" && !view->isLooking(), "It looks with every key: " + asked);
    press(morphglass::Key::Return);
    require(asked == "++", "Return without a password does not look again: " + asked);
    view->setDark(true);
    scene.advance(1.5);
    require(asked == "++-" && !view->isLooking(), "The camera stays on in the dark: " + asked);
    view->showFace(FaceAnswer::Known, open);
    scene.advance(1.5);
    require(opened == 0, "It opens with an answer that came late");
    view->setDark(false);
    scene.advance(1);
    require(asked == "++-+", "It does not look when the user is back: " + asked);
    for (int refusal = 0; refusal < 5; ++refusal) {
        view->showFace(FaceAnswer::Unknown, open);
        scene.advance(1.2);
        press(morphglass::Key::Return);
    }
    require(asked == "++-+++++" && opened == 0, "Anyone may try for as long as they want: " + asked);

    const auto other =
        LockView::create({.wallpaper = nullptr, .face = nullptr, .name = "Someone"}, [](const auto &) {});
    other->setFaceHandler([](bool) {});
    other->setFrame({0, 0, 1440, 900});
    scene.root->view()->addSubview(other);
    other->arrive([] {});
    scene.advance(1);
    scene.tap({700, 400});
    scene.advance(0.5);
    other->showFace(FaceAnswer::Known, open);
    scene.advance(0.3);
    require(opened == 0, "It opens before the check mark");
    scene.advance(1);
    require(opened == 1, "It does not open for the user");
}

// With rules of its own: a wrong password here would count for those of the user.
void passwords() {
    const auto folder = std::filesystem::temp_directory_path() / ("dewmorph-pam-" + std::to_string(getpid()));
    std::filesystem::create_directories(folder);
    const auto check = folder / "check";
    std::ofstream(check) << "#!/bin/sh\n[ \"$(tr -d '\\0')\" = right ]\n";
    std::filesystem::permissions(check, std::filesystem::perms::owner_all);
    std::ofstream(folder / "login") << "auth optional pam_echo.so Two are left\n"
                                    << "auth required pam_exec.so expose_authtok quiet " << check.string()
                                    << "\n";
    const auto right = checkPassword("right", folder.c_str());
    const auto wrong = checkPassword("wrong", folder.c_str());
    std::filesystem::remove(folder / "login");
    const bool passesWithoutRules = checkPassword("right", folder.c_str()).isRight;
    std::filesystem::remove_all(folder);
    require(right.isRight, "The password is not taken");
    require(!wrong.isRight && !checkPassword("", "/nowhere").isRight, "Another password is taken");
    require(!passesWithoutRules, "Without rules any password is taken");
    std::filesystem::create_directories(folder);
    const auto ask = [&](const char *rules) {
        std::ofstream(folder / faceService) << rules;
        return checkFace(folder.c_str());
    };
    require(ask("auth required pam_permit.so\n") == FaceAnswer::Known, "A face that is known is refused");
    require(ask("auth required pam_deny.so\n") == FaceAnswer::Unknown, "Another face is not told of");
    require(ask("auth required pam_not_there.so\n") != FaceAnswer::Known, "Broken rules let anyone in");
    std::filesystem::remove_all(folder);
    require(checkFace("/nowhere") != FaceAnswer::Known, "Without rules any face is taken");
    require(wrong.message.starts_with("Two are left"), "It loses what the system says: " + wrong.message);
}

// A greetd that says these, one for each request, and what it was asked.
std::string
askedTo(const std::vector<std::string> &answers, const std::string &password, PasswordAnswer &result) {
    const auto path =
        std::filesystem::temp_directory_path() / ("dewmorph-greetd-" + std::to_string(getpid()));
    sockaddr_un address{.sun_family = AF_UNIX, .sun_path = {}};
    path.string().copy(address.sun_path, sizeof(address.sun_path) - 1);
    const int listener = socket(AF_UNIX, SOCK_STREAM, 0);
    require(
        bind(listener, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0 &&
            listen(listener, 1) == 0,
        "There is no greetd for the test"
    );
    std::string asked;
    std::thread greetd([&] {
        const int client = accept(listener, nullptr, nullptr);
        for (const std::string &answer : answers) {
            uint32_t size = 0;
            if (recv(client, &size, sizeof(size), MSG_WAITALL) != sizeof(size)) {
                break;
            }
            std::string request(size, '\0');
            recv(client, request.data(), size, MSG_WAITALL);
            asked += request + "\n";
            size = static_cast<uint32_t>(answer.size());
            send(client, &size, sizeof(size), MSG_NOSIGNAL);
            send(client, answer.data(), size, MSG_NOSIGNAL);
        }
        close(client);
    });
    setenv("GREETD_SOCK", path.c_str(), 1);
    result = signIn("someone", password, {"niri-session", "a b"});
    greetd.join();
    close(listener);
    std::filesystem::remove(path);
    return asked;
}

void logins() {
    const std::string success = R"({"type":"success"})";
    const std::string secret =
        R"({"type":"auth_message","auth_message_type":"secret","auth_message":"Password: "})";
    PasswordAnswer result;
    std::string asked = askedTo({secret, success, success}, "a\"\\ñ", result);
    require(result.isRight, "The password does not let in: " + result.message);
    require(
        asked == R"({"type":"create_session","username":"someone"})"
                 "\n"
                 R"({"type":"post_auth_message_response","response":"a\"\\ñ"})"
                 "\n"
                 R"({"type":"start_session","env":["XDG_SESSION_TYPE=wayland"],"cmd":["niri-session","a b"]})"
                 "\n",
        "It asks greetd for something else: " + asked
    );
    asked = askedTo(
        {R"({"type":"auth_message","auth_message_type":"error","auth_message":"Two are left"})",
         secret,
         R"({"type":"error","error_type":"auth_error","description":"AUTH_ERR"})",
         success},
        "wrong",
        result
    );
    require(!result.isRight && result.message == "Two are left", "It says of a wrong one: " + result.message);
    require(asked.ends_with("{\"type\":\"cancel_session\"}\n"), "It cannot be tried again: " + asked);
    askedTo(
        {R"({"type":"error","error_type":"auth_error","description":"AUTH_ERR"})", success}, "wrong", result
    );
    require(!result.isRight && result.message.empty(), "It says what nobody understands: " + result.message);
    askedTo({}, "right", result);
    require(!result.isRight && !result.message.empty(), "Without greetd it lets in, or says nothing");
}

void screenRequests() {
    for (const auto compositor : {Compositor::Hyprland, Compositor::Niri, Compositor::AquaTide}) {
        const auto on = requestForScreens(compositor, true);
        require(
            !on.empty() && on != requestForScreens(compositor, false), "The screens cannot be turned off"
        );
    }
    // Said twice: a niri that asks first stays there, under the question of the shell.
    require(
        requestToLogOut(Compositor::Niri) == R"({"Action":{"Quit":{"skip_confirmation":true}}})" &&
            requestToLogOut(Compositor::Hyprland).empty(),
        "niri is not asked to end, or another is"
    );
}

// The windows, from what aqua-tide writes, and what it is asked for.
void windows() {
    WindowList list(Compositor::AquaTide);
    using Requests = std::vector<std::string>;
    require(!list.focused() && list.requests(WindowAction::Quit).empty(), "There is a window before any");
    list.read(R"({"event":"windows","data":{
        "7":{"id":7,"title":"a \"b\" {c","app-id":"kitty","size":[1,2],"maximized":true,"fullscreened":false},
        "8":{"id":8,"title":null,"app-id":null,"maximized":false,"fullscreened":true},
        "9":{"id":9,"title":"","app-id":"kitty","maximized":false,"fullscreened":false}}})");
    require(!list.focused(), "A window is in use before it is told");
    list.read(R"({"event":"focused-window-changed","data":{"id":7}})");
    require(
        list.focused() && list.focused()->application == "kitty" && list.focused()->isZoomed &&
            !list.focused()->isFullScreen,
        "The window in use is not read"
    );
    require(
        list.requests(WindowAction::Quit) ==
            Requests{
                R"({"action":{"close-window":{"window-id":7}}})",
                R"({"action":{"close-window":{"window-id":9}}})"
            },
        "To quit does not close the windows of the application, and only them"
    );
    require(
        list.requests(WindowAction::Close) == Requests{R"({"action":{"close-window":{"window-id":7}}})"} &&
            list.requests(WindowAction::Minimize) ==
                Requests{R"({"action":{"minimize-window":{"window-id":7}}})"} &&
            list.requests(WindowAction::Zoom) ==
                Requests{R"({"action-on":{"window":7,"action":"maximize-window-to-edges"}})"} &&
            list.requests(WindowAction::FullScreen) ==
                Requests{R"({"action-on":{"window":7,"action":"fullscreen-window"}})"},
        "The compositor is asked for something else"
    );
    // Those that do not say whose they are have nothing to do with one another.
    list.read(R"({"event":"window-changed","data":{"id":9,"app-id":null}})");
    list.read(R"({"event":"focused-window-changed","data":{"id":8}})");
    require(list.requests(WindowAction::Quit).size() == 1, "It closes windows of others");
    list.read(R"({"event":"window-closed","data":{"id":8}})");
    require(!list.focused(), "A window that was closed stays");
    for (const char *event : {"", "{", "[]", R"({"event":"windows","data":null})", R"({"event":7})"}) {
        list.read(event);
    }
    list.read(R"({"event":"focused-window-changed","data":{"id":7}})");
    require(list.focused(), "What cannot be read takes the windows away");
    list.read(R"({"event":"focused-window-changed","data":{"id":null}})");
    require(!list.focused(), "A window is in use when none is");

    require(applicationName("org.example.Nowhere") == "Nowhere", "It has no name without an entry");
    require(applicationName("").empty(), "What does not say its name has one");
}

// The same in niri, which names an event by its only member.
void niri() {
    WindowList list(Compositor::Niri);
    using Requests = std::vector<std::string>;
    list.read(R"({"Ok":"Handled"})");
    list.read(R"({"WorkspacesChanged":{"workspaces":[
        {"id":9,"idx":3,"output":"eDP-1","is_active":false,"is_focused":false,"active_window_id":null},
        {"id":1,"idx":1,"output":"eDP-1","is_active":true,"is_focused":true,"active_window_id":14},
        {"id":4,"idx":1,"output":"HDMI-1","is_active":true,"is_focused":false,"active_window_id":null},
        {"id":15,"idx":2,"output":"eDP-1","is_active":false,"is_focused":false,"active_window_id":17}]}})");
    require(!list.focused(), "A workspace is a window");
    list.read(R"({"WindowsChanged":{"windows":[
        {"id":14,"title":"a \"b\" [{c","app_id":"kitty","workspace_id":1,"layout":{"tile_size":[1.0,2.0]}},
        {"id":15,"title":null,"app_id":null,"workspace_id":1},
        {"id":16,"title":"","app_id":"kitty","workspace_id":1}]}})");
    require(list.focused() && list.focused()->application == "kitty", "The window in use is not read");
    require(
        list.requests(
            WindowAction::Quit
        ) == Requests{R"({"Action":{"CloseWindow":{"id":14}}})", R"({"Action":{"CloseWindow":{"id":16}}})"} &&
            list.requests(WindowAction::Close) == Requests{R"({"Action":{"CloseWindow":{"id":14}}})"} &&
            list.requests(WindowAction::Zoom) ==
                Requests{R"({"Action":{"MaximizeWindowToEdges":{"id":14}}})"} &&
            list.requests(WindowAction::FullScreen) ==
                Requests{R"({"Action":{"FullscreenWindow":{"id":14}}})"} &&
            list.requests(WindowAction::Minimize).empty() &&
            list.requestsToFocus("Kitty") == Requests{R"({"Action":{"FocusWindow":{"id":14}}})"} &&
            list.requestsToQuit("kitty") == list.requests(WindowAction::Quit) &&
            list.requestsToQuit("").empty(),
        "niri is asked for something else"
    );
    // The one of Dewmorph, which tells of those that are in the Dock.
    WindowList docked(Compositor::Niri);
    docked.read(R"({"WindowsChanged":{"windows":[
        {"id":14,"title":"One","app_id":"kitty","is_focused":true,"is_minimized":false,"is_urgent":true},
        {"id":9,"title":"Two","app_id":"kitty","is_focused":false,"is_minimized":true}]}})");
    require(
        !list.canMinimize() && list.requestToMinimize("14").empty() && docked.canMinimize() &&
            docked.requestToMinimize("14") == R"({"Action":{"MinimizeWindow":{"id":14}}})",
        "Another niri is asked for what it does not have"
    );
    auto all = docked.windows();
    std::ranges::sort(all, {}, &OpenWindow::title);
    require(
        all.size() == 2 && all[0].id == "14" && all[0].isUrgent && !all[0].isMinimized && all[1].isMinimized,
        "The windows are not told"
    );
    // Each terminal is a process of its own, and the one that told of something is not any of them.
    WindowList terminals(Compositor::Niri);
    for (const char *window :
         {R"("id":2,"app_id":"kitty","pid":1501)",
          R"("id":5,"app_id":"kitty","pid":3949)",
          R"("id":7,"app_id":"rustcord","pid":4000)"}) {
        terminals.read((std::string(R"({"WindowOpenedOrChanged":{"window":{)") + window + "}}}").c_str());
    }
    const auto goes =
        [&](const std::string &application, const std::vector<uint32_t> &processes, int window) {
            return terminals.requestsToFocus(application, processes) ==
                   Requests{R"({"Action":{"FocusWindow":{"id":)" + std::to_string(window) + "}}}"};
        };
    require(goes("kitty", {3949, 1}, 5) && goes("kitty", {1501, 1}, 2), "It goes to another terminal");
    require(goes("notify-send", {5000, 4990, 3949, 1}, 5), "It does not go where a command runs");
    require(goes("RustCord", {4000, 3949, 1}, 7), "It goes to the terminal that started a program");
    require(goes("RustCord", {900}, 7), "It needs to know the process");

    // As it tells while a menu of the header has the keyboard.
    list.read(R"({"WindowFocusChanged":{"id":null}})");
    require(list.focused(), "The application goes when its menu opens");
    list.read(R"({"WindowOpenedOrChanged":{"window":{"id":17,"app_id":"firefox","workspace_id":15}}})");
    require(list.focused()->application == "kitty", "A window of another workspace is in use");
    require(
        list.workspaces() == std::vector<Workspace>{{"1", 1, true, true}, {"15", 2, false, true}, {"9", 3}},
        "The workspaces are not those of the screen in use, in their order"
    );
    require(
        list.requestToGo("15") == R"({"Action":{"FocusWorkspace":{"reference":{"Id":15}}}})" &&
            list.requestToGo("70").empty(),
        "It goes to another workspace"
    );
    list.read(R"({"WorkspaceActivated":{"id":4,"focused":false}})");
    require(
        list.workspaces().size() == 3 && list.screen() == "eDP-1", "It goes to a screen that is not in use"
    );
    require(
        list.workspaces("HDMI-1") == std::vector<Workspace>{{"4", 1, true}} &&
            list.workspaces("eDP-1") == list.workspaces() && list.workspaces("DP-9").empty(),
        "The other screen does not have its own"
    );
    list.read(R"({"WorkspaceActivated":{"id":15,"focused":true}})");
    require(
        list.focused()->application == "firefox" && list.workspaces()[1].isActive &&
            !list.workspaces()[0].isActive,
        "It does not go to another workspace"
    );
    list.read(R"({"WindowClosed":{"id":17}})");
    require(!list.focused() && !list.workspaces()[1].hasWindows, "A window that was closed stays");
    list.read(R"({"WindowOpenedOrChanged":{"window":{"id":18,"app_id":"kitty","workspace_id":15}}})");
    list.read(R"({"WorkspaceActiveWindowChanged":{"workspace_id":15,"active_window_id":18}})");
    require(list.focused(), "A window that opens is not in use");
    list.read(R"({"WorkspaceActiveWindowChanged":{"workspace_id":15,"active_window_id":null}})");
    require(!list.focused(), "A window is in use when none is");
}

// The same in Hyprland, which answers with all of them.
void hyprland() {
    WindowList list(Compositor::Hyprland);
    using Requests = std::vector<std::string>;
    const auto windows = [](const char *mode) {
        return std::string(
                   R"([{"address":"0x5581a0","mapped":true,"at":[0,38],"workspace":{"id":1,"name":"1"},
            "class":"kitty","title":"a \"b\" [{c","pid":10,"fullscreen":)"
               ) +
               mode + R"(,"fullscreenClient":0,"grouped":[],"focusHistoryID":0},
            {"address":"0x5581b0","class":"","title":"","fullscreen":0},
            {"address":"0x5581c0","class":"kitty","title":"","fullscreen":0}])";
    };
    list.read(windows("0").c_str(), "{}");
    require(!list.focused(), "A window is in use on an empty workspace");
    const char *active = R"({"address":"0x5581a0","class":"kitty","workspace":{"id":1,"name":"1"}})";
    for (const auto &[mode, isZoomed, isFullScreen] :
         {std::tuple("0", false, false),
          std::tuple("1", true, false),
          std::tuple("2", false, true),
          std::tuple("3", false, true)}) {
        list.read(windows(mode).c_str(), active);
        require(
            list.focused() && list.focused()->application == "kitty" &&
                list.focused()->isZoomed == isZoomed && list.focused()->isFullScreen == isFullScreen,
            std::string("The window in use is not read in the mode ") + mode
        );
    }
    require(
        list.requests(WindowAction::Quit) ==
            Requests{
                R"(dispatch hl.dsp.window.close({ window = "address:0x5581a0" }))",
                R"(dispatch hl.dsp.window.close({ window = "address:0x5581c0" }))"
            },
        "To quit does not close the windows of the application, and only them"
    );
    const auto cover = [](const std::string &mode) {
        return Requests{
            R"(dispatch hl.dsp.window.fullscreen({ window = "address:0x5581a0", mode = ")" + mode +
            R"(", action = "toggle" }))"
        };
    };
    require(
        list.requestsToFocus("Kitty") ==
                Requests{R"(dispatch hl.dsp.focus({ window = "address:0x5581a0" }))"} &&
            list.requestsToFocus("").empty() && list.requestsToFocus("firefox").empty(),
        "It goes to another window"
    );
    require(
        list.requests(WindowAction::Zoom) == cover("maximized") &&
            list.requests(WindowAction::FullScreen) == cover("fullscreen") &&
            list.requests(WindowAction::Minimize).empty(),
        "Hyprland is asked for something else"
    );
    list.readWorkspaces(
        R"([{"id":3,"name":"3","monitor":"eDP-1"},{"id":1,"name":"1","monitor":"eDP-1"},
            {"id":-98,"name":"special:magic","monitor":"eDP-1"},{"id":2,"name":"2","monitor":"HDMI-1"}])",
        R"({"id":3,"name":"3","monitor":"eDP-1"})",
        R"([{"name":"eDP-1","activeWorkspace":{"id":3}},{"name":"HDMI-1","activeWorkspace":{"id":2}}])"
    );
    require(
        list.workspaces("HDMI-1") == std::vector<Workspace>{{"2", 2, true}} && list.screen() == "eDP-1",
        "The other screen of Hyprland does not have its own"
    );
    require(
        list.workspaces() == std::vector<Workspace>{{"1", 1, false, true}, {"3", 3, true}} &&
            list.requestToGo("1") == "dispatch hl.dsp.focus({ workspace = 1 })",
        "The workspaces of Hyprland are others"
    );
    list.read("unknown request", active);
    require(list.focused(), "What cannot be read takes the windows away");
    list.read("[]", "{}");
    require(!list.focused(), "Windows that are gone stay");
}

// Which one has what there is once.
void screenNames() {
    using Names = std::vector<std::string>;
    require(mainScreen({"HDMI-A-1", "eDP-1"}, {}) == "eDP-1", "It is not that of the computer");
    require(mainScreen({"DP-2", "DP-1"}, {}) == "DP-2", "It is not the first one");
    require(mainScreen({"eDP-1", "DP-1"}, "DP-1") == "DP-1", "It goes to another one that comes");
    require(mainScreen({"DP-1"}, "eDP-1") == "DP-1", "It stays on one that is gone");
    require(mainScreen(Names{}, "eDP-1") == "eDP-1", "It is forgotten with the lid closed");
}

// The menus at the left, and the clock.
void commands() {
    Desktop desktop(1512, 900);
    using Menu = StatusBar::Menu;
    StatusBar &status = desktop.status();
    const auto cell = [&](const std::string &id) { return status.menu()->cell(id); };
    const auto x = [&](Menu menu) { return desktop.scene.centerOf(status.icon(menu)).x; };
    require(
        !status.icon(Menu::System)->isHidden() && !status.icon(Menu::Clock)->isHidden() &&
            status.icon(Menu::Application)->isHidden(),
        "There is an application before any is in use"
    );
    ApplicationState application{.name = "Notes", .canMinimize = true};
    status.setApplication(application);
    status.setBattery({.isPresent = true, .level = 0.5});
    desktop.scene.advance();
    require(
        x(Menu::System) < x(Menu::Application) && x(Menu::Application) < 500 &&
            x(Menu::Battery) < x(Menu::Clock) && x(Menu::Battery) > 1000,
        "The header is not in its order"
    );
    status.setWorkspaces({{"7", 1, true, true}, {"8", 2, false, true}, {"9", 3}});
    desktop.scene.advance(0.6);
    const auto dot = [&](const std::string &id) { return status.workspaces()->dot(id); };
    const auto dotX = [&](const std::string &id) { return desktop.scene.centerOf(dot(id)).x; };
    require(
        x(Menu::System) < dotX("7") && dotX("7") < dotX("8") && dotX("8") < dotX("9") &&
            dotX("9") < x(Menu::Application) && dot("7")->bounds().size.width > dot("8")->bounds().size.width,
        "The workspaces are not between the menus, with the one in use longer"
    );
    desktop.tap(dot("8"));
    require(desktop.asked == "workspace 8", "A press does not go to a workspace");
    desktop.asked.clear();
    desktop.tap(status.icon(Menu::Application));
    desktop.tap(dot("9"));
    require(desktop.asked == "workspace 9", "A press does not go to a workspace from a menu");
    desktop.requireMenu({}, "after going to a workspace");
    desktop.asked.clear();
    status.setWorkspaces({{"8", 1, true, true}});
    desktop.scene.advance(0.6);
    require(dot("8") && !dot("7") && !dot("9"), "A workspace that is gone stays");
    const auto requireAsked = [&](const std::string &action) {
        desktop.scene.advance(0.6);
        require(desktop.asked == action, "It asks for something else than " + action + ": " + desktop.asked);
        require(!desktop.wasOpen, "The menu is over the screen when it asks for " + action);
        desktop.requireMenu({}, "after " + action);
        desktop.asked.clear();
    };
    const auto session = [](SessionAction action) {
        return "session " + std::to_string(static_cast<int>(action));
    };
    const auto window = [](WindowAction action) {
        return "window " + std::to_string(static_cast<int>(action));
    };

    desktop.tap(status.icon(Menu::System));
    desktop.requireMenu(Menu::System, "after the system's is pressed");
    require(cell("Sleep")->bounds().size.height < 30, "The commands are taller than in a Mac");
    desktop.tap(cell("computer"));
    desktop.scene.advance(0.4);
    require(cell("Kernel") && cell("back"), "It does not tell of the computer");
    desktop.tap(cell("back"));
    desktop.scene.advance(0.4);
    desktop.tap(cell("Sleep"));
    requireAsked(session(SessionAction::Sleep));
    desktop.tap(status.icon(Menu::System));
    desktop.tap(cell("Lock Screen"));
    requireAsked(session(SessionAction::Lock));
    // What closes the applications asks first, in the middle of the screen.
    for (const auto &[id, action] :
         {std::pair("Restart", SessionAction::Restart),
          std::pair("Shut Down", SessionAction::ShutDown),
          std::pair("Log Out", SessionAction::LogOut)}) {
        const auto open = [&] {
            desktop.tap(status.icon(Menu::System));
            desktop.tap(cell(id));
            desktop.scene.advance(1.4);
            require(
                desktop.asked.empty() && !status.openMenu() && desktop.bar->authorization() &&
                    !desktop.bar->authorization()->field(),
                std::string("It does not ask before ") + id
            );
        };
        open();
        desktop.key(morphglass::Key::Escape);
        desktop.scene.advance(0.6);
        require(desktop.asked.empty() && !desktop.bar->authorization(), std::string("No does ") + id);
        open();
        desktop.tap(desktop.bar->authorization()->button());
        requireAsked(session(action));
        require(!desktop.bar->authorization(), "The question stays");
    }
    // Return answers it, and what the system asks takes its place.
    desktop.bar->hear("restart");
    desktop.scene.advance(1);
    desktop.key(morphglass::Key::Return);
    requireAsked(session(SessionAction::Restart));
    desktop.bar->hear("log-out");
    desktop.scene.advance(1);
    desktop.bar->setAuthorization(AuthorizationRequest{9, "A program.", "Somebody"});
    desktop.scene.advance(1);
    desktop.bar->hear("log-out");
    desktop.key(morphglass::Key::Escape);
    desktop.bar->setAuthorization({});
    requireAsked("do not authorize 9");

    desktop.tap(status.icon(Menu::Application));
    desktop.requireMenu(Menu::Application, "after the application's is pressed");
    application.isZoomed = true;
    status.setApplication(application);
    require(
        status.menu()->rows().at("Zoom").mark == MenuRow::Mark::Check, "It does not tell that it is zoomed"
    );
    desktop.tap(cell("Minimize"));
    requireAsked(window(WindowAction::Minimize));
    application.canMinimize = false;
    status.setApplication(application);
    desktop.tap(status.icon(Menu::Application));
    require(!cell("Minimize") && cell("Zoom"), "It minimizes what cannot come back");
    require(status.menu()->rows().at("Quit").title == "Quit Notes", "It does not tell what it quits");
    desktop.tap(cell("Quit"));
    requireAsked(window(WindowAction::Quit));
    desktop.tap(status.icon(Menu::Application));
    status.setApplication({});
    desktop.scene.advance(0.6);
    desktop.requireMenu({}, "after its application is gone");

    desktop.tap(status.icon(Menu::Clock));
    desktop.scene.advance(0.4);
    const auto calendar = morphglass::testing::all<morphglass::CalendarView>(status.notificationCenter());
    require(calendar.size() == 1 && calendar.front()->bounds().size.width == 308, "There is no calendar");
    status.setBattery({.isPresent = true, .level = 0.3});
    desktop.scene.advance(0.4);
    require(
        morphglass::testing::all<morphglass::CalendarView>(status.notificationCenter()) == calendar,
        "The calendar goes back to today when something else changes"
    );
}

// The controls are where a Mac has them, and what the computer does not have leaves no hole.
void controls() {
    Desktop desktop(1512, 900);
    using Menu = StatusBar::Menu;
    using morphglass::ControlTile;
    using morphglass::Slider;
    StatusBar &status = desktop.status();
    status.setNetwork(wifi());
    status.setBluetooth({.isPresent = true, .isOn = true});
    status.setBrightness(0.65);
    status.setAudio(desktop.audio);
    status.setMedia(
        {{.player = "player", .title = "Song", .artist = "Artist", .playing = true, .canGoNext = true}}
    );
    desktop.show();
    const auto icon = [&] { return desktop.scene.centerOf(status.icon(Menu::ControlCenter)); };
    require(
        desktop.scene.centerOf(status.icon(Menu::WiFi)).x < icon().x &&
            icon().x < desktop.scene.centerOf(status.icon(Menu::Clock)).x,
        "Its icon is not in its place"
    );
    const auto requirePanel = [&](double height, const std::string &when) {
        require(status.controls() != nullptr && !status.menu(), "The controls are not there " + when);
        const auto shown = status.controls()->view();
        const auto origin = *shown->convertPointToView({}, desktop.bar->view());
        const auto size = shown->bounds().size;
        // Where the calendar opens.
        const double right = desktop.bar->view()->bounds().size.width - 8;
        require(
            near(size.width, 308) && near(size.height, height) && near(origin.x + size.width, right) &&
                origin.y >= BarController::height,
            "The controls are out of their place " + when + ": " + std::to_string(origin.x) + ", " +
                std::to_string(origin.y) + ", " + std::to_string(size.width) + " x " +
                std::to_string(size.height)
        );
    };
    const auto tiles = [&] { return morphglass::testing::all<ControlTile>(status.controls()->view()); };
    const auto slider = [&](const std::string &name) {
        for (const auto &slider : morphglass::testing::all<Slider>(status.controls()->view())) {
            if (slider->accessibilityLabel() == name) {
                return slider;
            }
        }
        throw std::runtime_error("There is no slider of " + name);
    };

    desktop.tap(status.icon(Menu::ControlCenter));
    requirePanel(424, "after its icon is pressed");
    require(desktop.captures && desktop.isTall, "The panel has no room for the controls");
    require(
        tiles().size() == 14 && tiles()[0]->isOn() && tiles()[1]->subtitle() == "On", "The tiles do not tell"
    );
    require(
        near(slider("Display")->value(), 0.65) && near(slider("Sound")->value(), 0.5),
        "The sliders do not tell"
    );

    // The disc turns it off, and stays; the rest opens what it is about.
    const auto at = [&](const std::shared_ptr<morphglass::View> &view, double x) {
        return *view->convertPointToView({x, view->bounds().size.height / 2}, desktop.bar->view());
    };
    desktop.press(at(tiles()[1], 32));
    desktop.scene.advance(0.6);
    require(desktop.asked == "bluetooth off", "The disc does not turn it off: " + desktop.asked);
    requirePanel(424, "after a control is used");

    // The small ones are only there where the desktop can, one beside the other.
    const auto dark = tiles()[3];
    const auto night = tiles()[4];
    require(dark->isHidden() && night->isHidden(), "There is what the desktop cannot change");
    status.setNightShift(false);
    const double left = night->frame().origin.x;
    status.setDark(true);
    desktop.scene.advance(0.6);
    require(
        dark->isOn() && !night->isOn() && near(dark->frame().origin.x, left) &&
            near(night->frame().origin.x, left + 76) &&
            near(night->frame().origin.y, tiles()[2]->frame().origin.y),
        "The appearance is not in its place"
    );
    desktop.press(at(dark, 32));
    require(desktop.asked == "light", "It does not turn light: " + desktop.asked);
    desktop.press(at(night, 32));
    require(desktop.asked == "night on", "The night does not begin: " + desktop.asked);
    requirePanel(424, "with the appearance");

    // What is done here does not open the island.
    desktop.press(at(slider("Sound"), slider("Sound")->bounds().size.width / 2));
    desktop.audio.output->volume = 0.8;
    desktop.show();
    require(near(slider("Sound")->value(), 0.8), "The slider does not follow the volume");
    require(desktop.island().stage() == Stage::Rest, "The island opens over the controls");
    require(!desktop.bar->volume(), "The volume comes beside the controls");

    // Without a screen of its own the sound takes its place.
    status.setBrightness({});
    desktop.scene.advance(0.6);
    requirePanel(348, "without a screen");
    // Its button to pause, and then with nothing to play.
    const auto pause = [&] {
        const auto player =
            morphglass::testing::all<morphglass::NowPlayingView>(status.controls()->view()).front();
        desktop.asked.clear();
        desktop.press(*player->convertPointToView({70, 111}, desktop.bar->view()));
        desktop.scene.advance(0.6);
        return desktop.asked;
    };
    require(pause() == "player pause", "The song is not paused: " + desktop.asked);
    status.setMedia({});
    desktop.scene.advance(0.6);
    require(pause().empty(), "It plays nothing: " + desktop.asked);
    status.setAudio({});
    status.setBluetooth({});
    desktop.scene.advance(0.6);
    requirePanel(272, "with only Wi-Fi");

    // In its place.
    const auto right = [&](const std::shared_ptr<morphglass::View> &view) {
        return view->convertPointToView({view->bounds().size.width, 0}, desktop.bar->view())->x;
    };
    desktop.asked.clear();
    desktop.press(at(tiles()[0], 110));
    desktop.scene.advance(1.2);
    desktop.requireMenu(Menu::ControlCenter, "after the details of Wi-Fi are asked for");
    require(
        !status.controls() && desktop.asked == "scan" && status.menu()->cell("network home") &&
            near(right(status.menu()->view()), 1512 - 8),
        "The details of Wi-Fi are not in the place of the controls"
    );
    desktop.ask(status.menu()->cell("network work"));
    desktop.scene.advance(0.4);
    require(status.menu()->cell("join") != nullptr, "The details have no pages");
    status.setNetwork({});
    desktop.scene.advance(0.6);
    desktop.requireMenu({}, "after the computer is left without Wi-Fi");

    // A press while the panel opens leaves one of the two, whole.
    status.setNetwork(wifi());
    desktop.scene.tap(desktop.scene.centerOf(status.icon(Menu::ControlCenter)));
    desktop.scene.advance(0.05);
    desktop.press(at(tiles()[0], 110));
    desktop.scene.advance(1.2);
    require(
        status.controls() ? !status.menu() : status.menu()->cell("network home") != nullptr,
        "The panel is left between the controls and the details"
    );
    desktop.key(morphglass::Key::Escape);
    desktop.requireMenu({}, "after a press while it opens");

    // Those of the sound choose where it goes.
    desktop.audio.outputs = {
        {.node = 40, .name = "Speakers", .isDefault = true},
        {.node = 41, .name = "Headphones", .iconName = "audio-headphones"}
    };
    status.setAudio(desktop.audio);
    desktop.tap(status.icon(Menu::ControlCenter));
    desktop.press(at(slider("Sound"), slider("Sound")->bounds().size.width + 56));
    desktop.scene.advance(1.2);
    desktop.requireMenu(Menu::ControlCenter, "after the outputs are asked for");
    const auto mixer = morphglass::testing::all<MixerView>(status.menu()->view()).at(0);
    require(near(mixer->slider("output")->value(), 0.8), "The sound has no volume");
    desktop.tap(status.menu()->cell("output 41"));
    require(desktop.asked == "output 41", "The output is not chosen: " + desktop.asked);
    std::swap(desktop.audio.outputs[0].isDefault, desktop.audio.outputs[1].isDefault);
    desktop.audio.output->volume = 0.3;
    status.setAudio(desktop.audio);
    desktop.scene.advance(0.6);
    require(
        status.menu()->rows().at("output 41").isOn && !status.menu()->rows().at("output 40").isOn &&
            near(mixer->slider("output")->value(), 0.3),
        "The sound does not tell where it goes"
    );

    // Each application has a slider of its own while it sounds, and what mutes it.
    desktop.audio.applications = {{.nodes = {70, 71}, .name = "Radio", .volume = 0.2}};
    status.setAudio(desktop.audio);
    desktop.scene.advance(0.6);
    const auto radio = mixer->slider("application Radio");
    require(radio && near(radio->value(), 0.2), "An application is not in the mixer");
    desktop.press(desktop.scene.centerOf(radio));
    require(
        desktop.changedNodes == std::vector<uint32_t>{70, 71},
        "The slider of an application is that of something else"
    );
    // Dragged with the mouse, even aside, and the menu stays where it is.
    {
        const auto menu = morphglass::testing::all<morphglass::ScrollView>(status.menu()->view()).at(0);
        const auto offset = menu->contentOffset();
        auto point = desktop.scene.centerOf(radio);
        morphglass::PointerEvent event;
        event.identifier = 1;
        event.kind = morphglass::PointerKind::Mouse;
        event.buttons = 1;
        for (int step = 0; step < 12; ++step) {
            event.phase = step == 0    ? morphglass::PointerPhase::Began
                          : step == 11 ? morphglass::PointerPhase::Ended
                                       : morphglass::PointerPhase::Moved;
            event.buttons = step == 11 ? 0 : 1;
            event.location = point;
            event.timestamp = desktop.scene.time;
            morphglass::testing::sendTouch(desktop.scene.scene, event);
            desktop.scene.advance();
            point.x += 5;
            point.y += 6;
        }
        require(desktop.changedVolume > 0.65, "The slider does not go along with the mouse");
        require(menu->contentOffset() == offset, "The menu is scrolled while the slider is dragged");
    }
    desktop.tap(mixer->muteButton("application Radio"));
    require(desktop.asked == "mute 70", "An application cannot be muted: " + desktop.asked);
    desktop.audio.applications[0].muted = true;
    status.setAudio(desktop.audio);
    desktop.scene.advance(0.6);
    require(mixer->slider("application Radio") == radio && radio->value() == 0, "It is not seen muted");
    desktop.audio.applications.clear();
    status.setAudio(desktop.audio);
    desktop.scene.advance(0.6);
    require(!mixer->slider("application Radio"), "What no longer sounds stays in the mixer");

    // And where it could go.
    require(desktop.isSearching, "The sound does not look for what is near");
    BluetoothState near{.isPresent = true, .isOn = true};
    near.devices = {
        {.path = "/2",
         .name = "Speaker",
         .iconName = "audio-card",
         .address = "38:18:4C:00:00:02",
         .isPaired = false},
        {.path = "/3", .name = "Phone", .iconName = "phone", .isPaired = false}
    };
    status.setBluetooth(near);
    status.setReceivers({{.name = "Television", .protocol = Receiver::Protocol::Cast, .hasScreen = true}});
    desktop.scene.advance(0.6);
    require(
        status.menu()->rows().contains("device /2") && !status.menu()->rows().contains("device /3") &&
            !status.menu()->rows().at("Google Cast Television").isEnabled,
        "The sound does not tell where it could go"
    );
    desktop.tap(status.menu()->cell("device /2"));
    require(desktop.asked == "connect /2", "The speaker is not connected: " + desktop.asked);
    desktop.audio.outputs.push_back({.node = 42, .name = "Speaker", .address = "38:18:4C:00:00:02"});
    status.setAudio(desktop.audio);
    require(desktop.asked == "output 42", "The speaker is not heard once it is there: " + desktop.asked);
    desktop.asked.clear();
    status.setAudio(desktop.audio);
    require(desktop.asked.empty(), "The speaker is chosen again");
    near.devices[0].hasFailed = true;
    desktop.audio.outputs.pop_back();
    status.setAudio(desktop.audio);
    desktop.scene.advance(0.6);
    desktop.tap(status.menu()->cell("device /2"));
    status.setBluetooth(near);
    desktop.audio.outputs.push_back({.node = 42, .name = "Speaker", .address = "38:18:4C:00:00:02"});
    desktop.asked.clear();
    status.setAudio(desktop.audio);
    require(desktop.asked.empty(), "A speaker that could not be connected is chosen later");
    desktop.key(morphglass::Key::Escape);
    desktop.requireMenu({}, "after Escape");
    require(!desktop.isSearching, "It looks for what is near without a menu");
    near.devices[0].isConnected = true;
    status.setBluetooth(near);
    desktop.tap(status.icon(Menu::ControlCenter));
    desktop.press(at(slider("Sound"), slider("Sound")->bounds().size.width + 56));
    desktop.scene.advance(1.2);
    require(!desktop.isSearching, "It cuts the sound of the speaker to look for others");
    desktop.key(morphglass::Key::Escape);

    // What they announce, as it was seen in a network.
    const auto television =
        receiverOf("_googlecast._tcp", "TV-11bd", {{"fn", "Living Room"}, {"ca", "264709"}});
    const auto speaker = receiverOf("_raop._tcp", "0412@Kitchen", {{"ft", "0x4A7FCA00,0xBC354BD0"}});
    const auto screen = receiverOf("_airplay._tcp", "[LG] TV", {{"features", "0x7F8AD0,0x38BCF46"}});
    require(
        television == Receiver{"Living Room", Receiver::Protocol::Cast, true} &&
            speaker == Receiver{"Kitchen", Receiver::Protocol::AirPlay, false} &&
            screen == Receiver{"[LG] TV", Receiver::Protocol::AirPlay, true} &&
            receiverOf("_airplay._tcp", std::string("\xFF", 1) + std::string(500, 'a'), {}).name.size() < 80,
        "What a television announces is not understood"
    );
    require(
        bluetoothAddress("bluez_output.38_18_4C_00_00_02.1") == "38:18:4C:00:00:02" &&
            bluetoothAddress("alsa_output.pci").empty(),
        "The address of an output is not understood"
    );
}

// The screen in use is found among those of all the graphics cards.
// Where the controls go in their grid.
void controlGrid() {
    const ControlPlaces some{
        {Control::WiFi, {.width = 2}},
        {Control::Media, {.width = 2, .height = 2}},
        {Control::Bluetooth, {.width = 2}},
        {Control::Dark, {}},
        {Control::NightShift, {.isRemoved = true}},
        {Control::Sound, {.width = 4}}
    };
    const auto at = [](const ControlPlaces &places, Control control, int column, int row) {
        const auto place = places.find(control);
        return place != places.end() && place->second.column == column && place->second.row == row;
    };
    const auto all = arrangeControls(some);
    require(
        all.size() == 5 && at(all, Control::WiFi, 0, 0) && at(all, Control::Media, 2, 0) &&
            at(all, Control::Bluetooth, 0, 1) && at(all, Control::Dark, 0, 2) &&
            at(all, Control::Sound, 0, 3),
        "They do not go to the first place with room"
    );
    const auto move = [&](Control control, int column, int row) {
        auto to = all.at(control);
        to.column = column;
        to.row = row;
        return moveControl(all, control, to);
    };
    // The wide one leaves its place to the two that were beside it.
    auto moved = move(Control::Media, 0, 0);
    require(
        at(moved, Control::Media, 0, 0) && at(moved, Control::WiFi, 2, 0) &&
            at(moved, Control::Bluetooth, 2, 1) && at(moved, Control::Dark, 0, 2) &&
            at(moved, Control::Sound, 0, 3),
        "They do not change places"
    );
    moved = move(Control::Dark, 1, 3);
    require(
        at(moved, Control::Dark, 1, 3) && at(moved, Control::Sound, 0, 2), "The other one does not go near"
    );
    moved = move(Control::Dark, 3, 7);
    require(
        at(moved, Control::Dark, 3, 7) && at(moved, Control::Sound, 0, 3), "One cannot be left by itself"
    );
    // One whose place another one has now.
    require(
        at(arrangeControls({{Control::WiFi, {0, 0, 2}}, {Control::Dark, {1, 0}}}), Control::Dark, 2, 0),
        "Two are in the same place"
    );

    for (const ControlPlace place :
         {ControlPlace{}, {3, 12, 1}, {0, 0, 4}, {0, 4, 2, 1, true}, {2, 3, 2, 2}, {2, 3, 2, 2, true}}) {
        const auto read = controlPlace(numberOf(place));
        require(
            read && read->column == std::max(place.column, 0) && read->row == place.row &&
                read->width == place.width && read->height == place.height &&
                read->isRemoved == place.isRemoved,
            "A place is not kept"
        );
    }
    for (const int64_t number :
         {int64_t(0),
          int64_t(5),
          int64_t(10'004),
          int64_t(20'003),
          int64_t(50'000),
          int64_t(100'000),
          INT64_MIN,
          INT64_MAX}) {
        require(!controlPlace(number), "It is no place: " + std::to_string(number));
    }
}

// "Edit Controls": they are moved, taken away, put back and made larger.
void editing() {
    using Menu = StatusBar::Menu;
    using morphglass::Button;
    Desktop desktop(1512, 900);
    StatusBar &status = desktop.status();
    status.setNetwork(wifi());
    status.setBluetooth({.isPresent = true, .isOn = true});
    status.setBrightness(0.5);
    status.setAudio(desktop.audio);
    status.setDark(false);
    status.setNightShift(false);
    desktop.show();
    desktop.tap(status.icon(Menu::ControlCenter));
    const auto button = [&](const std::string &name) -> std::shared_ptr<Button> {
        for (const auto &each : morphglass::testing::all<Button>(status.controls()->view())) {
            if (each->accessibilityLabel() == name && each->alpha() > 0 && !each->isHidden()) {
                return each;
            }
        }
        return nullptr;
    };
    // The springs take a little longer than the menus.
    const auto press = [&](const std::string &name) {
        desktop.tap(button(name));
        desktop.scene.advance(0.6);
    };
    const auto tile = [&](const std::string &title) {
        for (const auto &each :
             morphglass::testing::all<morphglass::ControlTile>(status.controls()->view())) {
            if (each->title() == title) {
                return each;
            }
        }
        throw std::runtime_error("There is no tile of " + title);
    };
    const auto isAt = [&](const std::string &title, int column, int row) {
        const auto origin = tile(title)->frame().origin;
        const bool isEditing = button("Done") != nullptr;
        const double room = isEditing ? 16 : 8;
        const double pitch = isEditing ? 80 : 76;
        return near(origin.x, room + column * pitch) && near(origin.y, room + row * pitch);
    };
    const auto height = [&] { return status.controls()->view()->bounds().size.height; };
    const auto drag = [&](const std::string &title, lightmorph::Point by) {
        const auto from = desktop.scene.centerOf(tile(title));
        desktop.scene.drag(from, {from.x + by.x, from.y + by.y});
        desktop.scene.advance(1.2);
    };

    // Further than where a button still takes it for a press.
    drag("Focus", {0, -160});
    require(isAt("Focus", 0, 2) && desktop.placed.empty(), "They move without being edited");
    require(near(height(), 424) && !button("Remove Wi-Fi"), "They are edited from the start");
    desktop.asked.clear();
    press("Edit Controls");
    require(
        near(height(), 746) && button("Done") && button("Remove Wi-Fi") && button("Remove Now Playing"),
        "The controls are not edited: " + std::to_string(height())
    );
    // Around each one, all at once.
    const auto rings = [&] {
        return morphglass::testing::all<morphglass::ShapeView>(status.controls()->view())
            .front()
            ->superview();
    };
    std::vector<double> glow;
    for (int step = 0; step < 14; ++step) {
        desktop.scene.advance(0.1);
        glow.push_back(rings()->alpha());
    }
    require(
        std::ranges::max(glow) > 0.9 && std::ranges::min(glow) < 0.35,
        "The tiles do not glow: " + std::to_string(std::ranges::min(glow)) + " to " +
            std::to_string(std::ranges::max(glow))
    );
    desktop.press(desktop.scene.centerOf(tile("Bluetooth")));
    require(desktop.asked.empty(), "They are used while they are edited: " + desktop.asked);

    drag("Focus", {0, -70});
    require(
        isAt("Focus", 0, 1) && isAt("Bluetooth", 0, 2) && isAt("Wi-Fi", 0, 0), "They do not change places"
    );
    require(
        desktop.placed.size() == 8 && desktop.placed.at(Control::Focus) == ControlPlace{0, 1, 2, 1} &&
            desktop.placed.at(Control::Bluetooth) == ControlPlace{0, 2, 2, 1},
        "Their places are not told"
    );
    // By the grip at its corner, to the nearest of its sizes.
    const auto stretch = [&](const std::string &title, double by) {
        const auto frame = tile(title)->frame();
        const auto grip = *status.controls()->view()->convertPointToView(
            {frame.origin.x + frame.size.width - 8, frame.origin.y + frame.size.height - 8},
            desktop.bar->view()
        );
        desktop.scene.drag(grip, {grip.x + by, grip.y});
        desktop.scene.advance(1.2);
        return tile(title)->bounds().size.width;
    };
    require(
        near(stretch("Focus", -60), 64) && isAt("Focus", 0, 1) &&
            desktop.placed.at(Control::Focus) == ControlPlace{0, 1, 1, 1},
        "It is not made narrower"
    );
    require(near(stretch("Focus", 30), 64), "It does not go back to its size");
    // At the end of its row there is only room at the other side.
    {
        using morphglass::PointerPhase;
        const auto night = tile("Night Shift");
        const auto frame = night->frame();
        const auto grip = *status.controls()->view()->convertPointToView(
            {frame.origin.x + frame.size.width - 8, frame.origin.y + frame.size.height - 8},
            desktop.bar->view()
        );
        desktop.scene.send(PointerPhase::Began, grip);
        // The first ten are those that make it a drag.
        desktop.scene.send(PointerPhase::Moved, {grip.x - 60, grip.y});
        desktop.scene.advance(1);
        require(
            near(night->bounds().size.width, 114) && near(night->frame().origin.x, frame.origin.x - 50),
            "The last one does not grow: " + std::to_string(night->bounds().size.width) + " at " +
                std::to_string(night->frame().origin.x)
        );
        desktop.scene.send(PointerPhase::Moved, grip);
        desktop.scene.send(PointerPhase::Ended, grip);
        desktop.scene.advance(1.2);
        require(isAt("Night Shift", 3, 2) && isAt("Dark Mode", 2, 2), "They do not go back");
    }
    require(near(stretch("Focus", 300), 144) && isAt("Focus", 0, 1), "It is not made wider");
    // It goes with the pointer, a little further than its sizes, and over the others.
    {
        using morphglass::PointerPhase;
        const auto focus = tile("Focus");
        const auto frame = focus->frame();
        const auto grip = *status.controls()->view()->convertPointToView(
            {frame.origin.x + frame.size.width - 8, frame.origin.y + frame.size.height - 8},
            desktop.bar->view()
        );
        desktop.scene.send(PointerPhase::Began, grip);
        const auto sizeAt = [&](double x, double y) {
            desktop.scene.send(PointerPhase::Moved, {grip.x + x, grip.y + y});
            desktop.scene.advance(1);
            return focus->bounds().size;
        };
        require(
            near(sizeAt(-30, 0).width, 124) && near(sizeAt(-70, 0).width, 84),
            "It does not go with the pointer: " + std::to_string(focus->bounds().size.width)
        );
        require(focus->tileSize() == morphglass::ControlTileSize::Small, "It has a name without room for it");
        const double past = sizeAt(-300, 0).width;
        require(past < 64 && past > 50, "It goes too far: " + std::to_string(past));
        const auto all = status.controls()->view()->subviews();
        require(all[all.size() - 2] == focus, "It is not over the others");
        const double half = sizeAt(0, 40).height;
        const double whole = sizeAt(0, 80).height;
        require(
            near(half, 104) && near(whole, 144) && focus->tileSize() == morphglass::ControlTileSize::Large &&
                isAt("Bluetooth", 0, 5),
            "It is not made taller: " + std::to_string(half) + ", " + std::to_string(whole) + ", " +
                std::to_string(static_cast<int>(focus->tileSize())) + ", Bluetooth at " +
                std::to_string(tile("Bluetooth")->frame().origin.x) + ", " +
                std::to_string(tile("Bluetooth")->frame().origin.y)
        );
        desktop.scene.send(PointerPhase::Moved, grip);
        desktop.scene.send(PointerPhase::Ended, grip);
        desktop.scene.advance(1.2);
        require(near(focus->bounds().size.width, 144), "It does not go back to where it was");
    }
    const auto badge = button("Remove Wi-Fi");
    const double radius = status.controls()->cornerRadius();
    require(
        std::hypot(radius - badge->center().x, radius - badge->center().y) + badge->bounds().size.width / 2 <
            radius,
        "The corner of the panel cuts a button"
    );
    // A little one goes back.
    desktop.placed.clear();
    drag("Focus", {20, 15});
    require(isAt("Focus", 0, 1) && desktop.placed.empty(), "It does not go back to its place");
    // Out of the panel, and with its button.
    drag("Dark Mode", {-600, 0});
    require(
        desktop.placed.at(Control::Dark).isRemoved && button("Add Dark Mode") && isAt("Night Shift", 3, 2),
        "It is not taken away"
    );
    press("Remove Night Shift");
    require(desktop.placed.at(Control::NightShift).isRemoved, "The button does not take it away");
    // From under the others to a place, and to the first one with room.
    const auto others = tile("Night Shift")->frame();
    drag("Night Shift", {16 + 3 * 80 - others.origin.x, 16 + 5 * 80 - others.origin.y});
    require(isAt("Night Shift", 3, 5), "It is not put where it is dragged to");
    press("Add Dark Mode");
    require(
        isAt("Dark Mode", 2, 2) && !desktop.placed.at(Control::Dark).isRemoved && !button("Add Dark Mode"),
        "It is not put back"
    );

    // The menu of the other button of the mouse.
    const auto choose = [&](const std::string &title, const std::string &name) {
        const auto controls = status.controls();
        morphglass::ContextMenuInteraction interaction(controls);
        const auto menu = controls->configurationForMenuAtLocation(interaction, tile(title)->center())
                              ->actionProvider()({});
        std::vector<std::shared_ptr<morphglass::MenuElement>> elements = menu->children();
        for (size_t index = 0; index < elements.size(); ++index) {
            if (const auto group = std::dynamic_pointer_cast<morphglass::Menu>(elements[index])) {
                const auto &inner = group->children();
                elements.insert(elements.end(), inner.begin(), inner.end());
            } else if (elements[index]->title() == name) {
                std::static_pointer_cast<morphglass::Action>(elements[index])->performWithSender(nullptr);
                desktop.scene.advance(1.2);
                return;
            }
        }
        throw std::runtime_error("The menu has no " + name);
    };
    choose("Wi-Fi", "Small");
    require(
        near(tile("Wi-Fi")->bounds().size.width, 64) && isAt("Wi-Fi", 0, 0) && isAt("Focus", 0, 1),
        "It is not made small"
    );
    choose("Dark Mode", "Medium");
    require(
        near(tile("Dark Mode")->bounds().size.width, 144) && isAt("Dark Mode", 2, 2), "It is not made wide"
    );
    choose("Dark Mode", "Large");
    require(
        near(tile("Dark Mode")->bounds().size.height, 144) &&
            desktop.placed.at(Control::Dark) == ControlPlace{2, 2, 2, 2},
        "It is not made large"
    );
    choose("Dark Mode", "Medium");
    // One that is not there at first, by a press anywhere on it.
    desktop.tap(tile("Wallpapers"));
    desktop.scene.advance(1.2);
    require(
        !desktop.placed.at(Control::Wallpapers).isRemoved && button("Remove Wallpapers") &&
            !desktop.placed.contains(Control::Timer),
        "It is not added"
    );
    press("Remove Wallpapers");
    require(desktop.placed.at(Control::Wallpapers).isRemoved, "It cannot be taken away again");
    choose("Bluetooth", "Remove");
    require(button("Add Bluetooth") != nullptr, "The menu does not take it away");

    // They stay as they are after this, also with something that comes later or is not there any more.
    desktop.scene.tap(desktop.scene.centerOf(button("Done")));
    desktop.scene.advance(0.25);
    require(tile("Bluetooth")->isHidden(), "The glass of those to add stays after the panel is gone");
    desktop.scene.advance(0.6);
    require(!button("Remove Wi-Fi"), "They are still edited");
    desktop.key(morphglass::Key::Escape);
    status.setNightShift({});
    desktop.tap(status.icon(Menu::ControlCenter));
    require(
        isAt("Focus", 0, 1) && isAt("Dark Mode", 2, 2) && tile("Bluetooth")->isHidden() &&
            tile("Night Shift")->isHidden() && near(tile("Wi-Fi")->bounds().size.width, 64),
        "They are not where they were left"
    );
    status.setNightShift(true);
    require(isAt("Night Shift", 3, 5), "One that comes back is in another place");

    // What is kept may be of another version.
    status.setControlLayout({.panels = {{{{Control::Sound, {3, 0, 1}}, {Control::WiFi, {1, 0, 2}}}}}});
    desktop.scene.advance(0.6);
    require(isAt("Wi-Fi", 1, 0), "A place is not taken from what was kept");
}

// Who uses the microphone and the camera, in the header and over the tiles.
void captures() {
    using Menu = StatusBar::Menu;
    Desktop desktop(1512, 900);
    StatusBar &status = desktop.status();
    status.setNetwork(wifi());
    status.setAudio(desktop.audio);
    desktop.show();
    const auto button = status.icon(Menu::ControlCenter);
    const double width = button->bounds().size.width;
    require(button->accessibilityValue().empty(), "Something is told of nobody");
    desktop.tap(button);
    const double height = status.controls()->view()->bounds().size.height;
    const auto first = [&] {
        return morphglass::testing::all<morphglass::ControlTile>(status.controls()->view()).front()->frame();
    };
    const double top = first().origin.y;

    desktop.audio.listeners = {"Discord", "OBS Studio"};
    status.setAudio(desktop.audio);
    status.setCameraPrograms({"OBS Studio"});
    desktop.scene.advance(0.6);
    require(
        button->accessibilityValue() ==
            "Discord is using the microphone, OBS Studio is using the camera and the microphone",
        "It is not told who: " + button->accessibilityValue()
    );
    require(button->bounds().size.width > width, "The dot has no room");
    require(
        near(status.controls()->view()->bounds().size.height, height + 24) &&
            near(first().origin.y, top + 24),
        "The programs are not beside each other over the tiles"
    );
    desktop.audio.listeners.push_back("A Program with a Long Name");
    status.setAudio(desktop.audio);
    desktop.scene.advance(0.6);
    require(near(first().origin.y, top + 48), "Those that do not fit are not under the others");
    // Through PipeWire it is the same.
    status.setCameraPrograms({});
    desktop.audio.listeners.clear();
    desktop.audio.watchers = {"Camera"};
    status.setAudio(desktop.audio);
    require(button->accessibilityValue() == "Camera is using the camera", "A camera of PipeWire is not told");
    desktop.audio.watchers.clear();
    status.setAudio(desktop.audio);
    desktop.scene.advance(0.6);
    require(
        button->accessibilityValue().empty() && near(button->bounds().size.width, width) &&
            near(status.controls()->view()->bounds().size.height, height) && near(first().origin.y, top),
        "They stay after they end"
    );
}

// The files of a folder stand for the cameras.
void cameras() {
    const auto folder =
        std::filesystem::temp_directory_path() / ("dewmorph-cameras-" + std::to_string(getpid()));
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "video0") << "";
    std::ofstream(folder / "other") << "";
    std::vector<std::string> told;
    int times = 0;
    {
        CameraService service(
            [&](const auto &programs) {
                told = programs;
                ++times;
            },
            folder
        );
        // What the service tells comes with the events of the main thread.
        const auto wait = [&](int count) {
            for (int tries = 0; times < count && tries < 300; ++tries) {
                SDL_PumpEvents();
                usleep(10'000);
            }
            require(times == count, "The cameras are not told of: " + std::to_string(times));
        };
        usleep(100'000);
        // A look at it is not a use.
        std::ifstream(folder / "video0").get();
        std::ifstream other(folder / "other");
        usleep(500'000);
        SDL_PumpEvents();
        require(times == 0, "A camera is told of that nobody has");
        std::ifstream camera(folder / "video0");
        wait(1);
        require(told.size() == 1 && told[0] == "DewmorphTests", "It is not told who has the camera");
        camera.close();
        wait(2);
        require(told.empty(), "The camera stays in use");
        // One that comes later.
        std::ofstream(folder / "video1") << "";
        usleep(500'000);
        std::ifstream later(folder / "video1");
        wait(3);
        require(told.size() == 1, "A new camera is not seen");
    }
    std::filesystem::remove_all(folder);
}

void screenshots() {
    using Menu = StatusBar::Menu;
    Desktop desktop(1512, 900);
    StatusBar &status = desktop.status();
    status.setNetwork(wifi());
    status.setBluetooth({.isPresent = true, .isOn = true});
    status.setDark(false);
    status.setNightShift(false);
    status.setBrightness(0.5);
    status.setAudio(desktop.audio);
    desktop.show();
    const auto tile = [&] {
        for (const auto &each :
             morphglass::testing::all<morphglass::ControlTile>(status.controls()->view())) {
            if (each->title() == "Screenshot") {
                return each;
            }
        }
        throw std::runtime_error("There is no tile for a screenshot");
    };
    // Where the screen cannot be seen there is none.
    desktop.tap(status.icon(Menu::ControlCenter));
    require(tile()->isHidden(), "It offers a picture of a screen that cannot be seen");
    desktop.key(morphglass::Key::Escape);

    desktop.picture = morphglass::Image::fromSource(
        std::make_shared<Pixels>(4, 2, std::vector<uint32_t>(8, 0xff204060), true), 1
    );
    desktop.tap(status.icon(Menu::ControlCenter));
    const auto place = [&](const std::shared_ptr<morphglass::View> &view) {
        return *view->convertPointToView({}, status.controls()->view());
    };
    const auto requireBeside = [&](const std::string &name) {
        for (const auto &slider : morphglass::testing::all<morphglass::Slider>(status.controls()->view())) {
            if (slider->accessibilityLabel() == name) {
                const double below = place(slider).y - place(tile()).y;
                require(
                    !tile()->isHidden() && near(place(tile()).x, 236) && below > 0 && below < 64 &&
                        place(slider).x + slider->bounds().size.width < 236,
                    "The screenshot is not beside " + name
                );
                return;
            }
        }
        throw std::runtime_error("There is no slider of " + name);
    };
    requireBeside("Display");
    status.setBrightness({});
    desktop.scene.advance(0.6);
    requireBeside("Sound");

    // What chooses it comes once there is no menu, for its glass not to have it behind.
    // One picture for what is taken, and another that goes on for the glass.
    desktop.pictured.clear();
    desktop.scene.tap(desktop.scene.centerOf(tile()));
    desktop.scene.advance(0.1);
    require(desktop.pictured.empty() && !desktop.bar->capture(), "The controls are behind the glass");
    desktop.scene.advance(1);
    require(
        !status.controls() && desktop.pictured.size() == 2 && desktop.pictured[0].size.width == 1512 &&
            desktop.pictured[0].size.height >= 900 && desktop.bar->capture() && desktop.isTall &&
            desktop.captures && desktop.asked.empty(),
        "The tile does not open what chooses it"
    );
    desktop.key(morphglass::Key::Return);
    require(
        !desktop.bar->capture() && desktop.asked == "screenshot" && !desktop.wasOpen && !desktop.isTall &&
            !desktop.captures && desktop.taken->part.size.width == 0 && !desktop.screenshot.cornerRadius,
        "There is no picture of the whole screen: " + desktop.asked
    );
    const auto show = [&] {
        desktop.saved("one.png", desktop.picture);
        desktop.scene.advance(1);
    };
    show();
    const auto corner = desktop.thumbnailInput;
    require(
        desktop.bar->thumbnail() && desktop.isTall && !desktop.captures &&
            near(corner.origin.x + corner.size.width, 1496) &&
            near(corner.origin.y + corner.size.height, 884) && near(corner.size.width, 186) &&
            near(corner.size.height, 126),
        "The thumbnail is not in its corner"
    );
    const auto behind = [&] {
        return morphglass::testing::all<morphglass::BackdropSourceView>(desktop.bar->view()).size();
    };
    require(desktop.bar->thumbnail()->effect() && behind() == 1, "The thumbnail is not on glass");
    // It stays while the pointer is there, and under a menu that closes.
    const lightmorph::Point middle{corner.origin.x + corner.size.width / 2, corner.origin.y + 48};
    desktop.hover(middle);
    desktop.scene.advance(11);
    require(desktop.bar->thumbnail() != nullptr, "It leaves under the pointer");
    desktop.tap(status.icon(Menu::Clock));
    desktop.key(morphglass::Key::Escape);
    require(desktop.isTall, "The panel leaves the thumbnail without room");
    desktop.hover({700, 500});
    desktop.scene.advance(6);
    require(desktop.bar->thumbnail() != nullptr, "It leaves too soon");
    desktop.scene.advance(3);
    require(
        !desktop.bar->thumbnail() && !desktop.isTall && desktop.thumbnailInput.size.width == 0, "It stays"
    );

    show();
    desktop.press(middle);
    desktop.scene.advance(1);
    require(
        desktop.asked == "edit one.png" && !desktop.bar->thumbnail() && !desktop.captures && !desktop.isTall,
        "A press does not open it"
    );
    // A video is of another application.
    desktop.saved("one.mp4", desktop.picture);
    desktop.scene.advance(1);
    desktop.press(middle);
    desktop.scene.advance(1);
    require(desktop.asked == "open one.mp4", "A video does not open");
    // Its tools, at its foot.
    for (int index = 0; const char *asked : {"edit one.png", "show one.png", "remove one.png"}) {
        show();
        desktop.press({corner.origin.x + 33 + 60 * index++, corner.origin.y + corner.size.height - 15});
        desktop.scene.advance(1);
        require(
            desktop.asked == asked && !desktop.bar->thumbnail(),
            std::string("A tool does not ") + asked + ", but " + desktop.asked
        );
    }
    desktop.saved("", desktop.picture);
    desktop.scene.advance(1);
    require(near(desktop.thumbnailInput.size.height, 96), "One that is in no folder has tools");
    desktop.saved("", nullptr);
    desktop.scene.advance(1);
    // A drag to the edge sends it away, and a short one does not.
    show();
    desktop.asked.clear();
    desktop.scene.drag(middle, {middle.x + 30, middle.y});
    desktop.scene.advance(0.6);
    require(
        desktop.bar->thumbnail() && near(desktop.bar->thumbnail()->frame().origin.x, corner.origin.x, 0.5),
        "It does not go back to its corner"
    );
    desktop.scene.drag(middle, {middle.x + 80, middle.y});
    desktop.scene.advance(1);
    require(!desktop.bar->thumbnail() && desktop.asked.empty(), "It cannot be dragged away");
    // One to anywhere else takes it to a window, or to the island, which says so from the start.
    show();
    desktop.scene.drag(middle, {middle.x - 60, middle.y - 60});
    desktop.scene.advance(0.8);
    require(
        desktop.asked == "drag one.png" && desktop.island().notice() == "Add Photo" &&
            desktop.island().stage() == Stage::Notice,
        "It cannot be taken to a window: " + desktop.asked
    );
    desktop.dragEnded(false);
    desktop.scene.advance(0.8);
    require(
        desktop.bar->thumbnail() && desktop.island().stage() == Stage::Rest, "It is gone when nobody takes it"
    );
    desktop.scene.drag(middle, {middle.x - 60, middle.y - 60});
    desktop.dragEnded(true);
    desktop.scene.advance(1);
    require(!desktop.bar->thumbnail(), "It stays after a window has it");
    // One that cannot be kept is not there.
    show();
    desktop.saved("one.png", nullptr);
    desktop.scene.advance(1);
    require(!desktop.bar->thumbnail() && !desktop.isTall && behind() == 0, "It shows one that is not kept");

    using namespace std::chrono_literals;
    const auto folder =
        std::filesystem::temp_directory_path() / ("dewmorph-screenshots-" + std::to_string(getpid()));
    const auto time = std::chrono::local_days(2026y / 12 / 28) + 9h + 5min + 7s;
    const auto file = screenshotFile(folder, time);
    require(file.filename() == "Screenshot 2026-12-28 at 09.05.07.png", "Another name: " + file.string());
    require(writePicture(*desktop.picture, file), "It is not written");
    require(
        screenshotFile(folder, time).filename() == "Screenshot 2026-12-28 at 09.05.07 (2).png",
        "One takes the place of another"
    );
    const auto kept = loadImage(file);
    std::vector<uint8_t> bytes;
    require(
        kept && kept->pixelSize().width == 4 && kept->pixelSize().height == 2 &&
            kept->source()->rasterize(4, 2, {4, 2}, bytes) && bytes[0] == 0x60 && bytes[1] == 0x40 &&
            bytes[2] == 0x20,
        "The colors are others"
    );
    require(
        std::distance(std::filesystem::directory_iterator(folder), {}) == 1, "Something unfinished is left"
    );
    require(
        !writePicture(*desktop.picture, "/proc/nowhere/one.png"), "It says that it is where it cannot be"
    );
    std::filesystem::remove_all(folder);

    const auto small = shrunk(
        morphglass::Image::fromSource(
            std::make_shared<Pixels>(4, 2, std::vector<uint32_t>{0, 0x10, 0, 0, 0x20, 0x30, 0, 0}, true), 1
        ),
        2
    );
    require(
        small->pixelSize().width == 2 && small->pixelSize().height == 1 &&
            small->source()->rasterize(2, 1, {2, 1}, bytes) && bytes[0] == 0x18 && bytes[4] == 0,
        "A small one is not the average"
    );
    require(!shrunk(loadImage("/dev/null"), 2), "There is a small one of none");

    // An icon that fills its file and one with room around it are as large, with an edge that is not cut.
    const auto sideOf = [&](int room) {
        constexpr int side = 300;
        std::vector<uint32_t> values(side * side);
        for (int y = room; y < side - room; ++y) {
            std::fill_n(values.begin() + y * side + room, side - 2 * room, 0xFFFFFFFF);
        }
        const auto icon = fitted(
            morphglass::Image::fromSource(std::make_shared<Pixels>(side, side, std::move(values), false)), 128
        );
        require(icon->pixelSize().width == 128, "An icon is not of its size");
        icon->source()->rasterize(128, 128, {128, 128}, bytes);
        double sum = 0;
        for (size_t x = 0; x < 128; ++x) {
            sum += bytes[(64 * 128 + x) * 4 + 3] / 255.0;
        }
        require(bytes[64 * 128 * 4 + 3] == 0, "An icon reaches the edge of its picture");
        return sum;
    };
    require(
        std::abs(sideOf(0) - 103) < 1 && std::abs(sideOf(80) - 103) < 1, "The icons are of different sizes"
    );
    const auto nothing = morphglass::Image::fromSource(
        std::make_shared<Pixels>(2, 2, std::vector<uint32_t>(4), false)
    );
    require(fitted(nothing, 8) == nothing && !fitted(nullptr, 8), "There is one of nothing");
}

// What Shift-Command-5 and Shift-Command-4 show on a Mac.
void choosing() {
    using morphglass::Key;
    using Menu = StatusBar::Menu;
    Desktop desktop(1512, 900);
    desktop.show();
    desktop.picture = morphglass::Image::fromSource(
        std::make_shared<Pixels>(4, 2, std::vector<uint32_t>(8, 0xff204060), true), 1
    );
    const auto open = [&](const char *word = "screenshot") {
        desktop.asked.clear();
        desktop.taken.reset();
        desktop.bar->hear(word);
        desktop.scene.advance(1);
        require(desktop.bar->capture() && desktop.captures && desktop.isTall, "It does not open");
    };
    const auto capture = [&] { return desktop.bar->capture(); };
    const auto button = [&](const std::string &name) -> std::shared_ptr<morphglass::View> {
        for (const auto &each : morphglass::testing::all<morphglass::Button>(capture()->bar())) {
            if (each->accessibilityLabel() == name) {
                return each;
            }
        }
        return nullptr;
    };
    const auto isPart = [&](double x, double y, double width, double height) {
        const auto part = capture()->part();
        return near(part.origin.x, x) && near(part.origin.y, y) && near(part.size.width, width) &&
               near(part.size.height, height);
    };
    const auto requireGone = [&](const std::string &when) {
        require(
            !capture() && !desktop.isTall && !desktop.captures && desktop.captureInput.size.width == 0 &&
                desktop.pointer == Pointer::Arrow,
            "It stays " + when
        );
    };
    const auto requireTaken = [&](CaptureMode mode, const std::string &when) {
        requireGone(when);
        require(
            desktop.asked == "screenshot" && desktop.taken && desktop.taken->mode == mode && !desktop.wasOpen,
            "Something else is taken " + when + ": " + desktop.asked
        );
    };

    // Other words are of others, and a key that repeats opens one.
    desktop.bar->hear("lock");
    require(
        std::exchange(desktop.asked, "") ==
            "session " + std::to_string(static_cast<int>(SessionAction::Lock)),
        "The key does not lock the screen"
    );
    // The notification center comes in the place of what is open, and goes with the same key.
    for (const char *before : {"", "search"}) {
        desktop.bar->hear(before);
        desktop.scene.advance(1);
        desktop.bar->hear("notifications");
        desktop.scene.advance(1);
        require(
            desktop.bar->status()->notificationCenter() && !desktop.bar->launcher() && desktop.captures,
            std::string("The key does not open the notifications after ") + before
        );
        desktop.bar->hear("notifications");
        desktop.scene.advance(1);
        require(
            !desktop.bar->status()->notificationCenter() && !desktop.isTall && !desktop.captures,
            "The key does not close the notifications"
        );
    }
    desktop.bar->hear("other");
    desktop.scene.advance(1);
    require(!capture() && !desktop.isTall, "It opens with any word");
    desktop.bar->hear("screenshot");
    desktop.bar->hear("screenshot");
    desktop.scene.advance(1);
    const auto isCapture = [](const auto &view) {
        return std::dynamic_pointer_cast<CaptureView>(view) != nullptr;
    };
    require(std::ranges::count_if(desktop.bar->view()->subviews(), isCapture) == 1, "There are two");
    const auto place = capture()->bar()->frame();
    require(
        near(place.origin.x * 2 + place.size.width, 1512, 1) &&
            near(place.origin.y + place.size.height, 900 - 72) && near(place.size.height, 52),
        "The bar is out of its place"
    );
    desktop.key(Key::Escape);
    requireGone("after Escape");
    require(desktop.asked.empty(), "It takes one after Escape");

    // The screen, with a press anywhere.
    open();
    desktop.hover({700, 400});
    require(desktop.pointer == Pointer::Camera, "The pointer is not a camera");
    desktop.hover(desktop.scene.centerOf(button("Options")));
    require(desktop.pointer == Pointer::Arrow, "The bar has another pointer");
    desktop.press({700, 400});
    desktop.scene.advance(0.6);
    requireTaken(CaptureMode::Screen, "after a press on the screen");

    // A window: that over the others, with its shadow unless Option is down.
    open();
    desktop.tap(button("Capture Selected Window"));
    require(desktop.keptCapture.mode == CaptureMode::Window, "The mode is not kept");
    require(button("Capture")->isHidden(), "There is a button for a window");
    desktop.hover({600, 350});
    require(capture()->windowUnder() && capture()->windowUnder()->identifier == "front", "Another is over");
    desktop.hover({900, 600});
    require(capture()->windowUnder()->identifier == "back", "It does not follow the pointer");
    desktop.hover({50, 600});
    require(!capture()->windowUnder(), "There is a window where there is none");
    desktop.press({50, 600});
    desktop.scene.advance(0.6);
    require(capture() && !desktop.taken, "It takes what is not a window");
    desktop.press({600, 350});
    desktop.scene.advance(0.6);
    requireTaken(CaptureMode::Window, "after a press on a window");
    require(
        desktop.taken->window == "front" && desktop.screenshot.cornerRadius == 10 &&
            desktop.screenshot.hasShadow,
        "It is not as the window is"
    );
    open();
    for (const auto phase : {morphglass::PointerPhase::Began, morphglass::PointerPhase::Ended}) {
        morphglass::PointerEvent press{.identifier = 1, .phase = phase, .location = {900, 600}};
        press.timestamp = desktop.scene.time;
        press.modifiers = static_cast<uint32_t>(morphglass::KeyModifierFlags::Alternate);
        morphglass::testing::sendTouch(desktop.scene.scene, press);
        desktop.scene.advance();
    }
    desktop.scene.advance(0.6);
    requireTaken(CaptureMode::Window, "after a press with Option");
    require(desktop.taken->window == "back" && !desktop.screenshot.hasShadow, "It has a shadow");

    // A part, that is moved, made larger, drawn again, and there the next time.
    open();
    desktop.tap(button("Capture Selected Portion"));
    require(isPart(378, 225, 756, 450), "It does not start in the middle");
    desktop.hover({700, 400});
    require(desktop.pointer == Pointer::Move, "It does not show that it moves");
    desktop.hover({378, 225});
    require(desktop.pointer == Pointer::Falling, "It does not show how it grows");
    desktop.hover({1134, 400});
    require(desktop.pointer == Pointer::LeftRight, "It does not show that a side moves");
    desktop.scene.drag({700, 400}, {600, 380});
    require(isPart(278, 205, 756, 450), "It does not move");
    desktop.scene.drag({700, 400}, {-400, 380});
    require(isPart(0, 185, 756, 450), "It leaves the screen");
    desktop.scene.drag({756, 635}, {800, 700});
    require(isPart(0, 185, 800, 515), "It does not grow");
    desktop.scene.drag({800, 400}, {-100, 400});
    require(isPart(0, 185, 20, 515), "It can be lost");
    desktop.press({1200, 400});
    require(isPart(0, 185, 20, 515), "A press beside it loses it");
    desktop.scene.drag({900, 600}, {500, 300});
    require(isPart(500, 300, 400, 300), "Another cannot be drawn");
    desktop.key(Key::Return);
    requireTaken(CaptureMode::Part, "after Return");
    require(desktop.taken->part.origin.x == 500 && desktop.taken->part.size.width == 400, "Another part");
    open();
    require(isPart(500, 300, 400, 300), "The part is forgotten");

    // Its menu does one thing and closes.
    const auto choose = [&](const std::string &row) {
        desktop.tap(button("Options"));
        require(capture()->menu() != nullptr, "There are no options");
        desktop.tap(capture()->menu()->cell(row));
        desktop.scene.advance(0.4);
    };
    choose("Clipboard");
    require(!capture()->menu() && desktop.keptCapture.goesToClipboard, "It does not choose the clipboard");
    desktop.tap(button("Options"));
    desktop.key(Key::Escape);
    require(capture() && !capture()->menu(), "Escape closes more than the menu");
    desktop.tap(button("Options"));
    desktop.press({100, 400});
    desktop.scene.advance(1);
    require(
        capture() && !capture()->menu() && isPart(500, 300, 400, 300) && !desktop.taken,
        "A press beside the menu does more than close it"
    );
    desktop.tap(button("Capture Entire Screen"));
    desktop.tap(button("Options"));
    desktop.press({100, 400});
    desktop.scene.advance(1);
    require(capture() && !capture()->menu() && !desktop.taken, "A press beside the menu takes the screen");
    desktop.tap(button("Capture Selected Portion"));
    choose("5 Seconds");
    require(desktop.keptCapture.delay == 5 && desktop.keptCapture.goesToClipboard, "It loses the others");
    choose("Other Location");
    requireGone("under the dialog");
    require(desktop.asked == "choose a folder", "There is no dialog");
    desktop.chooseFolder("/elsewhere");
    desktop.scene.advance(1);
    require(
        capture() && desktop.keptCapture.folder == "/elsewhere" && !desktop.keptCapture.goesToClipboard,
        "It does not come back with the folder"
    );

    // While it waits the screen can be used, but for the bar.
    desktop.key(Key::Return);
    require(
        capture() && capture()->isWaiting() && !desktop.captures && desktop.isTall &&
            near(desktop.captureInput.size.width, place.size.width) && !desktop.taken,
        "The screen cannot be used while it waits"
    );
    desktop.key(Key::Return);
    desktop.scene.advance(3);
    require(capture() && !desktop.taken, "It does not wait");
    desktop.scene.advance(2);
    requireTaken(CaptureMode::Part, "after five seconds");
    require(desktop.screenshot.folder == "/elsewhere", "It goes to another folder");
    open();
    desktop.key(Key::Return);
    desktop.tap(button("Close"));
    desktop.scene.advance(6);
    requireGone("after it is closed");
    require(!desktop.taken, "It takes one that was cancelled");
    open();
    choose("None");
    choose("Show Floating Thumbnail");
    desktop.key(Key::Return);
    desktop.saved("one.png", desktop.picture);
    desktop.scene.advance(1);
    require(!desktop.bar->thumbnail(), "There is a thumbnail that is not wanted");

    // The bar goes where it is dragged, and not out of the screen.
    open();
    const auto start = capture()->bar()->frame();
    const lightmorph::Point edge{start.origin.x + start.size.width / 2, start.origin.y + 3};
    desktop.scene.drag(edge, {edge.x - 2000, edge.y - 200});
    const auto end = capture()->bar()->frame();
    require(
        near(end.origin.x, 0, 1) && near(end.origin.y, start.origin.y - 200, 12), "The bar does not move"
    );
    choose("Show Floating Thumbnail");
    desktop.key(Key::Escape);

    // The screen stays as it was, and that is what is taken: nothing more is asked for. Not after a while,
    // nor in a video.
    const auto small = std::exchange(
        desktop.picture,
        morphglass::Image::fromSource(
            std::make_shared<Pixels>(3024, 1800, std::vector<uint32_t>(3024 * 1800, 0xff204060), true), 2
        )
    );
    open();
    require(!capture()->isFrozen(), "The screen stays without being asked to");
    choose("Freeze Screen");
    require(capture()->isFrozen() && desktop.keptCapture.freezes, "The screen does not stay");
    desktop.tap(button("Record Entire Screen"));
    require(!capture()->isFrozen(), "The screen stays for a video");
    desktop.tap(button("Capture Entire Screen"));
    desktop.key(Key::Return);
    desktop.scene.advance(0.6);
    requireGone("after what stays is taken");
    require(
        desktop.asked == "screenshot" && !desktop.taken && desktop.screenshot.picture == desktop.picture,
        "What is taken is not what stays"
    );
    open("screenshot-part");
    require(capture()->isFrozen(), "The screen does not stay under the cross");
    desktop.scene.drag({200, 250}, {500, 450});
    desktop.scene.advance(0.6);
    require(
        !desktop.taken && desktop.screenshot.picture->size().width == 300 &&
            desktop.screenshot.picture->pixelSize().height == 400,
        "Another part of what stays is taken"
    );
    open();
    desktop.tap(button("Capture Selected Window"));
    desktop.press({600, 350});
    desktop.scene.advance(0.6);
    const auto front = std::ranges::find(desktop.windows, "front", &DesktopWindow::identifier);
    require(
        !desktop.taken && desktop.screenshot.cornerRadius == 10 &&
            near(desktop.screenshot.picture->size().width, front->frame.size.width),
        "A window of what stays is not taken"
    );
    open();
    desktop.tap(button("Capture Entire Screen"));
    choose("5 Seconds");
    desktop.key(Key::Return);
    require(capture()->isWaiting() && !capture()->isFrozen(), "It stays while it waits");
    desktop.scene.advance(6);
    requireTaken(CaptureMode::Screen, "after what stayed");
    open();
    choose("None");
    choose("Freeze Screen");
    desktop.tap(button("Capture Selected Portion"));
    desktop.key(Key::Escape);
    desktop.picture = small;

    // The cross takes what it draws, and the space bar changes it for a window.
    open("screenshot-part");
    require(!capture()->bar() && desktop.pointer == Pointer::Cross, "There is no cross");
    desktop.press({300, 300});
    require(capture() && !desktop.taken, "A press takes something");
    desktop.scene.drag({200, 250}, {500, 450});
    desktop.scene.advance(0.6);
    requireTaken(CaptureMode::Part, "after it is drawn");
    require(desktop.taken->part.origin.x == 200 && desktop.taken->part.size.height == 200, "Another part");
    open("screenshot-part");
    desktop.key(Key::Space);
    desktop.press({600, 350});
    desktop.scene.advance(0.6);
    requireTaken(CaptureMode::Window, "after the space bar");
    open();
    require(isPart(500, 300, 400, 300), "The cross changes what the bar has");
    desktop.key(Key::Escape);
    desktop.asked.clear();
    desktop.bar->hear("screenshot-screen");
    desktop.scene.advance(0.6);
    requireTaken(CaptureMode::Screen, "at once");

    // A video, until the header's button ends it. There is only one.
    StatusBar &status = desktop.status();
    require(status.icon(Menu::Recording)->isHidden(), "There is a button to end nothing");
    open();
    desktop.tap(button("Record Entire Screen"));
    desktop.key(Key::Return);
    requireGone("in the video");
    require(desktop.asked == "record" && !status.icon(Menu::Recording)->isHidden(), "Nothing is recorded");
    open();
    require(!button("Record Entire Screen") && button("Capture Entire Screen"), "It offers another video");
    desktop.key(Key::Escape);
    desktop.tap(status.icon(Menu::Recording));
    require(desktop.asked == "stop" && !status.openMenu(), "The video does not end");
    desktop.saved("one.mov", desktop.picture);
    desktop.scene.advance(1);
    require(
        status.icon(Menu::Recording)->isHidden() && desktop.bar->thumbnail(), "The video has no thumbnail"
    );
}

void captureOptions() {
    namespace fs = std::filesystem;
    const CaptureOptions options{
        .mode = CaptureMode::Part,
        .records = true,
        .folder = "/a folder/ñ",
        .goesToClipboard = true,
        .delay = 10,
        .showsThumbnail = false,
        .remembersPart = false,
        .showsPointer = true,
        .freezes = true,
        .tilesEditor = true,
        .microphone = "alsa_input.one",
        .part = {10, 20, 300, 400}
    };
    const auto rows = [](const std::vector<MenuSection> &sections) {
        std::string all;
        std::set<std::string> names;
        for (const auto &section : sections) {
            all += section.title + ":";
            for (const auto &row : section.rows) {
                all += (row.hidesIcon ? " " : " *") + row.title;
                require(names.insert(row.id).second, "Two rows have the name " + row.id);
            }
            all += "\n";
        }
        return all.substr(all.find("Screenshots") - 1);
    };
    const std::vector<AudioInput> inputs{{"alsa_input.one", "Microphone"}, {"alsa_input.two", "Headset"}};
    // Whose folders are those of who runs this comes before.
    const auto video = rows(captureMenu(options, inputs, [](const auto &) {}, [] {}));
    require(
        video == " Screenshots *ñ Other Location\nTimer: None 5 Seconds *10 Seconds\n"
                 "Microphone: None *Microphone Headset\nOptions: Show Floating Thumbnail Remember Last "
                 "Selection\n",
        "The menu of a video is another: " + video
    );
    const auto picture = rows(captureMenu({}, inputs, [](const auto &) {}, [] {}));
    require(
        picture ==
            "*Screenshots Clipboard Other Location\nTimer: *None 5 Seconds 10 Seconds\n"
            "Options: *Show Floating Thumbnail *Remember Last Selection Show Mouse Pointer Freeze Screen\n",
        "The menu of a picture is another: " + picture
    );

    const fs::path folder = fs::temp_directory_path() / ("dewmorph-capture-" + std::to_string(getpid()));
    const auto first = keptCaptureOptions(folder);
    keep("NightShift", 1, folder);
    keep(options, folder);
    const auto after = keptCaptureOptions(folder);
    const bool isOther = kept("NightShift", folder) == 1;
    fs::remove_all(folder);
    require(
        first.mode == CaptureMode::Screen && first.showsThumbnail && first.remembersPart &&
            first.part.size.width == 0,
        "What was never chosen is something else"
    );
    require(
        after.mode == options.mode && after.records && after.folder == options.folder &&
            after.goesToClipboard && after.delay == 10 && !after.showsThumbnail && !after.remembersPart &&
            after.showsPointer && after.microphone == options.microphone && after.part.origin.y == 20 &&
            after.part.size.height == 400 && isOther,
        "The options are not kept"
    );
}

// As Hyprland tells them, from the last to the first.
// Everything in another place: the controls in the header, its icons in another order, and more panels.
void movingAnywhere() {
    using Menu = StatusBar::Menu;
    using morphglass::Button;
    Desktop desktop(1512, 900);
    StatusBar &status = desktop.status();
    status.setNetwork(wifi());
    status.setBluetooth({.isPresent = true, .isOn = true});
    status.setBattery({.isPresent = true, .level = 0.5});
    status.setBrightness(0.5);
    status.setAudio(desktop.audio);
    status.setDark(false);
    status.setNightShift(false);
    status.setTray(
        {{.number = 1, .name = "Chat", .id = "chat"}, {.number = 2, .name = "Sync", .id = "sync"}}
    );
    desktop.show();
    const auto button = [&](const std::string &name) -> std::shared_ptr<Button> {
        for (const auto &each : morphglass::testing::all<Button>(status.controls()->view())) {
            if (each->accessibilityLabel() == name && each->alpha() > 0 && !each->isHidden()) {
                return each;
            }
        }
        return nullptr;
    };
    const auto press = [&](const std::string &name) {
        desktop.tap(button(name));
        desktop.scene.advance(0.8);
    };
    const auto isIn = [&](Menu menu) { return !status.icon(menu)->isHidden(); };
    // As with a mouse, which is over what it presses.
    const auto tapIcon = [&](Menu menu) {
        desktop.hover(desktop.scene.centerOf(status.icon(menu)));
        desktop.tap(status.icon(menu));
        desktop.scene.advance(0.8);
    };
    const auto x = [&](Menu menu) { return desktop.scene.centerOf(status.icon(menu)).x; };
    const auto order = [&](std::vector<Menu> menus) {
        std::erase_if(menus, [&](Menu menu) { return !isIn(menu); });
        return std::ranges::is_sorted(menus, {}, x) && !menus.empty();
    };
    const auto drag = [&](lightmorph::Point from, lightmorph::Point to) {
        desktop.scene.drag(from, to);
        desktop.scene.advance(1.2);
    };
    const auto tile = [&](const std::string &title) {
        for (const auto &each :
             morphglass::testing::all<morphglass::ControlTile>(status.controls()->view())) {
            if (each->title() == title) {
                return each;
            }
        }
        throw std::runtime_error("There is no tile of " + title);
    };
    const std::vector first{
        menuOf(2),
        menuOf(1),
        Menu::Bluetooth,
        Menu::Battery,
        Menu::WiFi,
        Menu::Search,
        Menu::ControlCenter,
        Menu::Clock
    };
    const auto isAsAtFirst = [&] {
        return order(first) && std::ranges::all_of(first, isIn) && !isIn(Menu::Dark) && !isIn(Menu::Sound) &&
               !isIn(Menu::SecondPanel) && !isIn(Menu::AddPanel);
    };
    require(isAsAtFirst(), "The header is not as it should be at first");
    drag(desktop.scene.centerOf(status.icon(Menu::Battery)), {x(Menu::Clock), 16});
    desktop.key(morphglass::Key::Escape);
    require(isAsAtFirst(), "The icons move without being edited");

    // From the panel to between two icons. Its tile stays.
    tapIcon(Menu::ControlCenter);
    press("Edit Controls");
    require(isIn(Menu::AddPanel) && button("Reset"), "There is nothing to add a panel with, or to go back");
    const auto battery = status.icon(Menu::Battery)->frame();
    require(
        near(status.icon(Menu::WiFi)->frame().origin.x - battery.origin.x - battery.size.width, 6),
        "The icons touch each other while they are edited"
    );
    drag(desktop.scene.centerOf(tile("Dark Mode")), {x(Menu::Battery) + 14, 16});
    require(
        isIn(Menu::Dark) &&
            order({Menu::Bluetooth, Menu::Battery, Menu::Dark, Menu::WiFi, Menu::ControlCenter}),
        "The control does not go to the header"
    );
    require(
        tile("Dark Mode")->alpha() == 1 && button("Remove Dark Mode") && desktop.placed.empty(),
        "It leaves the panel"
    );
    drag(desktop.scene.centerOf(tile("Night Shift")), {400, 16});
    require(!isIn(Menu::NightShift) && button("Add Night Shift"), "It goes to the other side of the header");

    // An icon to another place, with those of the programs, and what is not a control does not leave.
    desktop.asked.clear();
    tapIcon(Menu::Battery);
    tapIcon(Menu::Dark);
    require(
        status.openMenu() == Menu::ControlCenter && button("Done") && desktop.asked.empty(),
        "An icon is used while it is edited: " + desktop.asked
    );
    drag(desktop.scene.centerOf(status.icon(Menu::Battery)), {x(Menu::Clock) + 60, 16});
    drag(desktop.scene.centerOf(status.icon(menuOf(2))), {x(Menu::WiFi) + 12, 16});
    require(
        order(
            {menuOf(1),
             Menu::Bluetooth,
             Menu::Dark,
             Menu::WiFi,
             menuOf(2),
             Menu::Search,
             Menu::ControlCenter,
             Menu::Clock,
             Menu::Battery}
        ),
        "The icons are not where they are dragged to"
    );
    drag(desktop.scene.centerOf(status.icon(Menu::Clock)), {500, 500});
    require(
        isIn(Menu::Clock) && order({Menu::ControlCenter, Menu::Clock, Menu::Battery}), "The clock can be lost"
    );
    drag(desktop.scene.centerOf(status.icon(Menu::Bluetooth)), {500, 500});
    require(!isIn(Menu::Bluetooth) && !button("Add Bluetooth"), "An icon does not leave the header");

    // Another panel, that is empty until it is given something.
    tapIcon(Menu::AddPanel);
    require(
        status.openMenu() == Menu::SecondPanel && isIn(Menu::SecondPanel) && button("Done") &&
            button("Add Wi-Fi") && !button("Remove Wi-Fi"),
        "There is no other panel"
    );
    press("Done");
    require(!status.openMenu() && !isIn(Menu::SecondPanel), "An empty panel stays");
    tapIcon(Menu::ControlCenter);
    press("Edit Controls");
    tapIcon(Menu::AddPanel);
    press("Add Wi-Fi");
    // From the header to the panel that is open.
    drag(desktop.scene.centerOf(status.icon(Menu::Dark)), desktop.scene.centerOf(button("Done")));
    require(!isIn(Menu::Dark) && button("Remove Dark Mode"), "An icon does not go to the panel");
    // Escape is "Done" first.
    desktop.key(morphglass::Key::Escape);
    require(
        status.openMenu() == Menu::SecondPanel && button("Edit Controls") && !isIn(Menu::AddPanel),
        "Escape does not end the editing"
    );
    desktop.key(morphglass::Key::Escape);
    desktop.requireMenu({}, "after another panel is closed");
    require(isIn(Menu::SecondPanel), "The other panel does not stay");

    // The next time, with a program that was not running then.
    const auto folder = std::filesystem::temp_directory_path() / ("dewmorph-" + std::to_string(getpid()));
    keep(desktop.layout, folder);
    const auto kept = keptControlLayout(folder);
    std::filesystem::remove_all(folder);
    require(kept.header == desktop.layout.header, "The order of the icons is not kept");
    require(
        !isEmptyPanel(kept.panels[1]) && !kept.panels[1].at(Control::WiFi).isRemoved &&
            !kept.panels[1].at(Control::Dark).isRemoved && kept.panels[1].at(Control::Sound).isRemoved &&
            isEmptyPanel(kept.panels[2]),
        "The panels are not kept"
    );
    {
        Desktop next(1512, 900);
        next.status().setNetwork(wifi());
        next.status().setBluetooth({.isPresent = true, .isOn = true});
        next.status().setBattery({.isPresent = true, .level = 0.5});
        next.status().setControlLayout(kept);
        next.status().setTray({{.number = 7, .name = "New", .id = "new"}, {.number = 8, .id = "sync"}});
        next.show();
        const auto at = [&](Menu menu) { return next.scene.centerOf(next.status().icon(menu)).x; };
        require(
            at(menuOf(7)) < at(Menu::WiFi) && at(Menu::WiFi) < at(menuOf(8)) &&
                at(menuOf(8)) < at(Menu::SecondPanel) && at(Menu::Clock) < at(Menu::Battery) &&
                next.status().icon(Menu::Bluetooth)->isHidden(),
            "The icons are in another place the next time"
        );
    }

    // What they do in the header.
    tapIcon(Menu::ControlCenter);
    press("Edit Controls");
    for (const char *title : {"Dark Mode", "Focus"}) {
        drag(desktop.scene.centerOf(tile(title)), {x(Menu::WiFi) - 14, 16});
    }
    // The title of a slider is not a tile of the kit.
    const auto sound = desktop.scene.centerOf(button("Remove Sound"));
    drag({sound.x + 60, sound.y + 10}, {x(Menu::WiFi) - 14, 16});
    require(isIn(Menu::Sound) && isIn(Menu::Focus) && isIn(Menu::Dark), "Not all of them go to the header");
    press("Done");
    desktop.key(morphglass::Key::Escape);
    tapIcon(Menu::Dark);
    require(desktop.asked == "dark" && !status.openMenu(), "It is not turned on: " + desktop.asked);
    tapIcon(Menu::Sound);
    desktop.requireMenu(Menu::Sound, "after the sound of the header is pressed");
    require(status.showsVolume() && status.menu()->rows().contains("volume"), "It has no slider");
    desktop.hover(desktop.scene.centerOf(status.icon(Menu::Focus)));
    desktop.requireMenu(Menu::Focus, "after the pointer goes to another control");
    desktop.key(morphglass::Key::Escape);

    // Back to the beginning, which asks first.
    tapIcon(Menu::ControlCenter);
    press("Edit Controls");
    press("Remove Now Playing");
    const auto signs = [&](const char *name) {
        return morphglass::testing::all<morphglass::ImageView>(button(name)).size();
    };
    const size_t signsBefore = signs("Remove Wi-Fi");
    press("Remove Wi-Fi");
    press("Add Wi-Fi");
    require(signs("Remove Wi-Fi") == signsBefore, "Its button keeps the sign that it had");
    press("Reset");
    require(isIn(Menu::SecondPanel) && button("Add Now Playing"), "It does not ask before it goes back");
    press("Reset");
    require(
        button("Remove Now Playing") && desktop.layout == ControlLayout{} && button("Done"),
        "The panel is not as at first"
    );
    press("Done");
    require(isAsAtFirst(), "The header is not as at first");
    desktop.key(morphglass::Key::Escape);
    desktop.requireMenu({}, "at the end");

    // A narrow screen, whose header is full.
    {
        Desktop narrow(900, 900);
        StatusBar &full = narrow.status();
        full.setNetwork(wifi());
        full.setBluetooth({.isPresent = true, .isOn = true});
        full.setBattery({.isPresent = true, .level = 0.5});
        full.setDark(false);
        narrow.show();
        narrow.tap(full.icon(Menu::ControlCenter));
        const auto dark = [&] {
            for (const auto &each :
                 morphglass::testing::all<morphglass::ControlTile>(full.controls()->view())) {
                if (each->title() == "Dark Mode") {
                    return narrow.scene.centerOf(each);
                }
            }
            throw std::runtime_error("There is no Dark Mode");
        };
        for (const auto &each : morphglass::testing::all<Button>(full.controls()->view())) {
            if (each->accessibilityLabel() == "Edit Controls") {
                narrow.tap(each);
                break;
            }
        }
        narrow.scene.advance(0.8);
        const auto before = dark();
        narrow.scene.drag(before, {before.x, 16});
        narrow.scene.advance(1.2);
        require(
            full.icon(Menu::Dark)->isHidden() && near(dark().x, before.x) && near(dark().y, before.y) &&
                narrow.placed.empty(),
            "A control is lost in a header without room"
        );
    }

    require(
        mergedHeader({{"a"}, {"gone"}, {"b", false}, {"last"}}, {{"b"}, {"a"}, {"new"}}) ==
            std::vector<HeaderPlace>{{"b"}, {"last"}, {"a"}, {"gone"}, {"new"}},
        "What does not run loses its place"
    );
}

// A video lasts what it lasts, whatever its microphone does.
void soundOfVideos() {
    constexpr size_t part = SoundTrack::rate / 50;
    const std::vector<uint32_t> heard(part, 7);
    const auto sounds = [](const std::vector<uint32_t> &samples) { return std::ranges::count(samples, 7u); };
    SoundTrack track;
    size_t written = 0;
    const auto next = [&](size_t length, std::span<const uint32_t> more) {
        auto samples = track.next(length, more);
        written += samples.size();
        return samples;
    };
    require(sounds(next(0, heard)) == 0, "what is heard before the video is not in it");
    require(next(part, heard) == heard, "what is heard is written as it comes");
    require(next(part * 2, {}).empty(), "a microphone that is a bit late is waited for");
    next(part * 2 + 100, heard);
    require(written == part * 2, "and has no silence");
    require(
        next(SoundTrack::rate, {}).size() == SoundTrack::rate - part * 2, "one that stops leaves silence"
    );
    next(SoundTrack::rate + 480, {});
    require(written == SoundTrack::rate + 480, "which goes with the pictures");
    const std::vector<uint32_t> late(SoundTrack::rate, 7);
    const auto back = next(SoundTrack::rate * 2, late);
    require(written == SoundTrack::rate * 2 && back.back() == 7, "one that comes back is heard now");
    next(SoundTrack::rate * 2, late);
    require(written <= SoundTrack::rate * 2 + SoundTrack::patience, "and what it kept does not pile up");
    require(
        written + track.end(SoundTrack::rate * 3).size() == SoundTrack::rate * 3, "it ends with the video"
    );
}

void windowsOfScreen() {
    const std::string windows = R"([
        {"stableId": "1a", "mapped": true, "hidden": false, "at": [10, 40], "size": [500, 400],
         "workspace": {"id": 1, "name": "1"}, "floating": false, "pinned": false, "fullscreen": 0},
        {"stableId": "2a", "mapped": true, "hidden": false, "at": [100, 100], "size": [200, 200],
         "workspace": {"id": 1, "name": "1"}, "floating": true, "pinned": false, "fullscreen": 0},
        {"stableId": "3a", "mapped": true, "hidden": false, "at": [520, 40], "size": [500, 400],
         "workspace": {"id": 1, "name": "1"}, "floating": false, "pinned": false, "fullscreen": 0},
        {"stableId": "4a", "mapped": true, "hidden": false, "at": [0, 0], "size": [500, 400],
         "workspace": {"id": 2, "name": "2"}, "floating": true, "pinned": false, "fullscreen": 0},
        {"stableId": "5a", "mapped": true, "hidden": true, "at": [0, 0], "size": [500, 400],
         "workspace": {"id": 1, "name": "1"}, "floating": true, "pinned": false, "fullscreen": 0},
        {"stableId": "6a", "mapped": true, "hidden": false, "at": [5, 5], "size": [50, 40],
         "workspace": {"id": 2, "name": "2"}, "floating": true, "pinned": true, "fullscreen": 0}
    ])";
    const auto found = windowsOnScreen(
        windows,
        R"([{"activeWorkspace": {"id": 1, "name": "1"}, "specialWorkspace": {"id": 0, "name": ""}}])",
        R"({"option": "decoration:rounding", "int": 12, "set": true})"
    );
    std::string order;
    for (const auto &each : found) {
        order += each.identifier + " ";
    }
    require(order == "6a 2a 3a 1a ", "The windows are others: " + order);
    require(
        found[1].frame.origin.x == 100 && found[1].frame.size.height == 200 && found[1].cornerRadius == 12,
        "A window is somewhere else"
    );
    require(windowsOnScreen("", "", "").empty(), "There are windows when nothing answers");
}

// niri tells how large its columns are, and the picture where they are.
void windowsOfColumns() {
    const auto windows = [](const char *last) {
        return std::string(R"({"Ok":{"Windows":[
            {"id":1,"workspace_id":5,"focus_timestamp":{"secs":9,"nanos":1},"layout":{
                "pos_in_scrolling_layout":[1,1],"tile_size":[700.0,830.0],"window_size":[700,830],
                "tile_pos_in_workspace_view":null,"window_offset_in_tile":[0.0,0.0]}},
            {"id":2,"workspace_id":5,"focus_timestamp":{"secs":10,"nanos":1},"layout":{
                "pos_in_scrolling_layout":[2,1],"tile_size":[600.0,407.0],"window_size":[596,403],
                "tile_pos_in_workspace_view":null,"window_offset_in_tile":[2.0,2.0]}},
            {"id":3,"workspace_id":5,"focus_timestamp":{"secs":8,"nanos":1},"layout":{
                "pos_in_scrolling_layout":[2,2],"tile_size":[600.0,407.0],"window_size":[600,407],
                "tile_pos_in_workspace_view":null,"window_offset_in_tile":[0.0,0.0]}},
            {"id":4,"workspace_id":6,"focus_timestamp":null,"layout":{
                "pos_in_scrolling_layout":[1,1],"tile_size":[700.0,830.0],"window_size":[700,830],
                "tile_pos_in_workspace_view":null,"window_offset_in_tile":[0.0,0.0]}})") +
               last + "]}}";
    };
    const std::string workspaces = R"({"Ok":{"Workspaces":[
        {"id":6,"is_focused":false,"active_window_id":4},{"id":5,"is_focused":true,"active_window_id":2}]}})";
    const std::string screen =
        R"({"Ok":{"FocusedOutput":{"name":"eDP-1","logical":{"x":0,"y":0,"width":1440,"height":900}}}})";
    const NiriLook look{.gap = 16, .cornerRadius = 20};
    // The second column could be anywhere from x = 16 to 824.
    constexpr int second = 500;
    std::vector<uint32_t> values(size_t{1440} * 900, 0xff204060);
    const auto fill = [&](int x, int y, int width, int height, uint32_t color) {
        for (int row = y; row < y + height; ++row) {
            for (int column = std::max(x, 0); column < std::min(x + width, 1440); ++column) {
                values[size_t(row) * 1440 + column] = color;
            }
        }
    };
    fill(second - 716, 54, 700, 830, 0xff101010);
    fill(second, 54, 600, 407, 0xff101010);
    fill(second, 477, 600, 407, 0xff101010);
    const auto picture =
        morphglass::Image::fromSource(std::make_shared<Pixels>(1440, 900, std::move(values), true), 1);
    const auto isAt = [](const DesktopWindow &window, double x, double y, double width, double height) {
        return near(window.frame.origin.x, x) && near(window.frame.origin.y, y) &&
               near(window.frame.size.width, width) && near(window.frame.size.height, height) &&
               window.cornerRadius == 20;
    };
    const auto found = windowsInColumns(windows(""), workspaces, screen, look, picture.get());
    require(
        found.size() == 3 && isAt(found[0], second + 2, 56, 596, 403) && isAt(found[1], 0, 54, 484, 830) &&
            isAt(found[2], second, 477, 600, 407),
        "The windows are not where the picture has them"
    );
    const auto floating = windowsInColumns(
        windows(R"(,{"id":7,"workspace_id":5,"focus_timestamp":{"secs":1,"nanos":1},"layout":{
            "pos_in_scrolling_layout":null,"tile_size":[300.0,200.0],"window_size":[300,200],
            "tile_pos_in_workspace_view":[100.0,120.5],"window_offset_in_tile":[0.0,0.0]}})"),
        workspaces,
        screen,
        look,
        nullptr
    );
    require(
        floating.size() == 3 && isAt(floating[0], 100, 120.5, 300, 200) &&
            isAt(floating[1], 18, 56, 596, 403),
        "One that floats is not over the others"
    );
    // The whole screen has no gaps, and there is only one place for it.
    const auto whole = windowsInColumns(
        R"({"Ok":{"Windows":[{"id":2,"workspace_id":5,"layout":{
            "pos_in_scrolling_layout":[1,1],"tile_size":[1440.0,900.0],"window_size":[1440,900]}}]}})",
        workspaces,
        screen,
        look,
        picture.get()
    );
    require(whole.size() == 1 && isAt(whole[0], 0, 0, 1440, 900), "A window in the full screen is not whole");
    require(windowsInColumns("", "", "", look, nullptr).empty(), "There are windows when nothing answers");

    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / ("dewmorph-niri-" + std::to_string(getpid()));
    fs::create_directories(folder / "cfg");
    std::ofstream(folder / "config.kdl") << "include \"cfg/rules.kdl\"\nlayout {\n    gaps 9 // Between\n}\n"
                                            "// gaps 40\ninclude \"config.kdl\"\n";
    std::ofstream(folder / "cfg" / "rules.kdl") << "window-rule {\n  geometry-corner-radius 12 // All\n}\n";
    const NiriLook read = niriLook(folder / "config.kdl");
    const NiriLook none = niriLook(folder / "none.kdl");
    fs::remove_all(folder);
    require(read.gap == 9 && read.cornerRadius == 12, "The configuration of niri is not read");
    require(none.gap == 16 && none.cornerRadius == 0, "Without one it is not as niri is");
}

// Its corners are cut, and its shadow is around it.
void windowPictures() {
    const auto window = morphglass::Image::fromSource(
        std::make_shared<Pixels>(200, 150, std::vector<uint32_t>(30000, 0xff204060), true), 1
    );
    const auto at = [](const morphglass::Image &image, int x, int y) {
        const auto size = image.pixelSize();
        const int width = static_cast<int>(size.width);
        std::vector<uint8_t> bytes;
        require(
            image.source()->rasterize(width, static_cast<int>(size.height), size, bytes), "It has no pixels"
        );
        const uint8_t *pixel = bytes.data() + (static_cast<size_t>(y) * width + x) * 4;
        return std::array<int, 4>{pixel[0], pixel[1], pixel[2], pixel[3]};
    };
    const auto bare = windowPicture(*window, 10, false);
    require(
        bare->pixelSize().width == 200 && at(*bare, 0, 0)[3] == 0 && at(*bare, 199, 149)[3] == 0 &&
            at(*bare, 20, 0)[3] == 255 && at(*bare, 20, 15) == std::array<int, 4>{0x60, 0x40, 0x20, 255},
        "The corners are not cut"
    );
    const auto shaded = windowPicture(*window, 10, true);
    // It is lower than the window.
    constexpr int drop = 18;
    const int margin = (static_cast<int>(shaded->pixelSize().width) - 200) / 2;
    const int top = margin - drop;
    const auto below = at(*shaded, margin + 100, top + 150 + 4);
    require(
        top > 0 && at(*shaded, 0, 0)[3] == 0 && below[3] > 40 && below[3] < 128 && below[0] == 0 &&
            at(*shaded, margin + 100, top) == std::array<int, 4>{0x60, 0x40, 0x20, 255} &&
            below[3] > at(*shaded, margin + 100, top - 4)[3],
        "The shadow is not under the window"
    );
}

void screens() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / ("dewmorph-screens-" + std::to_string(getpid()));
    const auto add = [&](const std::string &name, const char *enabled) {
        fs::create_directories(folder / name / "device");
        std::ofstream(folder / name / "max_brightness") << 100;
        if (enabled) {
            std::ofstream(folder / name / "device" / "enabled") << enabled;
        }
    };
    require(backlight(folder).empty(), "There is a screen in no folder");
    add("a", "disabled");
    require(backlight(folder).filename() == "a", "The only one is not taken");
    add("b", nullptr);
    require(backlight(folder).filename() == "b", "One that is off is taken");
    add("c", "enabled");
    const bool isFound = backlight(folder).filename() == "c";
    fs::remove_all(folder);
    require(isFound, "The one in use is not taken");
}

// The notification center has them the next time, and nobody else does.
void notificationHistory() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / ("dewmorph-history-" + std::to_string(getpid()));
    const auto picture = [](uint32_t side, uint32_t color) {
        return morphglass::Image::fromSource(
            std::make_shared<Pixels>(side, side, std::vector<uint32_t>(size_t{side} * side, color), true), 1
        );
    };
    require(keptNotifications(folder).empty(), "There are notifications without a file");
    const auto large = picture(200, 0xff3060c0);
    const std::chrono::local_seconds time(std::chrono::seconds(1700000000));
    keep(
        {{.id = 9,
          .arrival = 4,
          .application = "Mail",
          .entry = "mail",
          .title = "Año \"nuevo\"",
          .text = "One\nTwo",
          .image = large,
          .time = time,
          .actions = {{"reply", "Reply"}},
          .isUrgent = true},
         {.id = 8, .arrival = 3, .title = "It goes", .isTransient = true},
         {.id = 3, .arrival = 2, .title = "The same picture", .image = large},
         {.id = 2, .arrival = 1, .title = "None"}},
        folder
    );
    const auto kept = keptNotifications(folder);
    require(kept.size() == 3 && kept[1].id == 3 && kept[2].id == 2, "They are not those that were kept");
    require(
        kept[0].id == 9 && kept[0].application == "Mail" && kept[0].entry == "mail" &&
            kept[0].title == "Año \"nuevo\"" && kept[0].text == "One\nTwo" && kept[0].time == time,
        "It is not as it was"
    );
    require(kept[0].arrival == 0 && kept[0].actions.empty(), "It comes again, or has buttons");
    std::vector<uint8_t> pixels;
    require(
        kept[0].image && kept[0].image == kept[1].image && !kept[2].image &&
            kept[0].image->pixelSize().width == 72 &&
            kept[0].image->source()->rasterize(1, 1, {1, 1}, pixels) && pixels[0] == 0xc0 &&
            pixels[2] == 0x30,
        "The picture is another one, or is there twice"
    );
    const fs::path file = folder / "notifications";
    require(
        (fs::status(file).permissions() & fs::perms::all) == (fs::perms::owner_read | fs::perms::owner_write),
        "Others can read them"
    );
    // Whatever is in it, it does not end the program.
    std::string content;
    {
        std::ifstream input(file, std::ios::binary);
        content.assign(std::istreambuf_iterator<char>(input), {});
    }
    for (size_t index = 0; index < 400; ++index) {
        std::string broken = content;
        broken[(index * 7919) % broken.size()] ^= static_cast<char>(1 + index % 255);
        broken.resize(index % 3 == 0 ? broken.size() * index / 400 : broken.size());
        std::ofstream(file, std::ios::binary) << broken;
        keptNotifications(folder);
    }
    keep(std::vector<Notification>{}, folder);
    require(keptNotifications(folder).empty(), "What is cleared stays in the file");
    fs::remove_all(folder);
}

// The notifications: over the windows for a while, and then in the menu of the clock.
void notifications() {
    using Menu = StatusBar::Menu;
    Desktop desktop;
    uint64_t arrival = 0;
    const auto make = [&arrival](uint32_t id) {
        return Notification{
            .id = id,
            .arrival = ++arrival,
            .application = "Mail",
            .entry = "program " + std::to_string(id),
            .title = "Title " + std::to_string(id),
            .text = "What it tells",
            .duration = 5
        };
    };
    {
        Desktop panel(1440, BarController::restingHeight);
        const auto resize = [&] {
            panel.scene.window->setFrame({0, 0, 1440, double(panel.restingHeight)});
            panel.scene.advance(0.1);
        };
        require(panel.restingHeight == BarController::restingHeight, "The quiet panel stays large");
        panel.bar->banners()->setNotifications({make(11)});
        resize();
        require(panel.restingHeight == BarController::panelHeight, "The panel clips the banner");
        panel.bar->banners()->setNotifications({});
        panel.scene.advance(0.25);
        require(panel.restingHeight == BarController::panelHeight, "The panel clips the leaving banner");
        panel.bar->banners()->setNotifications({make(12)});
        panel.scene.advance(1.2);
        require(panel.restingHeight == BarController::panelHeight, "The second banner lost its room");
        panel.bar->banners()->setNotifications({});
        panel.scene.advance(2);
        resize();
        require(panel.restingHeight == BarController::restingHeight, "The empty panel did not shrink");
    }
    const auto tell = [&](const std::vector<Notification> &all) {
        desktop.status().setNotifications(all);
        desktop.bar->banners()->setNotifications(all);
        desktop.scene.advance(0.8);
    };
    const auto shown = [&] { return desktop.bar->banners()->banners(); };
    const auto pressed = [&](const std::string &label) {
        std::function<std::shared_ptr<morphglass::View>(const std::shared_ptr<morphglass::View> &)> find =
            [&](const auto &view) -> std::shared_ptr<morphglass::View> {
            const auto button = std::dynamic_pointer_cast<morphglass::Button>(view);
            if (button && (button->accessibilityLabel() == label ||
                           (button->configuration() && button->configuration()->title == label))) {
                return button;
            }
            for (const auto &each : view->subviews()) {
                if (const auto found = find(each)) {
                    return found;
                }
            }
            return nullptr;
        };
        desktop.asked.clear();
        desktop.tap(find(shown().front()));
        return desktop.asked;
    };

    require(desktop.bannerInput.size.width == 0, "It takes the pointer without notifications");
    const auto first = make(1);
    desktop.status().setNotifications({first});
    desktop.bar->banners()->setNotifications({first});
    const auto text = [&] {
        std::shared_ptr<morphglass::View> view;
        std::function<void(const std::shared_ptr<morphglass::View> &)> find = [&](const auto &one) {
            const auto label = std::dynamic_pointer_cast<morphglass::Label>(one);
            if (label && label->text() == "What it tells") {
                view = one;
            }
            for (const auto &other : one->subviews()) {
                find(other);
            }
        };
        find(shown()[0]);
        return view->bounds();
    };
    const auto written = text();
    desktop.scene.advance(0.8);
    const auto place = desktop.bannerInput;
    require(
        shown().size() == 1 && place.origin.y >= BarController::height &&
            near(place.origin.x + place.size.width, 1512 - 16) &&
            near(shown()[0]->frame().origin.x, place.origin.x) &&
            near(shown()[0]->frame().size.height, place.size.height),
        "A notification does not come to its place"
    );
    require(written.size.width > 10 && text() == written, "Its text changes on the way");
    desktop.scene.advance(5);
    require(shown().empty() && desktop.bannerInput.size.width == 0, "It stays after its time");
    require(desktop.asked.empty(), "It is taken away from the menu too");
    tell({first});
    require(shown().empty(), "It comes twice");

    // The menus have what is behind it, and not itself, behind their glass.
    const auto paint = [](size_t width, size_t height, uint32_t color) {
        return morphglass::Image::fromSource(
            std::make_shared<Pixels>(width, height, std::vector<uint32_t>(width * height, color), true), 1
        );
    };
    desktop.picture = paint(424, 320, 0xff0000ff);
    tell({make(50)});
    const auto screen = desktop.bar->banners()->cleared(paint(1512, 600, 0xffff0000), {});
    std::vector<uint8_t> screenPixels;
    screen->source()->rasterize(1512, 600, {1512, 600}, screenPixels);
    // Its blue comes first.
    const auto blue = [&](size_t x, size_t y) { return screenPixels[4 * (y * 1512 + x)]; };
    require(
        blue(1088, 0) == 255 && blue(1511, 319) == 255 && blue(1087, 0) == 0 && blue(1511, 320) == 0,
        "A menu has a notification behind it"
    );
    desktop.scene.advance(6);
    desktop.picture.reset();

    // Under the pointer it stays, and those that wait for an answer do always.
    auto second = make(2);
    tell({second, first});
    desktop.hover({place.origin.x + 100, place.origin.y + 20});
    desktop.scene.advance(8);
    require(shown().size() == 1, "It leaves the pointer that is on it");
    desktop.hover({10, 300});
    desktop.scene.advance(6);
    require(shown().empty(), "It stays after the pointer");
    auto third = make(3);
    third.duration = 0;
    third.actions = {{"later", "Later"}, {"done", "Done"}};
    tell({third, second, first});
    desktop.scene.advance(30);
    require(shown().size() == 1, "It does not wait for its answer");
    require(pressed("Later") == "invoke 3 later" && shown().empty(), "Its button does something else");
    third.arrival = make(0).arrival;
    tell({third, second, first});
    const double before = desktop.bannerInput.size.height;
    third.arrival = make(0).arrival;
    third.actions.clear();
    tell({third, second, first});
    require(
        shown().size() == 1 && desktop.bannerInput.size.height < before, "What takes its place is not shown"
    );
    require(pressed("Mail, Title 3, What it tells") == "open 3", "A press does not open it");
    third.arrival = make(0).arrival;
    tell({third, second, first});
    // It has a button for that under the pointer.
    desktop.hover({place.origin.x + 100, place.origin.y + 20});
    require(pressed("Close") == "remove 3" && shown().empty(), "It cannot be closed");
    third.arrival = make(0).arrival;
    tell({third, second, first});
    tell({second, first});
    require(shown().empty(), "It stays when its program takes it away");

    // As many as there is room for, the newest first, and a transient one is gone after its time.
    std::vector<Notification> many;
    for (uint32_t id = 10; id < 30; ++id) {
        many.insert(many.begin(), make(id));
    }
    tell(many);
    require(
        shown().size() > 1 && shown().size() < 8 &&
            desktop.bannerInput.origin.y + desktop.bannerInput.size.height <= BarController::panelHeight &&
            shown()[0]->frame().origin.y < shown()[1]->frame().origin.y,
        "They leave the panel: " + std::to_string(shown().size())
    );
    desktop.scene.advance(6);
    auto transient = make(40);
    transient.isTransient = true;
    desktop.asked.clear();
    tell({transient});
    require(shown().size() == 1 && desktop.asked.empty(), "A transient one is not shown");
    desktop.scene.advance(6);
    require(desktop.asked == "expire 40", "A transient one stays");

    // Those of a program lie in a pile, but for one that waits for an answer.
    std::vector<Notification> pile;
    for (uint32_t id = 60; id < 65; ++id) {
        pile.insert(pile.begin(), make(id));
        pile.front().entry = "chat";
    }
    pile[1].duration = 0;
    tell(pile);
    require(
        shown().size() == 2 && shown()[0]->frame().origin.y < shown()[1]->frame().origin.y &&
            near(
                desktop.bannerInput.size.height,
                shown()[0]->frame().size.height + shown()[1]->frame().size.height + 6 + 14
            ),
        "Those of a program do not lie in a pile: " + std::to_string(shown().size())
    );
    desktop.hover({place.origin.x + 100, place.origin.y + 20});
    require(pressed("Close") == "remove 64" && shown().size() == 2, "What was behind does not come forward");
    desktop.hover({10, 300});
    desktop.scene.advance(6);
    require(shown().size() == 1, "The one that waits is taken away with the others");
}

// The column that the clock opens.
void center() {
    using Menu = StatusBar::Menu;
    Desktop desktop(1512, 900);
    desktop.picture = plain(1512, 900, 0xff204060);
    StatusBar &status = desktop.status();
    uint64_t arrival = 0;
    const auto make = [&arrival](uint32_t id, const std::string &program) {
        return Notification{
            .id = id,
            .arrival = ++arrival,
            .application = program,
            .entry = program,
            .title = "Title " + std::to_string(id),
            .text = "What it tells",
            .time = morphglass::currentCalendarDate() - std::chrono::seconds(1000 - 2 * arrival),
            .duration = 5
        };
    };
    std::vector<Notification> all;
    const auto tell = [&](std::vector<Notification> notifications) {
        all = std::move(notifications);
        status.setNotifications(all);
        desktop.bar->banners()->setNotifications(all);
        desktop.scene.advance(0.8);
    };
    const auto press = [&] {
        desktop.tap(status.icon(Menu::Clock));
        desktop.scene.advance(0.6);
    };
    const auto list = [&] { return status.notificationCenter()->board()->notifications(); };
    const auto ids = [&] {
        std::string result;
        for (const auto &item : list()->items()) {
            result += item.identifier + " ";
        }
        return result;
    };
    // At the height of a part of the list.
    const auto at = [&](double x, double y) {
        return *list()->convertPointToView({x, y}, desktop.bar->view());
    };
    const auto isOpen = [&] {
        require(
            (status.notificationCenter() != nullptr) == (status.openMenu() == Menu::Clock) &&
                desktop.captures == status.openMenu().has_value() &&
                desktop.isTall == status.openMenu().has_value(),
            "The panel is left behind"
        );
        require(
            desktop.scene.window->backdropGroupName().has_value() == (status.notificationCenter() != nullptr),
            "Its glass is not over the screen, or all of it stays so"
        );
        return status.notificationCenter() != nullptr;
    };

    press();
    require(isOpen() && list()->items().empty(), "It does not open without notifications");
    press();
    require(!isOpen(), "It does not close");

    auto mail = make(1, "Mail");
    mail.actions = {{"reply", "Reply"}};
    std::vector<Notification> notifications{mail};
    for (uint32_t id = 2; id < 8; ++id) {
        notifications.insert(notifications.begin(), make(id, "Chat"));
    }
    tell(notifications);
    press();
    require(isOpen() && desktop.bar->banners()->banners().empty(), "The ones that came stay over it");
    require(ids() == "7 6 5 4 3 2 1 ", "Those of a program are not together, the newest first: " + ids());
    require(
        list()->items()[0].group == list()->items()[5].group && list()->items()[0].groupTitle == "Chat" &&
            list()->items()[6].group != list()->items()[0].group,
        "Those of a program are not in a pile"
    );
    const auto corner = at(0, 0);
    require(
        near(corner.x + morphglass::NotificationList::width, 1512 - 16) && corner.y >= BarController::height,
        "It is not at the edge of the screen, under the header"
    );
    const auto &actions = list()->items()[6].actions;
    require(actions && actions->children().size() == 1, "Its buttons are not in its menu");
    desktop.asked.clear();
    std::dynamic_pointer_cast<morphglass::Action>(actions->children()[0])->performWithSender(nullptr);
    desktop.scene.advance(0.8);
    require(desktop.asked == "invoke 1 reply" && !isOpen(), "A button does nothing: " + desktop.asked);

    // A press opens the pile, and its round button clears it. Each one that goes is told of with those that
    // are left, which do not come back.
    press();
    desktop.asked.clear();
    desktop.press(at(170, 30));
    desktop.scene.advance(0.8);
    require(desktop.asked.empty() && list()->expandedGroup() == "Chat", "A press does not open the pile");
    list()->setExpandedGroup({});
    desktop.scene.advance(0.8);
    desktop.hover(at(170, 30));
    desktop.press(at(4, 6));
    desktop.scene.advance(0.8);
    require(desktop.asked == "remove 2" && ids() == "1 ", "The pile is not cleared: " + desktop.asked);
    status.setNotifications({all.begin() + 1, all.end()});
    desktop.scene.advance(0.8);
    require(ids() == "1 ", "Those that were cleared come back: " + ids());
    desktop.hover({10, 300});
    desktop.hover(at(170, 30));
    desktop.press(at(4, 6));
    desktop.scene.advance(0.8);
    require(desktop.asked == "remove all", "They cannot be cleared: " + desktop.asked);
    press();

    // What comes meanwhile is there, and does not come again once it closes, by a press beside them.
    tell(all);
    desktop.scene.advance(6);
    press();
    auto next = all;
    next.insert(next.begin(), make(20, "Mail"));
    tell(next);
    require(ids().starts_with("20 "), "The next one is not there: " + ids());
    desktop.press({400, 500});
    desktop.scene.advance(0.8);
    require(!isOpen() && desktop.bar->banners()->banners().empty(), "It stays, or they come again");
    press();
    desktop.key(morphglass::Key::Escape);
    desktop.scene.advance(0.6);
    require(!isOpen(), "Escape does not close it");
    tell({make(21, "Mail")});
    require(desktop.bar->banners()->banners().size() == 1, "The next one does not come");

    // It closes before it opens the window of what is told, and gives its place to the menus.
    press();
    desktop.press(at(170, 30));
    desktop.scene.advance(0.8);
    require(
        desktop.asked == "open 21" && !desktop.wasOpen && !isOpen(), "It opens behind it: " + desktop.asked
    );
    press();
    desktop.hover(desktop.scene.centerOf(status.icon(Menu::ControlCenter)));
    require(isOpen(), "The pointer takes them away on its way to the header");
    desktop.tap(status.icon(Menu::System));
    desktop.requireMenu(Menu::System, "after the notifications");
    desktop.hover(desktop.scene.centerOf(status.icon(Menu::Clock)));
    desktop.requireMenu(Menu::System, "with the pointer on the clock");
    press();
    require(isOpen() && !status.menu(), "It does not take the place of a menu");
}

// Those that the user has under the notifications.
void widgets() {
    using Menu = StatusBar::Menu;
    Desktop desktop(1512, 900);
    StatusBar &status = desktop.status();
    status.setBattery({.isPresent = true, .level = 0.5, .isPluggedIn = true});
    status.setBluetooth(
        {.isPresent = true,
         .isOn = true,
         .devices = {
             {.name = "Mouse", .iconName = "input-mouse", .isConnected = true, .battery = 12},
             {.name = "Away", .iconName = "input-mouse", .battery = 90}
         }}
    );
    const auto press = [&] {
        desktop.tap(status.icon(Menu::Clock));
        desktop.scene.advance(0.6);
    };
    const auto board = [&] { return status.notificationCenter()->board(); };
    const auto kinds = [&] {
        std::string result;
        for (const auto &widget : board()->centerWidgets()) {
            result += widget.kind + " ";
        }
        return result;
    };
    press();
    require(kinds() == "calendar clock batteries ", "They are not there from the start: " + kinds());
    const auto rings = [&] {
        std::string result;
        for (const auto &ring : morphglass::testing::all<morphglass::Gauge>(status.notificationCenter())) {
            result +=
                ring->accessibilityLabel() + " " + std::to_string(std::lround(ring->value() * 100)) + " ";
        }
        return result;
    };
    require(
        rings().starts_with("This Computer 50 Mouse 12 ") && rings().find("Away") == std::string::npos,
        "The batteries are not those that there are: " + rings()
    );
    status.setBattery({.isPresent = true, .level = 0.4});
    desktop.scene.advance(0.6);
    require(rings().find("This Computer 40") != std::string::npos, "They stay as they were: " + rings());

    // What the user changes is kept, here and for the next time.
    board()->removeWidget(board()->centerWidgets()[1].identifier);
    desktop.scene.advance(0.6);
    require(
        desktop.center.widgets.size() == 2 && desktop.center.widgets[1].kind == "batteries", "Nobody keeps it"
    );
    press();
    press();
    require(kinds() == "calendar batteries ", "It comes back: " + kinds());
    const auto folder =
        std::filesystem::temp_directory_path() / ("dewmorph-center-" + std::to_string(getpid()));
    require(keptCenterLayout(folder) == CenterLayout{}, "There is a layout before any is kept");
    for (auto layout : {desktop.center, CenterLayout{.widgets = {}}}) {
        keep(layout, folder);
        require(keptCenterLayout(folder) == layout, "It is not kept");
    }
    std::filesystem::remove_all(folder);

    // From the settings, which another screen may have changed.
    status.setCenterLayout({.widgets = {{"clock"}}});
    desktop.scene.advance(0.6);
    require(kinds() == "clock ", "What changes elsewhere is not there: " + kinds());

    // Escape closes the gallery first.
    board()->showGallery();
    desktop.scene.advance(1);
    desktop.key(morphglass::Key::Escape);
    desktop.scene.advance(0.6);
    require(
        status.notificationCenter() && !board()->showsGallery(), "Escape does not close the gallery alone"
    );
    desktop.key(morphglass::Key::Escape);
    desktop.scene.advance(0.6);
    require(!status.notificationCenter(), "It stays");
}

// Do Not Disturb.
void quiet() {
    using Menu = StatusBar::Menu;
    Desktop desktop(1512, 900);
    StatusBar &status = desktop.status();
    const auto tile = [&] {
        return morphglass::testing::all<morphglass::ControlTile>(status.controls()->view())[2];
    };
    const auto turn = [&](bool isOn) {
        desktop.tap(status.icon(Menu::ControlCenter));
        require(tile()->title() == "Focus" && tile()->isOn() != isOn, "Its tile does not tell");
        desktop.press(*tile()->convertPointToView({32, 32}, desktop.bar->view()));
        desktop.scene.advance(0.6);
        require(
            status.controls() && tile()->isOn() == isOn && tile()->subtitle() == (isOn ? "On" : "Off") &&
                desktop.kept == (isOn ? Quiet(untilTurnedOff) : Quiet()),
            "A press does not turn it"
        );
        desktop.key(morphglass::Key::Escape);
    };
    uint64_t arrival = 0;
    const auto tell = [&](Notification one) {
        one.id = one.arrival = ++arrival;
        one.entry = "program " + std::to_string(arrival);
        desktop.asked.clear();
        status.setNotifications({one});
        desktop.bar->banners()->setNotifications({one});
        desktop.scene.advance(0.8);
        return desktop.bar->banners()->banners().size();
    };
    require(status.icon(Menu::Focus)->isHidden(), "Its moon is there while it is off");
    turn(true);
    require(!status.icon(Menu::Focus)->isHidden(), "Nothing tells that it is on");
    require(tell({.title = "One", .duration = 5}) == 0, "It disturbs");
    desktop.tap(status.icon(Menu::Clock));
    require(
        status.notificationCenter()->board()->notifications()->items().size() == 1, "What came is not kept"
    );
    desktop.key(morphglass::Key::Escape);
    require(
        tell({.title = "Volume", .duration = 5, .isTransient = true}) == 0 && desktop.asked == "expire 2",
        "One that is not kept waits: " + desktop.asked
    );
    require(tell({.title = "Fire", .isUrgent = true}) == 1, "One that is urgent does not come");
    status.setNotifications({});
    desktop.bar->banners()->setNotifications({});
    tell({.title = "Four", .duration = 5});
    turn(false);
    require(desktop.bar->banners()->banners().empty(), "What came before comes late");
    require(tell({.title = "Five", .duration = 5}) == 1, "They do not come again");

    // For a while, from what its tile opens.
    desktop.tap(status.icon(Menu::ControlCenter));
    desktop.press(*tile()->convertPointToView({120, 32}, desktop.bar->view()));
    desktop.scene.advance(1.2);
    desktop.requireMenu(Menu::ControlCenter, "after its times are asked for");
    require(!status.menu()->cell("Until Tomorrow"), "Its times are there from the start");
    desktop.ask(status.menu()->cell("mode"));
    desktop.tap(status.menu()->cell("Until Tomorrow"));
    const auto &rows = status.menu()->rows();
    require(
        desktop.kept && *desktop.kept != untilTurnedOff && rows.at("mode").isOn &&
            rows.at("mode").detail.starts_with("Until tomorrow, ") &&
            rows.at("Until Tomorrow").mark == MenuRow::Mark::Check,
        "It is not on until tomorrow"
    );
    desktop.key(morphglass::Key::Escape);
    require(tell({.title = "Six", .duration = 5}) == 0, "It disturbs before its time");
    desktop.bar->setDoNotDisturb(morphglass::currentCalendarDate() - std::chrono::seconds(1));
    desktop.scene.advance(61);
    require(!desktop.kept && tell({.title = "Seven", .duration = 5}) == 1, "It does not end at its time");

    // The times of each part of the day.
    using namespace std::chrono;
    const auto day = local_days(2026y / December / 31);
    const auto times = [&](seconds hour) {
        std::string ids;
        const auto menu = focusMenu({}, day + hour, {});
        for (const MenuRow &row : menu.back().rows) {
            ids += row.id + ";";
        }
        return ids;
    };
    require(
        times(2h) == "For 1 Hour;Until This Morning;Until This Evening;Until Tomorrow;" &&
            times(7h) == "For 1 Hour;Until This Evening;Until Tomorrow;" &&
            times(19h) == "For 1 Hour;Until Tomorrow;",
        "The times are not those of the day"
    );
}

// The icons of the theme that the user chose, of those that it builds on, and of every application's.
void iconThemes() {
    namespace fs = std::filesystem;
    const fs::path data = fs::temp_directory_path() / ("dewmorph-themes-" + std::to_string(getpid()));
    const auto write = [&](const std::string &file, const std::string &text) {
        fs::create_directories((data / "icons" / file).parent_path());
        std::ofstream(data / "icons" / file) << text;
    };
    // Of a gray of its own, to know which one it is.
    const auto icon = [&](const std::string &file, int gray) {
        const std::string color = std::to_string(gray);
        write(
            file,
            R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1 1"><rect width="1" height="1" fill="rgb()" +
                color + "," + color + "," + color + R"xml()"/></svg>)xml"
        );
    };
    write(
        "Chosen/index.theme",
        "[Icon Theme]\nName=Chosen\nInherits=hicolor,Base,Gone\nDirectories=a/22,a/48,a/128,a/any\n"
        "ScaledDirectories=a/32@2\n[a/22]\nSize=22\nType=Fixed\n[a/48]\nSize=48\n[a/128]\nSize=128\n"
        "[a/any]\nSize=16\nType=Scalable\nMinSize=8\nMaxSize=512\n[a/32@2]\nSize=32\nScale=2\nType=Fixed\n"
    );
    // Each one builds on the other.
    write("Base/index.theme", "[Icon Theme]\nName=Base\nInherits=Chosen\nDirectories=b\n[b]\nSize=64\n");
    write("hicolor/index.theme", "[Icon Theme]\nName=Hicolor\nDirectories=apps\n[apps]\nSize=64\n");
    icon("Chosen/a/22/dewmorph-small.svg", 10);
    icon("Chosen/a/48/dewmorph-small.svg", 20);
    icon("Chosen/a/48/dewmorph-large.svg", 30);
    icon("Chosen/a/128/dewmorph-large.svg", 40);
    icon("Chosen/a/128/dewmorph-double.svg", 50);
    icon("Chosen/a/32@2/dewmorph-double.svg", 60);
    icon("Chosen/a/any/dewmorph-any.svg", 70);
    icon("Chosen/a/128/dewmorph-any.svg", 80);
    icon("Base/b/dewmorph-base.svg", 90);
    icon("hicolor/apps/dewmorph-base.svg", 100);
    icon("hicolor/apps/dewmorph-common.svg", 110);
    icon("dewmorph-loose.svg", 120);
    icon("own/hicolor/apps/dewmorph-any.svg", 130);

    const char *old = std::getenv("XDG_DATA_HOME");
    const std::string before = old ? old : "";
    setenv("XDG_DATA_HOME", data.c_str(), true);
    GSettings *settings = g_settings_new("org.gnome.desktop.interface");
    g_settings_set_string(settings, "icon-theme", "Chosen");
    const auto gray = [&](const std::string &name, const std::string &folder = "") {
        const auto image = themeIcon("dewmorph-" + name, folder);
        std::vector<uint8_t> pixels;
        return image && image->source()->rasterize(72, 72, {72, 72}, pixels) ? int(pixels[0]) : -1;
    };
    std::string found;
    for (const char *name : {"small", "large", "double", "any", "base", "common", "loose", "none"}) {
        found += std::to_string(gray(name)) + " ";
    }
    const int own = gray("any", data / "icons/own");
    // What is installed later touches the folder of its theme.
    icon("Base/c/dewmorph-later.svg", 140);
    write("Base/index.theme", "[Icon Theme]\nName=Base\nDirectories=b,c\n[b]\nSize=64\n[c]\nSize=64\n");
    fs::last_write_time(data / "icons/Base", fs::file_time_type::clock::now() + std::chrono::seconds(5));
    const int later = gray("later");
    g_settings_set_string(settings, "icon-theme", "Gone");
    const int common = gray("base");
    g_settings_reset(settings, "icon-theme");
    g_object_unref(settings);
    old ? setenv("XDG_DATA_HOME", before.c_str(), true) : unsetenv("XDG_DATA_HOME");
    fs::remove_all(data);
    require(found == "20 40 60 70 90 110 120 -1 ", "The icons are not those of the theme: " + found);
    require(own == 130, "The one that a program brings is not the first");
    require(later == 140 && common == 100, "Another theme is not taken");
}

// What makes the screens dark, and warm, and what is kept of it.
void appearance() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / ("dewmorph-kept-" + std::to_string(getpid()));
    fs::create_directories(folder / "Name");
    fs::create_directories(folder / "Name-dark");
    const std::vector<std::string> folders{"/none", folder};
    const bool isPaired =
        themeFor(true, "Name", folders) == "Name-dark" && themeFor(false, "Name-dark", folders) == "Name" &&
        themeFor(true, "Name-dark", folders) == "Name-dark" && themeFor(false, "Name", folders) == "Name" &&
        themeFor(true, "Other", folders) == "Other" && themeFor(false, "Other-dark", folders) == "Other-dark";
    std::ofstream(folder / "ours.css") << "/* Dewmorph writes this file whole */ new";
    const auto styleAfter = [&](const char *text) {
        const fs::path style = folder / "gtk/gtk.css";
        if (text) {
            std::ofstream(style) << text;
        }
        keepToolkitStyle(folder / "ours.css", style);
        std::ifstream file(style);
        return std::string(std::istreambuf_iterator<char>(file), {});
    };
    const bool isStyled = styleAfter(nullptr).ends_with("new") &&
                          styleAfter("/* Dewmorph writes this file whole */ old").ends_with("new") &&
                          styleAfter("of the user") == "of the user" && styleAfter("").empty();
    const int64_t before = kept("One", folder / "new");
    keep("One", untilTurnedOff.time_since_epoch().count(), folder / "new");
    keep("Two", 2, folder / "new");
    const bool isKept = before == 0 && kept("Two", folder / "new") == 2 &&
                        kept("One", folder / "new") == untilTurnedOff.time_since_epoch().count();
    fs::remove_all(folder);
    require(isPaired, "The theme of the older programs is not the other one");
    require(isStyled, "The style of GTK 4 is not kept, or that of the user is lost");
    require(isKept, "What is asked for is not kept");

    require(
        isBetween(23 * 60, 22 * 60, 7 * 60) && isBetween(0, 22 * 60, 7 * 60) && !isBetween(7 * 60, 22 * 60, 7 * 60) &&
            isBetween(60, 60, 120) && !isBetween(120, 60, 120) && isBetween(5, 60, 60),
        "The hours of the night are others"
    );
    const auto plain = colorTable(256, 0);
    const auto warm = colorTable(1024, 1);
    require(
        plain.size() == 768 && plain[0] == 0 && plain[128] == 128 * 257 && plain[255] == 65535 &&
            plain[767] == 65535,
        "The colors change without warmth"
    );
    require(
        warm.size() == 3072 && warm[1023] == 65535 && warm[2047] < 60000 && warm[3071] < warm[2047] &&
            warm[1024] == 0,
        "The white is not warm"
    );
}

// What the menus of the screen and of the song have beside their rows.
void contents() {
    std::string asked;
    const auto slider = SliderRow::brightness([](double) {});
    const auto display = DisplayContent::create(
        slider,
        [&](bool isOn) { asked += isOn ? "dark;" : "light;"; },
        [&](bool isOn) { asked += isOn ? "warm;" : "cold;"; }
    );
    display->setDark(false);
    display->setNightShift({});
    const auto toggles = morphglass::testing::all<morphglass::Button>(display);
    require(toggles.size() == 2, "The screen does not have its two toggles");
    require(toggles[0]->isEnabled() && !toggles[1]->isEnabled(), "What there is not can be turned on");
    toggles[0]->sendActionsForControlEvents(morphglass::ControlEvent::TouchUpInside);
    display->setDark(true);
    toggles[0]->sendActionsForControlEvents(morphglass::ControlEvent::TouchUpInside);
    require(asked == "dark;light;", "A toggle does not ask for the opposite: " + asked);

    asked.clear();
    auto actions = std::make_shared<MediaActions>();
    actions->setPlaying = [&](const auto &player, bool isOn) {
        asked += player + (isOn ? " play;" : " pause;");
    };
    actions->skip = [&](const auto &player, bool forward) {
        asked += player + (forward ? " next;" : " back;");
    };
    const auto media = MediaContent::create(actions);
    const auto buttons = morphglass::testing::all<morphglass::Button>(media);
    for (const auto &button : buttons) {
        button->sendActionsForControlEvents(morphglass::ControlEvent::TouchUpInside);
    }
    require(asked.empty(), "With nothing that plays it asks for something: " + asked);
    MediaItem item{.player = "one", .title = "Song", .playing = true};
    item.canGoNext = true;
    media->setItem(item);
    for (const auto &button : buttons) {
        button->sendActionsForControlEvents(morphglass::ControlEvent::TouchUpInside);
    }
    require(asked == "one pause;one next;", "The song does not obey: " + asked);
}

void edges() {
    Desktop desktop(1512, 900);
    StatusBar &status = desktop.status();
    NetworkState state = wifi();
    status.setNetwork(state);
    desktop.scene.advance();
    desktop.tap(status.icon(StatusBar::Menu::WiFi));
    desktop.scene.advance(1);
    const auto menu = status.menu()->view();
    require(!menu->mask(), "A menu that is seen whole fades");
    while (state.networks.size() < 30) {
        state.networks.push_back(
            {.name = "network " + std::to_string(state.networks.size()), .isKnown = true}
        );
    }
    status.setNetwork(state);
    desktop.scene.advance(1);
    const auto list = morphglass::testing::all<morphglass::CollectionView>(menu).front();
    // How far the top and the bottom fade.
    const auto fades = [&](double top, double bottom) {
        const auto fade = std::dynamic_pointer_cast<morphglass::GradientView>(menu->mask());
        require(fade != nullptr, "A menu that goes on does not fade");
        const auto &stops = fade->gradient().stops();
        const double height = fade->bounds().size.height;
        const auto clear = morphglass::Color::black().withAlphaComponent(0);
        return std::abs(stops[1].location * height - top) < 0.01 &&
               std::abs((1 - stops[2].location) * height - bottom) < 0.01 &&
               (stops[0].color == clear) == (top > 0) && (stops[3].color == clear) == (bottom > 0);
    };
    require(fades(0, 40), "At the start it does not fade only at the bottom");
    list->setContentOffset({0, 10}, false);
    require(fades(10, 40), "The top does not fade as it is scrolled");
    list->setContentOffset({0, list->contentSize().height - list->bounds().size.height}, false);
    require(fades(40, 0), "At the end it does not fade only at the top");
}

// The icons that programs add, and their menus.
void tray() {
    using Menu = StatusBar::Menu;
    Desktop desktop(1512, 900);
    StatusBar &status = desktop.status();
    status.setBluetooth({.isPresent = true, .isOn = true});
    TrayItem chat{.number = 1, .name = "Chat", .canOpen = true};
    chat.rows = {
        {.id = 1, .title = "Chat", .isEnabled = false},
        {.id = 2, .isLine = true},
        {.id = 3, .title = "Mute", .isMarkable = true, .isMarked = true},
        {.id = 4, .title = "Status", .isMenu = true},
        {.id = 5, .isLine = true},
        {.id = 6, .title = "Quit"},
        {.id = 7, .isLine = true}
    };
    TrayItem sync{.number = 2, .name = "Sync"};
    sync.rows = {{.id = 1, .title = "Pause"}};
    const TrayItem old{.number = 3, .name = "Old"};
    status.setTray({chat, sync, old});
    desktop.scene.advance();
    const auto x = [&](Menu menu) { return desktop.scene.centerOf(status.icon(menu)).x; };
    require(
        x(menuOf(3)) < x(menuOf(2)) && x(menuOf(2)) < x(menuOf(1)) && x(menuOf(1)) < x(Menu::Bluetooth),
        "The icons are not in their order"
    );
    require(status.icon(menuOf(1))->accessibilityLabel() == "Chat", "The icon has no name");

    desktop.tap(status.icon(menuOf(1)));
    desktop.requireMenu(menuOf(1), "after the icon of a program is pressed");
    require(desktop.asked == "show 1 0", "The program does not know: " + desktop.asked);
    const auto row = [&](const std::string &id) { return status.menu()->rows().at(id); };
    require(
        status.menu()->rows().size() == 5 && row("open").title == "Open Chat" && !row("row 1").isEnabled &&
            row("row 3").icon == "checkmark" && !row("row 3").hidesIcon && row("row 4").isPage &&
            row("row 6").hidesIcon,
        "The menu is not what the program says"
    );
    desktop.asked.clear();
    desktop.tap(status.menu()->cell("row 1"));
    desktop.requireMenu(menuOf(1), "after a press on what cannot be pressed");
    require(desktop.asked.empty(), "What cannot be pressed does something");

    // A page of its own, which the program fills as it opens, and another in it.
    desktop.tap(status.menu()->cell("row 4"));
    require(desktop.asked == "show 1 4" && status.menu()->rows().size() == 1, "The page is not there");
    chat.rows[3].rows = {
        {.id = 8, .title = "Away"},
        {.id = 9, .title = "More", .isMenu = true, .rows = {{.id = 10, .title = "Hidden"}}}
    };
    status.setTray({chat, sync, old});
    desktop.scene.advance(0.6);
    desktop.tap(status.menu()->cell("row 9"));
    require(desktop.asked == "show 1 9" && row("row 10").title == "Hidden", "There is no page in a page");
    desktop.tap(status.menu()->cell("back"));
    require(status.menu()->rows().contains("row 8"), "It does not go back to the page before");
    desktop.tap(status.menu()->cell("row 9"));
    chat.rows[3].rows.pop_back();
    status.setTray({chat, sync, old});
    desktop.scene.advance(0.8);
    require(status.menu()->rows().contains("row 8"), "The page of what is gone stays");
    desktop.tap(status.menu()->cell("row 8"));
    require(desktop.asked == "choose 1 8" && !desktop.wasOpen, "It is not chosen: " + desktop.asked);
    desktop.requireMenu({}, "after a row is chosen");
    desktop.tap(status.icon(menuOf(1)));
    desktop.tap(status.menu()->cell("open"));
    require(desktop.asked == "open 1" && !desktop.wasOpen, "It is not opened: " + desktop.asked);

    // Without a menu a press is for the program, and the pointer goes over it.
    desktop.tap(status.icon(menuOf(3)));
    require(desktop.asked == "open 3", "The program is not told of a press: " + desktop.asked);
    desktop.requireMenu({}, "after the icon of a program without a menu is pressed");
    desktop.tap(status.icon(menuOf(1)));
    desktop.hover(desktop.scene.centerOf(status.icon(menuOf(3))));
    desktop.requireMenu(menuOf(1), "with the pointer over one without a menu");
    desktop.hover(desktop.scene.centerOf(status.icon(menuOf(2))));
    desktop.requireMenu(menuOf(2), "with the pointer over another program");
    require(!status.menu()->rows().contains("open"), "It opens what does not say so");
    require(row("row 1").icon.empty(), "There is room for a mark that no row has");

    // The program ends with its menu open.
    status.setTray({chat});
    desktop.scene.advance(0.8);
    desktop.requireMenu({}, "after the program ends");
    desktop.hover(desktop.scene.centerOf(status.icon(Menu::Bluetooth)));
    desktop.tap(status.icon(menuOf(1)));
    status.setTray({});
    desktop.scene.advance(0.8);
    desktop.requireMenu({}, "after the last program ends");

    // It ends by its own menu, which goes back to where the icon was.
    status.setTray({chat});
    desktop.scene.advance(0.6);
    desktop.tap(status.icon(menuOf(1)));
    desktop.scene.advance(0.8);
    const auto leaving =
        status.menu()->navigationController()->popoverPresentationController()->presentedView();
    status.open({});
    desktop.scene.advance(0.06);
    status.setTray({});
    desktop.scene.advance(0.06);
    const auto corner =
        leaving->window() ? leaving->convertPointToView({0, 0}, leaving->window()) : std::nullopt;
    require(corner && corner->y < 60, "The menu of a program that ends goes to the middle of the screen");
    desktop.scene.advance(0.8);

    // The one whose window is in use is the application at the left, with what it adds to its menu.
    chat.process = 70;
    status.setTray({chat, sync});
    status.setApplication({.name = "Notes", .process = 8});
    desktop.scene.advance(0.6);
    require(!status.icon(menuOf(1))->isHidden(), "Another window takes the icon of a program");
    const double before = x(menuOf(2));
    status.setApplication({.name = "Chat Beta", .process = 70});
    desktop.scene.advance(0.6);
    require(
        status.icon(menuOf(1))->isHidden() && !status.icon(menuOf(2))->isHidden() && x(menuOf(2)) > before,
        "The program in use is at both sides"
    );
    desktop.tap(status.icon(Menu::Application));
    require(
        desktop.asked == "show 1 0" && row("Quit").title == "Quit Chat Beta" &&
            row("row 3").title == "Mute" && !status.menu()->rows().contains("open"),
        "The application does not have the menu of its program: " + desktop.asked
    );
    desktop.key(morphglass::Key::Escape);
    status.setApplication({.name = "SYNC"});
    desktop.scene.advance(0.6);
    require(
        !status.icon(menuOf(1))->isHidden() && status.icon(menuOf(2))->isHidden(),
        "A program is not known by its name"
    );
    status.setApplication({.name = "Notes", .process = 8});

    // They do not go under the island, and go on at its other side.
    std::vector<TrayItem> many;
    for (uint32_t number = 10; number < 60; ++number) {
        many.push_back({.number = number, .name = "Many", .rows = sync.rows});
    }
    status.setTray(many);
    desktop.scene.advance();
    require(
        !status.icon(menuOf(10))->isHidden() && status.icon(menuOf(59))->isHidden(),
        "There is room for all of them"
    );
    for (const TrayItem &each : many) {
        const auto icon = status.icon(menuOf(each.number));
        const auto frame = icon->frame();
        require(
            icon->isHidden() || frame.origin.x >= 756 + 125 || frame.origin.x + frame.size.width <= 756 - 125,
            "One is under the island"
        );
        require(
            icon->isHidden() || frame.origin.x > x(Menu::Application), "One is over the menus of the left"
        );
    }
    const auto isAtTheLeft = [&](const TrayItem &each) {
        return !status.icon(menuOf(each.number))->isHidden() && x(menuOf(each.number)) < 756;
    };
    require(std::ranges::any_of(many, isAtTheLeft), "The space at the left of the island is empty");
}

// What the programs send for it.
void traySent() {
    const auto rows = [](const char *text) {
        g_autoptr(GError) error = nullptr;
        g_autoptr(GVariant) value = g_variant_parse(G_VARIANT_TYPE("av"), text, nullptr, nullptr, &error);
        require(value != nullptr, error ? error->message : "");
        return sentRows(value);
    };
    const auto sent = rows(
        "[<(1, {'label': <'_File __ a_'>, 'toggle-type': <'checkmark'>, 'toggle-state': <1>}, @av [])>,"
        " <(2, {'type': <'separator'>}, @av [])>, <(3, {'label': <'No'>, 'visible': <false>}, @av [])>,"
        " <(4, {'label': <'In'>, 'children-display': <'submenu'>, 'enabled': <false>},"
        " [<(5, {'label': <'Deep'>, 'toggle-type': <'radio'>, 'toggle-state': <0>}, @av [])>])>,"
        " <(1, {'label': <'Again'>}, @av [])>, <(6, @a{sv} {}, @av [])>, <'other'>, <(7, {'label': <3>}, @av "
        "[])>]"
    );
    require(
        sent.size() == 3 && sent[0].title == "File _ a" && sent[0].isMarked && sent[1].isLine &&
            sent[2].isMenu && !sent[2].isEnabled && sent[2].rows.size() == 1 && sent[2].rows[0].isMarkable &&
            !sent[2].rows[0].isMarked,
        "The rows are not read"
    );
    std::string deep = "@av []";
    for (int id = 30; id > 0; --id) {
        deep = "[<(" + std::to_string(id) + ", {'label': <'a'>, 'children-display': <'submenu'>}, " + deep +
               ")>]";
    }
    int depth = 0;
    const auto nested = rows(deep.c_str());
    for (const auto *each = &nested; !each->empty(); each = &each->front().rows) {
        ++depth;
    }
    require(depth == 9 && sentRows(nullptr).empty(), "A menu has no end: " + std::to_string(depth));

    // A, R, G and B of one color, in the sizes that are asked for.
    const auto icon =
        [](std::vector<std::pair<int, int>> sizes, std::array<uint8_t, 4> color, int missing = 0) {
            GVariantBuilder all;
            g_variant_builder_init(&all, G_VARIANT_TYPE("a(iiay)"));
            for (const auto &[width, height] : sizes) {
                std::vector<uint8_t> bytes;
                for (int index = 0; index < std::min(width * height, 1 << 16); ++index) {
                    bytes.insert(bytes.end(), color.begin(), color.end());
                }
                bytes.resize(bytes.size() - missing);
                g_variant_builder_add(
                    &all,
                    "(ii@ay)",
                    width,
                    height,
                    g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE, bytes.data(), bytes.size(), 1)
                );
            }
            g_autoptr(GVariant) value = g_variant_ref_sink(g_variant_builder_end(&all));
            return sentIcon(value);
        };
    const auto red = icon({{16, 16}, {128, 128}, {48, 48}, {22, 22}}, {128, 255, 0, 0});
    require(red && red->pixelSize().width == 48, "It is not the smallest that is sharp");
    std::vector<uint8_t> pixels;
    require(
        red->source()->rasterize(1, 1, {1, 1}, pixels) && pixels == std::vector<uint8_t>{0, 0, 128, 128},
        "Its colors are not those that are sent"
    );
    require(icon({{16, 16}, {22, 22}}, {255, 0, 0, 0})->pixelSize().width == 22, "It is not the largest");
    require(
        !icon({{22, 22}}, {255, 0, 0, 0}, 1) && !icon({{-1, -1}}, {255, 0, 0, 0}) &&
            !icon({{2000, 2000}}, {255, 0, 0, 0}) && !icon({}, {}) && !sentIcon(nullptr),
        "An icon that is not what it says is read"
    );
    require(
        near(headerIcon(red)->size().height, 17) && !headerIcon(red)->rendersAsTemplate() &&
            headerIcon(icon({{48, 48}}, {255, 20, 20, 20}))->rendersAsTemplate(),
        "A black icon is not drawn as the others"
    );
}

// Which applications a text finds, and in which order.
void finding() {
    using Kind = ApplicationKind;
    const std::vector<Application> all{
        {.id = "archivos", .name = "Archivos", .words = "Files nautilus", .kind = Kind::Utilities},
        {.id = "camara", .name = "Cámara", .words = "Camera", .kind = Kind::Creativity},
        {.id = "firefox", .name = "Firefox", .words = "Web Browser", .kind = Kind::Utilities},
        {.id = "studio", .name = "Archive Studio", .words = "", .kind = Kind::Creativity},
        {.id = "obs", .name = "OBS Studio", .words = "Recorder", .kind = Kind::Creativity},
        {.id = "surfire", .name = "Surfire", .words = "", .kind = Kind::Games}
    };
    const auto found = [&](const std::string &text, std::optional<Kind> kind = {}) {
        std::string ids;
        for (const size_t index : findApplications(all, text, kind)) {
            ids += all[index].id + " ";
        }
        return ids;
    };
    require(found("") == "archivos camara firefox studio obs surfire ", "Not all are there: " + found(""));
    require(found("  ") == found(""), "Spaces are looked for");
    require(found("ARCHI") == "archivos studio ", "Capital letters matter: " + found("ARCHI"));
    require(found("camara") == "camara ", "Accents matter: " + found("camara"));
    require(found("fi") == "firefox surfire archivos ", "The likeliest is not the first: " + found("fi"));
    require(found("studio") == "studio obs ", "The words of a name are not found: " + found("studio"));
    require(found("nautilus") == "archivos ", "It is not found by its program");
    require(
        found("studio", Kind::Games).empty() && found("", Kind::Games) == "surfire ", "The kind is not kept"
    );
    require(found("zzz").empty(), "What is not there is found");

    require(
        restOfName("Firefox", "fire") == "fox" && restOfName("Cámara", "cá") == "mara", "The rest is wrong"
    );
    require(restOfName("Vim", "vim") == "" && !restOfName("Vim", "im"), "The rest of a whole name is wrong");
    require(
        kindOf("GTK;Settings;AudioVideo;") == Kind::Utilities &&
            kindOf("AudioVideo;Player;") == Kind::Entertainment && kindOf("Game;Utility;") == Kind::Games &&
            kindOf("") == Kind::Other && kindOf("X-Own;") == Kind::Other,
        "The kinds are wrong"
    );

    const auto folder =
        std::filesystem::temp_directory_path() / ("dewmorph-recent-" + std::to_string(getpid()));
    require(keptRecent(folder).empty(), "There is one before any is opened");
    keepRecent({"b.desktop", "a.desktop"}, folder);
    const auto kept = keptRecent(folder);
    std::filesystem::remove_all(folder);
    require(kept == std::vector<std::string>{"b.desktop", "a.desktop"}, "The last ones are not kept");
}

// The field that finds the applications, and all of them.
// The password of an administrator, which nothing else gets in the way of.
void authorization() {
    using Key = morphglass::Key;
    Desktop desktop(1512, 900);
    const auto ask = [&](std::optional<AuthorizationRequest> request) {
        desktop.bar->setAuthorization(std::move(request));
        desktop.scene.advance(0.8);
    };
    const auto view = [&]() -> AuthorizationView & {
        require(desktop.bar->authorization() != nullptr, "It does not ask for the password");
        return *desktop.bar->authorization();
    };
    // Over the launcher, and over a menu.
    desktop.bar->hear("applications");
    desktop.scene.advance(0.6);
    ask(AuthorizationRequest{1, "A program wants to change the time.", "Somebody"});
    require(!desktop.bar->launcher() && desktop.captures, "The launcher is still there");
    require(
        near(view().panel()->bounds().size.width, 260) && view().message()->text().starts_with("A program"),
        "It does not say what it is for"
    );
    require(!view().button()->isEnabled(), "It sends nothing");
    desktop.asked.clear();
    desktop.key(Key::Return);
    require(desktop.asked.empty(), "It sends an empty password: " + desktop.asked);
    desktop.bar->hear("search");
    desktop.scene.tap({20, 600});
    desktop.scene.advance(0.6);
    require(view().isIn() && !desktop.bar->launcher(), "Something else closes it");

    view().field()->insertText("wrong");
    desktop.tap(view().button());
    require(desktop.asked == "authorize 1 wrong", "It is not sent: " + desktop.asked);
    require(!view().field()->isEnabled() && !view().button()->isEnabled(), "It is sent twice");
    view().refuse("");
    desktop.scene.advance(0.8);
    require(view().field()->text().empty() && view().field()->isEnabled(), "There is no other try");
    view().field()->insertText("right");
    desktop.key(Key::Return);
    require(desktop.asked == "authorize 1 right", "Return does not send it: " + desktop.asked);
    ask({});
    require(!desktop.bar->authorization() && !desktop.captures, "It stays once it is over");

    desktop.tap(desktop.status().icon(StatusBar::Menu::System));
    ask(AuthorizationRequest{2, "Another one.", "Somebody"});
    desktop.scene.advance(0.8);
    require(!desktop.status().openMenu() && view().isIn(), "It does not come after a menu");
    desktop.key(Key::Escape);
    require(desktop.asked == "do not authorize 2", "Escape does not cancel it: " + desktop.asked);
    // The next one takes its place, and one that ends before it is seen is not.
    ask(AuthorizationRequest{3, "The next one.", "Somebody"});
    require(view().message()->text() == "The next one.", "The next one is not asked for");
    desktop.bar->setAuthorization({});
    desktop.bar->setAuthorization(AuthorizationRequest{4, "Late.", "Somebody"});
    desktop.bar->setAuthorization({});
    desktop.scene.advance(0.8);
    require(!desktop.bar->authorization() && !desktop.captures, "One that is over is asked for");

    // With the face, which leaves the password there.
    ask(AuthorizationRequest{5, "With the face.", "Somebody", true});
    const auto state = [&] { return view().faceScan()->state(); };
    require(state() == morphglass::FaceScanState::Scanning, "It does not show that it looks");
    require(view().field()->isEnabled(), "The password cannot be typed meanwhile");
    view().showFace(false);
    desktop.scene.advance(1);
    require(state() == morphglass::FaceScanState::Failed && view().isIn(), "Another face is not refused");
    ask({});
    ask(AuthorizationRequest{6, "With the face.", "Somebody", true});
    view().showFace(true);
    desktop.bar->setAuthorization({});
    desktop.scene.advance(0.5);
    require(desktop.bar->authorization() && view().isIn(), "The check mark is not seen");
    desktop.scene.advance(1.2);
    require(!desktop.bar->authorization() && !desktop.captures, "It stays after the check mark");
}

// What gpg asks, and what it is told.
void pinentry() {
    using Key = morphglass::Key;
    PinDialogue dialogue;
    const auto tell = [&](const char *line) { return dialogue.hear(line).value_or("asks"); };
    require(
        tell("OPTION default-ok=_Aceptar") == "OK\n" && tell("OPTION lc-ctype es_AR") == "OK\n", "No options"
    );
    require(
        tell("OPTION constraints-enforce").starts_with("ERR 83886254"), "It says that it knows an option"
    );
    require(tell("SETNOTOK No").starts_with("ERR 83886355"), "It says that it has three buttons");
    require(tell("GETINFO flavor") == "D dewmorph\nOK\n", "It has another name");
    for (const char *line :
         {"SETDESC For%0A100%25 of it",
          "SETPROMPT Frase:",
          "SETREPEAT Otra:",
          "SETREPEATERROR No",
          "SETQUALITYBAR",
          "SETERROR Bad",
          "SETTIMEOUT 30"}) {
        require(tell(line) == "OK\n", std::string("It does not know ") + line);
    }
    require(tell("GETPIN") == "asks", "It does not ask");
    const PinQuestion both = dialogue.takeQuestion();
    require(
        both.request.message == "For\n100% of it" && both.request.prompt == "Frase" &&
            both.request.again == "Otra" && both.request.accept == "Aceptar" && both.isRated &&
            both.error == "Bad" && both.seconds == 30,
        "It asks for something else"
    );
    require(pinAnswer(both, "a%b\n") == "S PIN_REPEATED\nD a%25b%0A\nOK\n", "It is not told as it was typed");
    require(pinAnswer(both, "") == "S PIN_REPEATED\nOK\n", "An empty one is not told");
    require(pinAnswer(both, {}).starts_with("ERR 83886179"), "It is not told that it was left");
    tell("GETPIN");
    const PinQuestion one = dialogue.takeQuestion();
    require(
        one.request.again.empty() && one.error.empty() && !one.isRated, "What was for the one before is there"
    );
    std::string told = pinAnswer(one, std::string(2000, '%'));
    size_t longest = 0;
    for (size_t start = 0, end = 0; (end = told.find('\n', start)) != std::string::npos; start = end + 1) {
        longest = std::max(longest, end - start);
    }
    require(longest < 1000 && std::ranges::count(told, '%') == 2000, "A long one does not fit");
    tell("CONFIRM --one-button");
    const PinQuestion message = dialogue.takeQuestion();
    require(message.request.refuse.empty() && pinAnswer(message, {}) == "OK\n", "A message has two answers");
    tell("CONFIRM");
    const PinQuestion sure = dialogue.takeQuestion();
    require(sure.request.refuse == "Cancel" && sure.request.prompt.empty(), "It asks for a password");
    require(tell("BYE") == "OK\n" && dialogue.isOver(), "It goes on");

    // What is seen.
    std::optional<std::optional<std::string>> answer;
    std::string rated;
    const auto show = [&](const PinQuestion &question) {
        answer.reset();
        return std::make_shared<PinController>(
            question,
            nullptr,
            PinController::Handlers{
                .answer = [&](const auto &password) { answer = password; },
                .rate =
                    [&](const std::string &password) {
                        rated = password;
                        return -20;
                    }
            }
        );
    };
    {
        const auto controller = show(both);
        Hands hands({1512, 900});
        hands.scene.window->setRootViewController(controller);
        hands.scene.advance(0.8);
        const auto &view = *controller->asking();
        const auto key = [&](Key key) { hands.key(key); };
        require(view.field()->isFirstResponder(), "The keyboard is not for the password");
        view.field()->insertText("one");
        require(rated == "one", "It is not rated");
        key(Key::Return);
        require(!answer && view.secondField()->isFirstResponder(), "Return does not go to the second one");
        view.secondField()->insertText("two");
        key(Key::Return);
        require(!answer && view.secondField()->text().empty(), "Two that are not the same are taken");
        view.secondField()->insertText("one");
        key(Key::Return);
        require(answer == std::optional<std::string>("one"), "It is not told");
    }
    {
        const auto controller = show(sure);
        Hands hands({1512, 900});
        hands.scene.window->setRootViewController(controller);
        hands.scene.advance(0.8);
        require(!controller->asking()->field(), "A question has a field");
        hands.key(Key::Escape);
        require(answer && !*answer, "Escape does not leave it");
    }
}

// What is read of what is copied, and for how long.
void clippings() {
    const std::string text = "text/plain;charset=utf-8";
    require(
        wantedType({"TEXT", "text/plain", "image/png", "text/plain;charset=UTF-8"}) ==
            "text/plain;charset=UTF-8",
        "A text is not taken as such"
    );
    require(wantedType({"text/html", "image/jpeg", "image/png"}) == "image/png", "A picture is not taken");
    require(wantedType({"text/plain", "text/uri-list"}) == "text/uri-list", "Files are taken for a text");
    require(!wantedType({"text/plain", "x-kde-passwordManagerHint"}), "A password is kept");
    require(!wantedType({"text/html"}) && !wantedType({}), "What cannot be shown is taken");
    // For when the program that has it closes.
    require(
        keptTypes({"text/html", "UTF8_STRING", "image/png", "text/plain", "application/x-own"}) ==
                std::vector<std::string>{"UTF8_STRING", "text/html"} &&
            keptTypes({"text/plain", "x-special/gnome-copied-files", "text/uri-list"}) ==
                std::vector<std::string>{"text/uri-list", "text/plain", "x-special/gnome-copied-files"},
        "It does not keep what is pasted"
    );
    require(
        keptTypes({"text/plain", "x-kde-passwordManagerHint"}).empty(), "A password outlives its program"
    );
    const auto kept = [](const char *data) { return std::make_shared<const std::string>(data); };
    const std::map<std::string, std::shared_ptr<const std::string>> page{
        {"UTF8_STRING", kept("words")}, {"text/html", kept("<b>words</b>")}
    };
    require(
        *dataOf(page, "text/plain") == "words" && *dataOf(page, "text/html") == "<b>words</b>" &&
            !dataOf(page, "image/png"),
        "It gives something else than what is asked for"
    );

    require(clippingOf(text, "  two\n\twords ")->title == "two words", "The text is not in a line");
    require(!clippingOf(text, " \n ") && !clippingOf("image/png", "no picture"), "Nothing is something");
    require(clippingOf(text, "caf\xff")->data->size() == 4, "What is copied is changed");
    require(g_utf8_validate(clippingOf(text, "caf\xff")->title.c_str(), -1, nullptr), "It cannot be shown");
    std::string accents;
    for (int index = 0; index < 5000; ++index) {
        accents += "ñ";
    }
    const auto largest = clippingOf(text, accents);
    require(
        largest->title.size() == 400 && largest->words.size() == 4000, "A letter is cut, or the text is long"
    );
    const auto files = clippingOf("text/uri-list", "#x\r\nfile:///a/My%20File.txt\r\nfile:///b/two.txt\r\n");
    require(files->title == "My File.txt and 1 more" && files->words == "My File.txt two.txt ", files->title);
    const auto png = encode(*morphglass::Image::fromSource(
        std::make_shared<Pixels>(200, 100, std::vector<uint32_t>(20000, 0xff3060c0), true), 1
    ));
    const auto picture = clippingOf("image/png", std::string(png.begin(), png.end()));
    require(
        picture && picture->title == "Image, 200 × 100" &&
            picture->icon->size().width == 2 * Application::iconSide,
        "The picture is not seen"
    );

    const auto now = std::chrono::system_clock::now();
    std::vector<Clipping> all;
    for (const char *each : {"one", "two", "one"}) {
        remember(all, clippingOf(text, each), now);
    }
    require(all.size() == 2 && all[0].title == "one" && all[1].title == "two", "The same is there twice");
    remember(all, clippingOf(text, "three"), now + std::chrono::hours(7));
    remember(all, {}, now + std::chrono::hours(9));
    require(all.size() == 1 && all[0].title == "three", "What is old stays");
    for (int index = 0; index < 60; ++index) {
        remember(all, clippingOf(text, "text " + std::to_string(index)), now);
    }
    require(all.size() == 50 && all[0].title == "text 59", "There are too many");
    for (int index = 0; index < 10; ++index) {
        remember(all, clippingOf(text, std::to_string(index) + std::string(10 << 20, 'a')), now);
    }
    require(all.size() == 6, "They take too much memory: " + std::to_string(all.size()));
}

// All of the applications over the whole screen, in pages.
void launchpad() {
    using Key = morphglass::Key;
    Desktop desktop(1440, 900);
    std::vector<Application> all;
    for (int index = 0; index < 80; ++index) {
        const std::string id = std::to_string(index);
        all.push_back({.id = id, .name = "App " + id});
    }
    desktop.bar->setApplications(all);
    desktop.bar->setLauncher(true, false);
    const auto view = [&]() -> LaunchpadView & {
        require(desktop.bar->launchpad() != nullptr, "The applications are not there");
        return *desktop.bar->launchpad();
    };
    const auto say = [&](const char *word) {
        desktop.bar->hear(word);
        desktop.scene.advance(0.6);
    };
    say("applications");
    require(
        !desktop.bar->launcher() && desktop.captures && desktop.isTall && desktop.isDockVeiled,
        "It is not over the whole screen"
    );
    require(view().pages() == 3 && view().shown().size() == 80 && !view().selected(), "They are not in 3 pages");
    for (const Key key : {Key::Down, Key::Down, Key::Right}) {
        desktop.key(key);
    }
    require(view().selected() == "8", "The arrows do not go by the grid: " + view().selected().value_or("none"));
    for (int step = 0; step < 5; ++step) {
        desktop.key(Key::Down);
    }
    require(view().selected() == "29" && view().page() == 0, "The arrow goes past the foot of its page");
    for (int step = 0; step < 6; ++step) {
        desktop.key(Key::Right);
    }
    require(view().selected() == "35" && view().page() == 1, "The page does not turn with the arrows");
    desktop.key(Key::PageDown);
    require(view().page() == 2 && !view().selected(), "The page does not turn with its key");
    desktop.key(Key::PageDown);
    require(view().page() == 2, "It goes past the last page");
    desktop.wheel({700, 500}, {0, 48});
    require(view().page() == 1, "The wheel does not turn the page: " + std::to_string(view().page()));
    morphglass::testing::all<morphglass::TextField>(desktop.bar->launchpad()).front()->insertText("app 7");
    desktop.scene.advance(0.6);
    require(view().page() == 0 && view().selected() == "7" && view().shown().size() == 11, "It does not find");
    desktop.key(Key::Escape);
    require(view().shown().size() == 80, "Escape does not forget what was typed");
    desktop.key(Key::Escape);
    require(
        !desktop.bar->launchpad() && !desktop.captures && !desktop.isTall && !desktop.isDockVeiled,
        "Escape does not close it"
    );
    say("applications");
    desktop.key(Key::Right);
    desktop.key(Key::Return);
    desktop.scene.advance(0.6);
    require(!desktop.bar->launchpad() && desktop.asked == "application 0", "It is not opened: " + desktop.asked);
    say("applications");
    say("applications");
    require(!desktop.bar->launchpad(), "The word does not close it");
    say("applications");
    desktop.press({10, 500});
    desktop.scene.advance(0.6);
    require(!desktop.bar->launchpad(), "A press beside them does not close it");
    // The search is still the field.
    say("applications");
    say("search");
    desktop.scene.advance(0.6);
    require(
        desktop.bar->launcher() && !desktop.bar->launchpad() && !desktop.isDockVeiled,
        "The search does not take its place"
    );
}

// What was copied, in the list of the launcher.
void clipboard() {
    using Key = morphglass::Key;
    Desktop desktop(1512, 900);
    const auto say = [&](const char *word) {
        desktop.bar->hear(word);
        desktop.scene.advance(0.6);
    };
    const auto shown = [&] { return desktop.bar->launcher()->shown(); };
    say("clipboard");
    require(shown().empty() && desktop.bar->launcher()->showsClipboard(), "There is something at first");
    const std::string text = "text/plain";
    // The icon of the application where it was, however large.
    const auto icon = morphglass::Image::fromSource(
        std::make_shared<Pixels>(256, 256, std::vector<uint32_t>(size_t{256} * 256, 0xff3060c0), true), 1
    );
    desktop.status().setApplication({.name = "Notes", .icon = icon});
    desktop.bar->addClipping(*clippingOf(text, "first"));
    desktop.bar->addClipping(*clippingOf(text, "second one"));
    desktop.scene.advance(0.6);
    require(
        shown() == std::vector<std::string>{"2", "1"} && desktop.bar->launcher()->selected() == "2",
        "What is copied is not there, the last one first"
    );
    require(
        std::ranges::all_of(
            desktop.bar->launcher()->kindButtons(), [](const auto &each) { return each->isHidden(); }
        ),
        "It has the kinds of the applications"
    );
    desktop.bar->setApplications({{.id = "A", .name = "App"}});
    require(shown().size() == 2, "The applications take its place");
    morphglass::testing::all<morphglass::TextField>(desktop.bar->launcher()).front()->insertText("fir");
    desktop.scene.advance(0.6);
    require(shown() == std::vector<std::string>{"1"}, "It is not found");
    desktop.key(Key::Return);
    desktop.scene.advance(0.6);
    require(desktop.asked == "copy first" && !desktop.bar->launcher(), "It is not copied: " + desktop.asked);
    require(desktop.island().notice() == "Copied", "It does not say so");
    say("clipboard");
    require(shown() == std::vector<std::string>{"1", "2"}, "What was chosen is not the first");
    say("search");
    require(
        desktop.bar->launcher() && !desktop.bar->launcher()->showsClipboard() && shown().empty(),
        "The search does not take its place"
    );
    say("clipboard");
    require(desktop.bar->launcher() && desktop.bar->launcher()->showsClipboard(), "It does not come back");
    say("clipboard");
    require(!desktop.bar->launcher(), "The same word does not close it");
}

// The keys in the list of the launcher, which stays where it was scrolled to, and those read from niri's.
void keybinds() {
    Desktop desktop(1512, 900);
    desktop.bar->hear("keys");
    desktop.scene.advance(0.6);
    require(desktop.bar->launcher() && desktop.bar->launcher()->showsKeys(), "The keys are not there");
    require(desktop.bar->launcher()->shown().size() == 20, "They are not all there");
    const auto list = morphglass::testing::all<morphglass::ScrollView>(desktop.bar->launcher()).back();
    list->setContentOffset({0, 200});
    desktop.bar->view()->setNeedsLayout();
    desktop.scene.advance(0.6);
    require(near(list->contentOffset().y, 200), "A layout of the header takes the list to its top");
    desktop.bar->hear("keys");
    desktop.scene.advance(0.6);
    require(!desktop.bar->launcher(), "The same word does not close it");

    const auto folder = std::filesystem::temp_directory_path() / "dewmorph-keys-test";
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "config.kdl") << "include \"./binds.kdl\"\n";
    std::ofstream(folder / "binds.kdl")
        << "binds {\n    // Mod+X { quit; }\n    Mod+Q { close-window; }\n"
           "    Mod+Return hotkey-overlay-title=\"Terminal\" { spawn \"kitty\"; }\n}\n";
    const auto keys = keyBindings(folder / "config.kdl");
    std::filesystem::remove_all(folder);
    require(
        keys.size() == 2 && keys[0].keys == "Super + Q" && keys[0].title == "Close window" &&
            keys[1].title == "Terminal",
        "niri's are not read"
    );
}

void launcher() {
    using Kind = ApplicationKind;
    using Key = morphglass::Key;
    Desktop desktop(1512, 900);
    std::vector<Application> all;
    for (int index = 0; index < 20; ++index) {
        const std::string id(1, static_cast<char>('A' + index));
        all.push_back({.id = id, .name = "App " + id, .kind = index < 3 ? Kind::Games : Kind::Utilities});
    }
    all.push_back({.id = "Z", .name = "Zed", .words = "Music", .kind = Kind::Utilities});
    desktop.bar->setApplications(all);
    desktop.bar->setRecentApplications({"C", "gone", "B"});
    const auto view = [&]() -> LauncherView & {
        require(desktop.bar->launcher() != nullptr, "The launcher is not there");
        return *desktop.bar->launcher();
    };
    const auto say = [&](const char *word) {
        desktop.bar->hear(word);
        desktop.scene.advance(0.6);
    };
    const auto type = [&](const char *text) {
        morphglass::testing::all<morphglass::TextField>(desktop.bar->launcher()).front()->insertText(text);
        desktop.scene.advance(0.6);
    };
    const auto requireSize = [&](double width, double height, const std::string &when) {
        const auto frame = view().panel()->frame();
        require(
            near(frame.size.width, width) && near(frame.size.height, height) &&
                near(frame.origin.x, (1512 - width) / 2),
            "The glass is " + std::to_string(frame.size.width) + " x " + std::to_string(frame.size.height) +
                " " + when
        );
    };

    say("search");
    requireSize(640, 54, "at first");
    require(desktop.captures && desktop.isTall && view().shown().empty(), "It is not the field alone");
    type("a");
    requireSize(640, 470, "with a long list");
    require(view().shown().size() == 20 && view().selected() == "A", "The first one is not selected");
    require(
        view().completion()->text() == "pp A — Open", "It is not completed: " + view().completion()->text()
    );
    desktop.key(Key::Down);
    require(
        view().selected() == "B" && view().completion()->text() == "pp B — Open",
        "The arrow does not go down the list"
    );
    type("pp b");
    require(view().shown() == std::vector<std::string>{"B"}, "It does not find by what is typed");
    require(view().panel()->frame().size.height < 200, "The glass is larger than what it has");
    type("zz");
    require(view().shown().empty() && !view().selected(), "What is not there is found");
    require(
        !morphglass::testing::all<morphglass::ContentUnavailableView>(desktop.bar->view())
             .front()
             ->isHidden(),
        "It is not told that there is nothing"
    );
    desktop.key(Key::Return);
    require(desktop.asked.empty(), "Nothing is opened");
    desktop.key(Key::Escape);
    requireSize(640, 54, "after Escape");
    type("music");
    require(
        view().completion()->text() == " — Zed", "Another name is not told: " + view().completion()->text()
    );
    desktop.key(Key::Escape);

    // All of them, with the last ones first.
    desktop.key(Key::Down);
    requireSize(820, 562, "with all of them");
    require(
        view().shown().size() == 23 && view().shown()[0] == "C" && !view().selected(),
        "The last are not first"
    );
    for (const Key key : {Key::Down, Key::Down, Key::Right, Key::Down}) {
        desktop.key(key);
    }
    require(
        view().selected() == "I", "The arrows do not go by the grid: " + view().selected().value_or("none")
    );
    const auto games = view().kindButtons()[static_cast<size_t>(Kind::Games)];
    require(
        !games->isHidden() && view().kindButtons()[static_cast<size_t>(Kind::Social)]->isHidden(),
        "The kinds are not those that there are"
    );
    desktop.tap(games);
    require(view().shown() == std::vector<std::string>{"A", "B", "C"}, "The kind does not choose");
    desktop.key(Key::Delete);
    require(view().shown().size() == 23, "The kind is not deleted");
    type("12*4");
    require(view().shown() == std::vector<std::string>{"="}, "A calculation is not made");
    require(view().completion()->text() == " = 48", "It says " + view().completion()->text());
    desktop.key(Key::Return);
    require(
        desktop.asked == "copy 48" && !desktop.bar->launcher(),
        "What comes of it is not copied: " + desktop.asked
    );
    say("applications");
    type("b");
    desktop.key(Key::Return);
    require(!desktop.bar->launcher() && !desktop.captures && !desktop.isTall, "It stays after one is opened");
    require(desktop.asked == "application B", "It is not opened: " + desktop.asked);
    require(desktop.recent == std::vector<std::string>{"B", "C", "gone"}, "It is not the last one");

    // In a list too, as large, where the arrows go down one by one.
    say("applications");
    require(!view().more()->isHidden(), "There is no choice of a list");
    view().setListsAll(true);
    desktop.scene.advance(0.6);
    requireSize(820, 562, "in a list");
    desktop.key(Key::Down);
    desktop.key(Key::Down);
    require(view().selected() == "C", "The list goes as the grid: " + view().selected().value_or("none"));
    desktop.key(Key::Escape);

    // It comes and goes with its word, with Escape, with a press beside it, and after a menu.
    say("applications");
    requireSize(820, 562, "from its word");
    say("applications");
    require(!desktop.bar->launcher(), "The word does not close it");
    say("search");
    desktop.key(Key::Escape);
    require(!desktop.bar->launcher(), "Escape does not close it");
    say("search");
    desktop.press({100, 700});
    desktop.scene.advance(0.6);
    require(!desktop.bar->launcher(), "A press beside it does not close it");
    desktop.tap(desktop.status().icon(StatusBar::Menu::System));
    say("search");
    desktop.scene.advance(0.6);
    require(!desktop.status().openMenu() && desktop.bar->launcher(), "It does not take the place of a menu");
    // What is installed meanwhile is there too.
    all.push_back({.id = "new", .name = "App New"});
    type("app new");
    desktop.bar->setApplications(all);
    desktop.scene.advance(0.6);
    require(view().selected() == "new", "What is installed is not found");
    say("screenshot");
    require(!desktop.bar->launcher() && desktop.bar->capture(), "A screenshot does not take its place");
}

std::shared_ptr<const morphglass::Image> plain(size_t width, size_t height, uint32_t color) {
    return morphglass::Image::fromSource(
        std::make_shared<Pixels>(width, height, std::vector<uint32_t>(width * height, color), true)
    );
}

// Those that there are in a folder, and what is seen through the glass once there is another.
void wallpapers() {
    const auto folder = std::filesystem::temp_directory_path() / ("dewmorph-" + std::to_string(getpid()));
    std::filesystem::create_directories(folder / "all");
    const auto write = [&](const char *name, const std::vector<uint8_t> &bytes) {
        std::ofstream(folder / "all" / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    };
    const auto png = encode(*plain(1600, 900, 0xff0000ff));
    for (const char *name :
         {"duna-kxoqdm.png", "casa-en-el-lago-x621xo.png", "un-bosque.PNG", "Marea.live.png"}) {
        write(name, png);
    }
    write("Marea.live.mp4", {0});
    write("broken.jpg", {1, 2, 3});
    write("notes.txt", {'a'});
    auto found = findWallpapers(folder / "all");
    std::string names;
    for (const Wallpaper &one : found) {
        names += one.name + (one.video.empty() ? "," : "*,");
    }
    require(names == "Marea*,Broken,Casa en el lago,Duna,Un bosque,", "The wallpapers are " + names);
    const auto kept = folder / "small";
    std::filesystem::create_directories(kept);
    std::ofstream(kept / "old.png") << "of another time";
    loadSmall(found, kept);
    require(found.size() == 4, "What is not a picture is a wallpaper");
    require(
        near(found[0].small->pixelSize().width, 768) && near(found[0].small->pixelSize().height, 432),
        "The small ones are not small"
    );
    const auto files = std::distance(std::filesystem::directory_iterator(kept), {});
    require(files == 4, "What is kept of them is not what there is: " + std::to_string(files));
    std::filesystem::remove_all(folder / "all");
    require(findWallpapers(folder / "all").empty(), "There are some without a folder");
    std::filesystem::remove_all(folder);

    // The login screen has a copy, only where it was left a file for it.
    std::filesystem::create_directories(folder);
    const auto text = [](const std::filesystem::path &file) {
        std::ifstream in(file);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    std::ofstream(folder / "picture") << "new";
    shareWithLogin(folder / "picture", folder / "login");
    require(!std::filesystem::exists(folder / "login"), "It is written without a login screen");
    std::ofstream(folder / "login") << "the one before";
    shareWithLogin(folder / "gone", folder / "login");
    require(text(folder / "login") == "the one before", "One that is gone takes the one that there was");
    shareWithLogin(folder / "picture", folder / "login");
    require(text(folder / "login") == "new", "The login screen has the one before");
    require(
        lockedWallpaper(folder / "picture") == folder / "picture" && lockedWallpaper("") == wallpaper() &&
            lockedWallpaper(folder / "gone") == wallpaper(),
        "The lock screen has another"
    );
    std::filesystem::remove_all(folder);

    // White above, where only a part of it is seen: a wide screen does not see it, and a tall one does.
    std::vector<uint32_t> snow(1600 * 1000, 0xff000000);
    std::fill_n(snow.begin(), 1600 * 100, 0xffffffff);
    std::filesystem::create_directories(folder / "all");
    write(
        "peak.png", encode(*morphglass::Image::fromSource(std::make_shared<Pixels>(1600, 1000, snow, true)))
    );
    const auto peak = loadImage(folder / "all" / "peak.png");
    std::filesystem::remove_all(folder);
    require(
        lightnessAbove(*peak, {1600, 1000}, 32) > 0.99 && lightnessAbove(*peak, {800, 1000}, 32) > 0.99 &&
            lightnessAbove(*peak, {1600, 800}, 32) < 0.01,
        "What is behind the header is not what is measured"
    );

    // Half of each, for the windows of the other programs.
    std::filesystem::create_directories(folder);
    shareAverage(averageOf(*peak), folder / "color");
    const auto average = sharedAverage(folder / "color").components();
    std::filesystem::remove_all(folder);
    require(
        near(average.red, 0.1, 0.01) && near(average.green, 0.1, 0.01) && near(average.blue, 0.1, 0.01),
        "The windows do not know the color of the wallpaper"
    );

    // Half red and half blue: it is dark, and what is between them is of both.
    std::vector<uint32_t> values(200 * 100, 0xffff0000);
    for (size_t at = 0; at < values.size(); ++at) {
        if (at % 200 < 100) {
            values[at] = 0xff0000ff;
        }
    }
    const auto soft =
        blurred(*morphglass::Image::fromSource(std::make_shared<Pixels>(200, 100, values, true)));
    require(near(soft->pixelSize().width, 96) && near(soft->pixelSize().height, 48), "It keeps its shapes");
    std::vector<uint8_t> bytes;
    soft->source()->rasterize(96, 48, {96, 48}, bytes);
    require(bytes[0] == 127 && bytes[2] == 0 && bytes[3] == 255, "It is not darker");
    const size_t middle = 4 * (24 * 96 + 48);
    require(bytes[middle] > 40 && bytes[middle] < 87 && bytes[middle + 2] > 40, "It is not blurred");
}

// One that moves, on the desktop and on the lock screen.
void livingWallpaper() {
    morphglass::testing::ComponentScene scene({1440, 900});
    const auto media = std::make_shared<morphglass::testing::Media>();
    int opened = 0;
    const auto view = WallpaperView::create(plain(16, 9, 0xffff0000), [&] {
        ++opened;
        return media;
    });
    view->setFrame({0, 0, 1440, 900});
    scene.root->view()->addSubview(view);
    scene.advance(0.5);
    require(opened == 0, "It is read before it is needed");
    view->play();
    scene.advance(20);
    require(opened == 1 && media->playing && media->muted && media->isRepeating(), "It does not go on");
    view->pause();
    scene.advance(1);
    require(!media->playing && !view->isPlaying(), "It does not stop");
    view->play();
    scene.advance(1);
    require(media->playing && opened == 1, "It does not move again");
    view->removeFromSuperview();

    const auto lock = LockView::create(
        {.wallpaper = plain(16, 9, 0xffff0000), .player = [&] { return media; }, .face = nullptr},
        [](const auto &) {}
    );
    lock->setFrame({0, 0, 1440, 900});
    scene.root->view()->addSubview(lock);
    lock->arrive([] {});
    scene.advance(20);
    require(media->playing, "It rests on the lock screen");
    lock->setDark(true);
    scene.advance(1.2);
    require(!media->playing, "It goes on with the screen off");
    lock->setDark(false);
    scene.advance(0.1);
    require(media->playing, "It does not go on with the user back");
}

// What chooses the wallpaper.
void wallpaperPicker() {
    using Key = morphglass::Key;
    Desktop desktop(1440, 900);
    desktop.picture = plain(1440, 900, 0xff204060);
    const auto say = [&](const char *word) {
        desktop.bar->hear(word);
        desktop.scene.advance(1);
    };
    const auto picker = [&]() -> WallpaperPicker & {
        require(desktop.bar->wallpapers() != nullptr, "What chooses it is not there");
        return *desktop.bar->wallpapers();
    };
    const auto name = [&] { return picker().selected() ? picker().selected()->name : "none"; };
    std::vector<Wallpaper> all;
    for (int index = 0; index < 25; ++index) {
        const std::string number = std::to_string(index);
        all.push_back({.file = number, .name = number, .small = plain(16, 9, 0xff0000ff)});
    }
    all[7].name = "Casa en la montaña";
    // They can be read before the panel has the size of the screen.
    desktop.bar->hear("wallpapers");
    desktop.foundWallpapers(all, "3");
    desktop.scene.advance(1);
    const auto card = picker().cardFrame(3);
    require(
        near(card.origin.x, 240) && near(card.size.width, 960) && near(card.size.height, 600),
        "The desktop does not draw back into its card: " + std::to_string(card.origin.x) + ", " +
            std::to_string(card.size.width)
    );
    const auto beside = picker().cardFrame(4);
    require(
        near(beside.origin.x, card.origin.x + card.size.width + 48, 1) && beside.size.width < 760,
        "The next one is not at its side: " + std::to_string(beside.origin.x)
    );
    require(desktop.loads == "3 4 2 " && near(desktop.loadedSide, 1440), "What is read is " + desktop.loads);
    say("wallpapers");
    require(!desktop.bar->wallpapers() && desktop.asked == "end", "The word does not close it");

    desktop.asked.clear();
    say("wallpapers");
    require(desktop.captures && desktop.isTall && !picker().selected(), "It does not have the keyboard");
    desktop.key(Key::Return);
    require(desktop.asked.empty(), "There is something to choose before there is anything");
    desktop.foundWallpapers(all, "3");
    desktop.scene.advance(1);
    require(name() == "3", "The one of the desktop is not selected");
    require(desktop.asked == "prepare 3", "It is not read ahead: " + desktop.asked);
    desktop.key(Key::End);
    desktop.key(Key::Right);
    require(name() == "24", "There is one after the last one");
    desktop.key(Key::Home);
    desktop.key(Key::Left);
    require(name() == "0", "There is one before the first one");
    desktop.wheel({700, 760}, {0, -48});
    require(name() == "1", "The wheel goes to " + name());
    desktop.wheel({700, 760}, {-96, 0});
    require(name() == "3", "The trackpad goes to " + name());
    desktop.wheel({700, 760}, {0, 480});
    require(name() == "0", "It goes before the first one");
    // By any of its words, without its accents.
    for (const char *letter : {"m", "o", "n", "t", "a", "n"}) {
        desktop.scene.key(Key::Unknown, 0, letter);
    }
    desktop.scene.advance(1);
    require(name() == "Casa en la montaña", "What is typed goes to " + name());

    // A press goes to the one at the side, and one on that of the middle chooses it.
    desktop.press({1400, 440});
    desktop.scene.advance(1);
    require(name() == "8" && desktop.bar->wallpapers(), "A press goes to " + name());
    desktop.press({720, 440});
    desktop.scene.advance(0.3);
    require(desktop.asked == "show 8", "A press does not choose: " + desktop.asked);
    require(picker().cardFrame(8).size.width > 1000, "It does not grow");
    desktop.scene.key(Key::Left);
    desktop.scene.key(Key::Escape);
    require(name() == "8" && picker().isIn(), "It can be changed as it grows");
    desktop.scene.advance(2);
    require(
        !desktop.bar->wallpapers() && !desktop.captures && !desktop.isTall && desktop.asked == "end",
        "It does not leave with the one that was chosen"
    );

    say("wallpapers");
    desktop.foundWallpapers({}, "");
    desktop.scene.advance(1);
    require(!picker().selected(), "There is one without any");
    desktop.press({700, 860});
    desktop.scene.advance(1);
    require(!desktop.bar->wallpapers(), "A press beside them does not close it");
    say("wallpapers");
    desktop.key(Key::Escape);
    desktop.scene.advance(1);
    require(!desktop.bar->wallpapers(), "Escape does not close it");
    // Without a picture of the screen it is there all the same.
    desktop.picture = nullptr;
    say("wallpapers");
    desktop.foundWallpapers(all, "");
    desktop.scene.advance(1);
    require(name() == "0" && near(picker().alpha(), 1), "It needs the picture of the screen");
    say("search");
    say("wallpapers");
    require(!desktop.bar->launcher() && desktop.bar->wallpapers(), "It does not take the place of the field");
}

// The pictures of files, and the icons that programs bring.
void pictures() {
    const auto folder = std::filesystem::temp_directory_path() / ("dewmorph-" + std::to_string(getpid()));
    std::filesystem::create_directories(folder / "hicolor/scalable/status");
    const auto write = [&](const char *name, const char *text) {
        std::ofstream(folder / name) << text;
        return folder / name;
    };
    const char *half = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 10 10">)"
                       R"(<rect width="10" height="5" fill="#ff0000" fill-opacity="0.5"/></svg>)";
    const auto image = loadImage(write("red.icon.svg", half));
    std::vector<uint8_t> pixels;
    require(
        image && image->pixelSize() == lightmorph::Size{72, 72} &&
            image->source()->rasterize(72, 72, {72, 72}, pixels) && pixels[0] == 0 &&
            near(pixels[2], 128, 1) && near(pixels[3], 128, 1) && pixels[4 * 72 * 71 + 3] == 0,
        "An SVG is not drawn as it is"
    );
    write("hicolor/scalable/status/waiting.svg", half);
    const bool isFound = themeIcon("red.icon", folder) && themeIcon("waiting", folder) &&
                         themeIcon(folder / "red.icon.svg") && !themeIcon("../red.icon", folder) &&
                         !themeIcon("red", folder);
    const bool isRefused = !loadImage(write("broken.svg", "<svg")) && !loadImage(write("empty.svg", "")) &&
                           !loadImage(folder) && !loadImage(folder / "none.svg");
    std::filesystem::remove_all(folder);
    require(isFound, "The icons that a program brings are not found");
    require(isRefused, "What is not a picture is read");
}

void messages() {
    require(
        plainText("<b>Tom</b> &amp; <a href=\"x>y\">J</a><br/>1 < 2 <c> &x; <") ==
            "Tom & y\">J\n1 < 2 <c> &x; <",
        "The text is wrong: " + plainText("<b>Tom</b> &amp; <a href=\"x>y\">J</a><br/>1 < 2 <c> &x; <")
    );
    require(plainText("").empty() && plainText("a\n \n") == "a", "The end of a text stays");

    const auto picture =
        [](int width, int height, int stride, bool hasAlpha, int bits, int channels, size_t count) {
            const std::vector<uint8_t> bytes(count, 128);
            g_autoptr(GVariant) value = g_variant_ref_sink(g_variant_new(
                "(iiibii@ay)",
                width,
                height,
                stride,
                hasAlpha,
                bits,
                channels,
                g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE, bytes.data(), bytes.size(), 1)
            ));
            return sentPicture(value);
        };
    // The last row may end with its pixels.
    const auto small = picture(3, 2, 16, true, 8, 4, 28);
    require(small && small->pixelSize() == lightmorph::Size{3, 2}, "A picture is not read");
    std::vector<uint8_t> pixels;
    require(
        small->source()->rasterize(3, 2, {3, 2}, pixels) && pixels[0] == 64 && pixels[3] == 128,
        "Its colors are not multiplied by their alpha"
    );
    const auto large = picture(1000, 500, 3000, false, 8, 3, 1500000);
    require(large && large->pixelSize().width <= 256 && large->pixelSize().height <= 128, "It is kept whole");
    require(
        !picture(3, 2, 16, true, 8, 4, 27) && !picture(3, 2, 8, true, 8, 4, 28) &&
            !picture(0, 2, 16, true, 8, 4, 28) && !picture(-3, 2, 16, true, 8, 4, 28) &&
            !picture(3, 2, 16, false, 8, 4, 28) && !picture(3, 2, 16, true, 16, 4, 28) &&
            !picture(1 << 30, 1 << 30, 0, true, 8, 4, 28) && !sentPicture(nullptr),
        "A picture that is not what it says is read"
    );
}

struct TestFolder {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / ("dewmorph-files-" + std::to_string(getpid()));

    TestFolder() {
        std::filesystem::remove_all(path);
        std::filesystem::create_directories(path);
    }

    ~TestFolder() {
        std::filesystem::remove_all(path);
    }

    std::string uri(const std::string &name = "") const {
        return "file://" + (name.empty() ? path : path / name).string();
    }

    void write(const std::string &name, const std::string &text) const {
        std::filesystem::create_directories((path / name).parent_path());
        std::ofstream(path / name) << text;
    }

    std::string read(const std::string &name) const {
        std::ifstream file(path / name);
        return {std::istreambuf_iterator<char>(file), {}};
    }

    bool has(const std::string &name) const {
        return std::filesystem::exists(std::filesystem::symlink_status(path / name));
    }
};

std::vector<std::string> namesOf(const std::vector<FileEntry> &entries) {
    std::vector<std::string> names;
    for (const FileEntry &entry : entries) {
        names.push_back(entry.name);
    }
    return names;
}

void fileStore() {
    using Names = std::vector<std::string>;
    const TestFolder all;
    FileTask task;
    all.write("Item 10.txt", "ten");
    all.write("item 2.txt", "2");
    all.write(".hidden", "");
    all.write("a/deep/one.txt", "one");
    all.write("b/one.txt", "other");
    std::filesystem::create_symlink(all.path / "a", all.path / "way");

    auto folder = readFolder(all.uri());
    require(
        folder.problem.empty() && folder.entries.size() == 6, "The folder is not read: " + folder.problem
    );
    require(!folder.parent.empty() && !readFolder("file:///").parent.size(), "Its parent is another");
    std::erase_if(folder.entries, [](const FileEntry &entry) { return entry.isHidden; });
    sortFiles(folder.entries, FileOrder::Name, true);
    require(
        namesOf(folder.entries) == Names{"a", "b", "item 2.txt", "Item 10.txt", "way"},
        "The names are not in order"
    );
    sortFiles(folder.entries, FileOrder::Size, false);
    require(folder.entries.front().name == "Item 10.txt", "The largest one is not the first");
    require(!readFolder(all.uri("nowhere")).problem.empty(), "A folder that is not there is not told of");

    // Nothing is ever written over.
    require(copyFiles({all.uri("a")}, all.uri("b"), false, task).problem.empty(), "A folder is not copied");
    require(all.read("b/a/deep/one.txt") == "one" && all.has("a/deep/one.txt"), "Not all of it is copied");
    all.write("b/a/deep/one.txt", "mine");
    require(
        copyFiles({all.uri("a")}, all.uri("b"), false, task).problem.empty(), "A taken name is a problem"
    );
    require(
        all.read("b/a/deep/one.txt") == "mine" && all.read("b/a 2/deep/one.txt") == "one",
        "It wrote over a folder"
    );
    all.write("one.txt", "first");
    require(copyFiles({all.uri("one.txt")}, all.uri("b"), true, task).problem.empty(), "A file is not moved");
    require(
        !all.has("one.txt") && all.read("b/one.txt") == "other" && all.read("b/one 2.txt") == "first",
        "Moving wrote over a file"
    );
    require(
        copyFiles({all.uri("item 2.txt")}, all.uri(), false, task).problem.empty() &&
            copyFiles({all.uri("item 2.txt")}, all.uri(), false, task).problem.empty() &&
            all.has("item 2 copy.txt") && all.has("item 2 copy 2.txt"),
        "It is not duplicated"
    );
    require(
        copyFiles({all.uri("item 2.txt")}, all.uri(), true, task).problem.empty() && all.has("item 2.txt"),
        "Moving it to where it is changes it"
    );
    // Not into itself, by any way.
    for (const bool isMoved : {false, true}) {
        for (const char *into : {"a", "a/deep", "way/deep"}) {
            require(
                !copyFiles({all.uri("a")}, all.uri(into), isMoved, task).problem.empty() &&
                    all.read("a/deep/one.txt") == "one" && !all.has("a/deep/a") && !all.has("a/a"),
                std::string("A folder went into itself: ") + into
            );
        }
    }
    // A shortcut is that and no more: what it leads to stays.
    require(
        copyFiles({all.uri("way")}, all.uri("b"), false, task).problem.empty() &&
            std::filesystem::is_symlink(all.path / "b/way"),
        "The shortcut is not one"
    );
    require(
        deleteFiles({all.uri("b")}, task).problem.empty() && !all.has("b") &&
            all.read("a/deep/one.txt") == "one",
        "Deleting followed a shortcut"
    );

    const FileOutcome made = makeFolder(all.uri());
    const FileOutcome next = makeFolder(all.uri());
    require(
        made.problem.empty() && all.has("untitled folder") && all.has("untitled folder 2"),
        "There is no new folder"
    );
    const FileOutcome alias = linkFiles({all.uri("a"), all.uri("a")}, all.uri());
    require(
        alias.problem.empty() && std::filesystem::is_symlink(all.path / "a alias") &&
            std::filesystem::is_symlink(all.path / "a alias 2") && all.read("a alias/deep/one.txt") == "one",
        "There is no alias"
    );
    const FileOutcome renamed = renameFile(made.change.places.front().to, "Trips & more");
    require(renamed.problem.empty() && all.has("Trips & more"), "It has not the new name");
    require(
        !renameFile(next.change.places.front().to, "Trips & more").problem.empty() &&
            all.has("untitled folder 2"),
        "It took a name"
    );

    // Back to how it was, without writing over what took the place in between.
    require(
        undoChange(renamed.change).problem.empty() && all.has("untitled folder"), "The old name is not back"
    );
    all.write("move/me.txt", "me");
    const FileOutcome moved = copyFiles({all.uri("move/me.txt")}, all.uri("a"), true, task);
    require(all.has("a/me.txt") && !all.has("move/me.txt"), "It is not moved");
    all.write("move/me.txt", "other");
    undoChange(moved.change);
    require(
        all.read("move/me.txt") == "other" && (all.has("a/me.txt") || all.has("move/me 2.txt")),
        "Undoing wrote over a file"
    );
    // One that is stopped leaves nothing half done, and is not a problem.
    FileTask stopped;
    stopped.cancel();
    const FileOutcome none = copyFiles({all.uri("a")}, all.uri("move"), false, stopped);
    require(none.problem.empty() && none.change.places.empty() && !all.has("move/a"), "It was not stopped");

    // By a part of the name, in any folder, without accents nor capitals.
    all.write("a/deep/Canción.txt", "la");
    all.write("a/.secret/cancion.txt", "no");
    const auto search = [&](const FileQuery &query) {
        std::vector<FileEntry> found;
        searchFiles(query, task, [&](std::vector<FileEntry> some) {
            std::ranges::move(some, std::back_inserter(found));
        });
        return namesOf(found);
    };
    require(
        search({.folder = all.uri(), .text = "CANCION"}) == Names{"Canción.txt"},
        "The search does not find it"
    );
    require(
        search({.folder = all.uri(), .text = "cancion", .includesHidden = true}).size() == 2,
        "It is not looked for"
    );
    // shortcut: a disk without attributes has no tags, and nothing is checked there.
    if (setTags(all.uri("a/deep/one.txt"), {"Red", "Blue"}).empty()) {
        require(
            readFolder(all.uri("a/deep")).entries.size() == 2 &&
                search({.folder = all.uri(), .tag = "Red"}) == Names{"one.txt"} &&
                search({.folder = all.uri(), .tag = "Re"}).empty(),
            "The tag does not find it"
        );
        require(
            setTags(all.uri("a/deep/one.txt"), {}).empty() &&
                search({.folder = all.uri(), .tag = "Red"}).empty(),
            "The tag is not taken away"
        );
    }
    require(readText(all.uri("a/deep/one.txt"), 2) == "on", "It does not begin so");
    all.write(
        "binary",
        std::string(
            "\x7f"
            "ELF\0\1",
            6
        )
    );
    require(readText(all.uri("binary"), 64).empty(), "What is not text is shown as text");
    const FileMeasure measure = measureFiles({all.uri("a/deep")}, task);
    require(measure.count == 2 && measure.size >= 5, "The folder is not measured");
    const FileDetails details = readDetails(all.uri("a/deep/one.txt"));
    require(
        details.problem.empty() && details.entry.size == 3 && !details.access.empty(),
        "Its details are others"
    );

    const FileClip cut{{all.uri("a"), all.uri("b%20c")}, true};
    const FileClip parsed = FileClip::parse(cut.text());
    require(parsed.uris == cut.uris && parsed.isCut, "What was cut is not known");
    require(
        FileClip::parse("# a comment\r\nfile:///a\r\n").uris == Names{"file:///a"} &&
            FileClip::parse("just words").uris.empty(),
        "A list of addresses is not read"
    );
    const auto now =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
            .count();
    require(
        dateText(now, now).starts_with("Today, ") && dateText(now - 86400, now).starts_with("Yesterday, ") &&
            dateText(0, now) == "--",
        "The dates are others"
    );
}

// An archive made by hand, as someone else could: the name of each and what it has, or where a shortcut
// leads.
struct Packed {
    std::string name;
    std::string text;
    bool isShortcut = false;
};

void pack(const std::filesystem::path &path, const std::vector<Packed> &all, const char *password = nullptr) {
    archive *made = archive_write_new();
    const bool isZip = path.extension() == ".zip";
    if (isZip) {
        archive_write_set_format_zip(made);
    } else {
        archive_write_set_format_pax_restricted(made);
        archive_write_add_filter_gzip(made);
    }
    if (password) {
        archive_write_set_options(made, "encryption=zipcrypt");
        archive_write_set_passphrase(made, password);
    }
    archive_write_open_filename(made, path.c_str());
    for (const Packed &one : all) {
        archive_entry *entry = archive_entry_new();
        archive_entry_set_pathname(entry, one.name.c_str());
        archive_entry_set_filetype(entry, one.isShortcut ? AE_IFLNK : AE_IFREG);
        archive_entry_set_perm(entry, 0644);
        if (one.isShortcut) {
            archive_entry_set_symlink(entry, one.text.c_str());
        }
        archive_entry_set_size(entry, one.isShortcut ? 0 : static_cast<la_int64_t>(one.text.size()));
        archive_write_header(made, entry);
        if (!one.isShortcut) {
            archive_write_data(made, one.text.data(), one.text.size());
        }
        archive_entry_free(entry);
    }
    require(archive_write_close(made) == ARCHIVE_OK, "The archive of the test is not made");
    archive_write_free(made);
}

void archives() {
    const TestFolder all;
    FileTask task;
    const auto count = [&](const std::string &name = "") {
        return std::distance(std::filesystem::directory_iterator(all.path / name), {});
    };
    const auto extract = [&](const std::string &name, const std::string &password = "") {
        return extractArchive(all.uri(name), password, task);
    };

    // There and back, with all that a folder may have.
    all.write("trip/Canción ñ.txt", "la la");
    all.write("trip/deep/.hidden", "h");
    std::filesystem::create_directory(all.path / "trip/empty");
    std::filesystem::create_symlink("deep/.hidden", all.path / "trip/way");
    std::filesystem::permissions(all.path / "trip/deep/.hidden", std::filesystem::perms(0755));
    require(
        compressFiles({all.uri("trip")}, task).problem.empty() && all.has("trip.zip"), "It is not compressed"
    );
    require(task.done() == 6 && task.total() >= 6, "It does not tell how far it is");
    const FileOutcome back = extract("trip.zip");
    require(
        back.problem.empty() && back.change.places.front().to == all.uri("trip%202"),
        "It wrote over the folder"
    );
    require(
        all.read("trip 2/Canción ñ.txt") == "la la" && all.has("trip 2/empty") &&
            std::filesystem::read_symlink(all.path / "trip 2/way") == "deep/.hidden" &&
            (std::filesystem::status(all.path / "trip 2/deep/.hidden").permissions() &
             std::filesystem::perms(0100)) != std::filesystem::perms::none,
        "What comes back is something else"
    );
    require(
        back.change.kind == FileChange::Kind::Make && back.change.places.size() == 1, "It cannot be undone"
    );

    // More than one go into "Archive", and come out in a folder with that name.
    all.write("one.txt", "1");
    all.write("two.txt", "2");
    const auto two = compressFiles({all.uri("one.txt"), all.uri("two.txt")}, task);
    require(two.problem.empty() && all.has("Archive.zip"), "Two of them are not compressed");
    require(
        extract("Archive.zip").problem.empty() && all.read("Archive/one.txt") == "1" && count("Archive") == 2,
        "They do not have a folder"
    );
    pack(all.path / "notes.tar.gz", {{"a.txt", "a"}, {"b/c.txt", "c"}});
    require(
        extract("notes.tar.gz").problem.empty() && all.read("notes/b/c.txt") == "c", "A tar is not extracted"
    );
    pack(all.path / "mac.zip", {{"page.txt", "p"}, {"__MACOSX/._page.txt", "x"}});
    require(
        extract("mac.zip").problem.empty() && all.read("page.txt") == "p" && !all.has("mac"),
        "It has what is of a Mac"
    );
    // As the zips of an old Windows name them.
    pack(all.path / "old.zip", {{"ni\xA4o.txt", "n"}});
    require(extract("old.zip").problem.empty() && all.read("niño.txt") == "n", "The old name is not read");

    // Nothing gets out of its folder, and what goes wrong leaves nothing.
    const auto before = count();
    pack(all.path / "up.zip", {{"fine.txt", "f"}, {"../../escaped.txt", "e"}});
    const std::string away = all.path / "trip";
    pack(all.path / "way.tar.gz", {{"in/way", away, true}, {"in/way/escaped.txt", "e"}});
    all.write("broken.zip", "PK\3\4 and nothing else");
    all.write("words.gz", "just words");
    for (const char *name : {"up.zip", "way.tar.gz", "broken.zip", "words.gz"}) {
        require(!extract(name).problem.empty(), std::string("It is extracted: ") + name);
    }
    require(
        count() == before + 4 && !all.has("trip/escaped.txt") && !all.has("escaped.txt") &&
            !std::filesystem::exists(all.path.parent_path() / "escaped.txt"),
        "Something got out, or stayed"
    );
    pack(all.path / "root.zip", {{"/etc/dewmorph-test", "r"}});
    require(
        extract("root.zip").problem.empty() && all.read("etc/dewmorph-test") == "r",
        "It is not within the folder"
    );

    pack(all.path / "secret.zip", {{"secret.txt", "psst"}}, "open");
    require(
        extract("secret.zip").needsPassword && extract("secret.zip", "wrong").needsPassword,
        "It has no password"
    );
    require(!all.has("secret.txt"), "It is seen without the password");
    require(
        extract("secret.zip", "open").problem.empty() && all.read("secret.txt") == "psst",
        "The password is not it"
    );

    FileTask stopped;
    stopped.cancel();
    const auto now = count();
    const auto none = compressFiles({all.uri("trip")}, stopped);
    const auto neither = extractArchive(all.uri("trip.zip"), "", stopped);
    require(
        none.problem.empty() && none.change.places.empty() && neither.change.places.empty() && count() == now,
        "It was not stopped"
    );
    require(isArchive("application/zip") && !isArchive("application/java-archive"), "It is another kind");
}

// A window with some files of its own.
struct FilesDesk {
    TestFolder all;
    Hands hands{{800, 580}};
    FileClip clip;
    std::string text;
    FilesLook kept;
    std::vector<std::string> watched;
    std::vector<std::string> dragged;
    std::shared_ptr<FilesController> files;
    std::shared_ptr<morphglass::ViewController> window;

    std::vector<std::string> chosen;
    bool isLeft = false;
    std::string informed;

    explicit FilesDesk(std::optional<FileRequest> request = std::nullopt) {
        all.write("folder/inside.txt", "in");
        for (const char *name : {"one.txt", "three.txt", "two.txt", ".hidden"}) {
            all.write(name, name);
        }
        files = std::make_shared<FilesController>(
            FilesActions{
                .perform =
                    [](FilesQueue, const auto &work, const auto &done) {
                        work();
                        done();
                    },
                .post = [](const auto &act) { act(); },
                .watch = [this](const auto &uris) { watched = uris; },
                .copy = [this](const FileClip &now) { clip = now; },
                .copied = [this] { return clip; },
                .copyText = [this](const std::string &now) { text = now; },
                .showDrive = [](const auto &) {},
                .ejectDrive = [](const auto &) {},
                .keep = [this](const FilesLook &look) { kept = look; },
                .openWindow = [](const auto &) {},
                .openInfo = [this](const auto &uri) { informed = uri; },
                .dragOut = [this](const auto &uris, const auto &) { dragged = uris; },
                .isCopying = [] { return false; },
                .close = [this] { isLeft = true; },
                .request = std::move(request),
                .answer = [this](const FileAnswer &answer) { chosen = answer.uris; }
            },
            FilesLook{}
        );
        window = FilesController::create(files);
        hands.scene.window->setRootViewController(window);
        hands.scene.advance(0.5);
        files->go(all.uri());
        hands.scene.advance(0.5);
    }

    void key(morphglass::Key key, uint32_t modifiers = 0, const std::string &characters = "") {
        hands.scene.key(key, modifiers, characters);
        hands.scene.advance(0.4);
    }

    void command(const char *input) {
        key(morphglass::Key::Unknown, morphglass::ControlModifier, input);
    }

    // In the middle of its icon.
    lightmorph::Point at(size_t index, double down = 36) const {
        const auto cell = files->files()->cell(index);
        return cell->convertPointToView({cell->bounds().size.width / 2, down}, hands.scene.window).value();
    }

    void send(
        morphglass::PointerPhase phase,
        lightmorph::Point point,
        morphglass::KeyModifierFlags held = morphglass::KeyModifierFlags::None
    ) {
        const bool isDown = phase != morphglass::PointerPhase::Ended;
        hands.scene.scene->sendEvent(
            morphglass::TouchesFrame{
                .timestamp = hands.scene.time,
                .contacts =
                    {{.identifier = 7,
                      .phase = phase,
                      .location = point,
                      .kind = morphglass::PointerKind::Mouse}},
                .buttonMask =
                    isDown ? morphglass::EventButtonMask::Primary : morphglass::EventButtonMask::None,
                .modifierFlags = held
            }
        );
        hands.scene.advance();
    }

    // Some steps, as a hand does it.
    void drag(lightmorph::Point from, lightmorph::Point to, bool drops = true) {
        send(morphglass::PointerPhase::Began, from);
        for (int step = 1; step <= 10; ++step) {
            const double part = step / 10.0;
            send(
                morphglass::PointerPhase::Moved,
                {from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part}
            );
        }
        if (drops) {
            send(morphglass::PointerPhase::Ended, to);
        }
        hands.scene.advance(0.8);
    }
};

void fileChooser() {
    using morphglass::Key;
    using Names = std::vector<std::string>;
    // What a program asks, and what it is answered.
    const auto parsed = [](const char *text) {
        return std::shared_ptr<GVariant>(
            g_variant_parse(G_VARIANT_TYPE_VARDICT, text, nullptr, nullptr, nullptr), g_variant_unref
        );
    };
    const auto options = parsed(
        "{'multiple': <true>, 'accept_label': <'_Up__load'>, 'current_folder': <b'/tmp'>,"
        " 'filters': <[('Texts', [(uint32 0, '*.TXT')]), ('Pictures', [(uint32 1, 'image/*')])]>,"
        " 'current_filter': <('Pictures', [(uint32 1, 'image/*')])>,"
        " 'choices': <[('sure', 'Sure?', @a(ss) [], ''), ('how', 'How', [('a', 'A'), ('b', 'B')], 'b')]>}"
    );
    const FileRequest asked = readRequest("OpenFile", "Send", options.get());
    require(
        asked.isMultiple && asked.button == "Up_load" && asked.folder == "file:///tmp" &&
            asked.filters.size() == 2 && asked.filter == 1,
        "It asks for something else"
    );
    require(asked.filters[0].has({.uri = "file:///a/b%20c.txt"}), "A name is not of its kind");
    require(!asked.filters[0].has({.uri = "file:///a.png"}), "All of them are of its kind");
    require(asked.filters[1].has({.uri = "file:///a", .type = "image/png"}), "A type is not of its kind");
    const std::shared_ptr<GVariant> answer(
        g_variant_ref_sink(writtenAnswer("OpenFile", options.get(), {{"file:///a%20b", "nowhere:///c"}, 0})),
        g_variant_unref
    );
    g_autofree char *written = g_variant_print(answer.get(), false);
    const std::string text = written;
    for (const char *part :
         {"['file:///a%20b']", "('Texts', [(uint32 0, '*.TXT')])", "[('sure', 'false'), ('how', 'b')]"}) {
        require(text.find(part) != std::string::npos, "It is answered something else: " + text);
    }
    const FileRequest saved =
        readRequest("SaveFile", "", parsed("{'current_file': <b'/tmp/a/one.txt'>}").get());
    require(saved.folder == "file:///tmp/a" && saved.name == "one.txt", "It is saved elsewhere");
    {
        const TestFolder folder;
        folder.write("one.txt", "");
        const std::shared_ptr<GVariant> several(
            g_variant_ref_sink(writtenAnswer(
                "SaveFiles", parsed("{'files': <[b'one.txt', b'../two.txt']>}").get(), {{folder.uri()}, 0}
            )),
            g_variant_unref
        );
        g_autofree char *names = g_variant_print(several.get(), false);
        const std::string all = names;
        require(
            all.find(folder.uri("one%202.txt")) != std::string::npos &&
                all.find(folder.uri("two.txt")) != std::string::npos,
            "Several are written over others: " + all
        );
    }

    // One file, with a kind of them, and through a folder.
    {
        FilesDesk desk({{.filters = {{"Texts", {"*.txt"}}, {"Ones", {"one*"}}}}});
        const auto view = desk.files->files();
        const auto &button = desk.files->chooseButton();
        desk.all.write("picture.png", "");
        desk.files->refresh();
        desk.hands.scene.advance(0.4);
        require(
            namesOf(view->entries()) == Names{"folder", "one.txt", "three.txt", "two.txt"},
            "Others are offered"
        );
        require(!button->isEnabled(), "Nothing can be chosen");
        view->select({desk.all.uri("one.txt"), desk.all.uri("two.txt")});
        require(!button->isEnabled(), "Two can be chosen");
        view->select({desk.all.uri("folder")});
        view->focus();
        desk.key(Key::Return);
        require(
            desk.chosen.empty() && desk.files->folder().uri == desk.all.uri("folder"),
            "A folder is the answer"
        );
        desk.files->files()->select({desk.all.uri("folder/inside.txt")});
        desk.hands.tap(button->view());
        require(desk.chosen == Names{desk.all.uri("folder/inside.txt")}, "It is not the answer");
        desk.key(Key::Escape);
        require(desk.isLeft, "Escape does not leave it");
    }
    // A folder: the one that is seen, or one in it.
    {
        FilesDesk desk({{.kind = FileRequest::Kind::Folder}});
        require(namesOf(desk.files->files()->entries()) == Names{"folder"}, "There are files");
        desk.hands.tap(desk.files->chooseButton()->view());
        require(desk.chosen == Names{desk.all.uri()}, "The folder is another");
        desk.files->files()->select({desk.all.uri("folder")});
        desk.hands.tap(desk.files->chooseButton()->view());
        require(desk.chosen == Names{desk.all.uri("folder")}, "The one in it is not the answer");
    }
    // Where to write one, which asks before it writes over another.
    {
        FilesDesk desk({{.kind = FileRequest::Kind::Save, .name = "new.txt"}});
        const auto dialog = [&] {
            desk.hands.scene.advance(0.6);
            const auto own = desk.files->presentedViewController();
            return std::dynamic_pointer_cast<morphglass::AlertController>(
                own ? own : desk.window->presentedViewController()
            );
        };
        const auto name = [&](const std::string &text) {
            const auto field = dialog()->textFields().front();
            field->setText(text);
            field->sendActionsForControlEvents(morphglass::ControlEvent::EditingChanged);
        };
        require(dialog() && dialog()->textFields().front()->text() == "new.txt", "The name is not asked");
        require(dialog()->textFields().front()->isFirstResponder(), "The keyboard is not in the name");
        name("");
        require(!dialog()->preferredAction()->isEnabled(), "It needs no name");
        name("new.txt");
        desk.key(Key::Return);
        require(!dialog() && desk.chosen == Names{desk.all.uri("new.txt")}, "It has another name");
        desk.chosen.clear();

        // What is selected gives its name, and is not written over without a question.
        desk.files->files()->select({desk.all.uri("one.txt")});
        desk.hands.tap(desk.files->chooseButton()->view());
        require(dialog() && dialog()->textFields().front()->text() == "one.txt", "It does not take the name");
        desk.key(Key::Return);
        require(desk.chosen.empty() && dialog() && dialog()->textFields().empty(), "It is written over");
        desk.key(Key::Escape);
        require(desk.chosen.empty() && !desk.isLeft, "Escape writes over it");
        require(dialog() && !dialog()->textFields().empty(), "The name is not asked again");
        name("a/b");
        desk.key(Key::Return);
        require(
            desk.chosen.empty() && dialog() && dialog()->textFields().empty(), "It goes to another folder"
        );
        desk.key(Key::Escape);
        require(dialog() && dialog()->textFields().front()->text() == "a/b", "What was written is lost");
        desk.key(Key::Escape);
        require(!dialog() && desk.isLeft, "Escape does not leave it");
    }
}

void filesWindow() {
    using morphglass::Key;
    using Names = std::vector<std::string>;
    FilesDesk desk;
    auto &[all, hands, clip, copiedText, kept, watched, dragged, files, window, chosen, isLeft, informed] =
        desk;
    const auto view = [&] { return files->files(); };
    const auto key = [&](Key key, uint32_t modifiers = 0, const std::string &characters = "") {
        desk.key(key, modifiers, characters);
    };
    const auto command = [&](const char *input) { desk.command(input); };
    const auto at = [&](size_t index) { return desk.at(index); };
    require(
        namesOf(view()->entries()) == Names{"folder", "one.txt", "three.txt", "two.txt"}, "The files are others"
    );
    require(view()->selected().empty(), "Something is selected at first");
    // A host asks it where the pointer is.
    require(hands.scene.scene->prefersPointerAt({500, 400}), "The pointer is a finger, and scrolls");

    // With the keyboard, though nothing was pressed yet.
    key(Key::Right);
    require(namesOf(view()->selected()) == Names{"folder"}, "The arrows do not begin at the first one");
    key(Key::Right);
    key(Key::Right, morphglass::Shift);
    require(namesOf(view()->selected()) == Names{"one.txt", "three.txt"}, "Shift does not add");
    key(Key::Left);
    require(namesOf(view()->selected()) == Names{"one.txt"}, "The arrows do not go on from the last one");
    key(Key::Unknown, 0, "t");
    key(Key::Unknown, 0, "w");
    require(namesOf(view()->selected()) == Names{"two.txt"}, "The letters do not find it");

    // With the pointer: one, all up to another, one less, and those in a box.
    const auto send = [&](morphglass::PointerPhase phase,
                          lightmorph::Point point,
                          morphglass::KeyModifierFlags held) { desk.send(phase, point, held); };
    const auto press = [&](lightmorph::Point point, morphglass::KeyModifierFlags held) {
        send(morphglass::PointerPhase::Began, point, held);
        send(morphglass::PointerPhase::Ended, point, held);
        // The next one is not the second of two.
        hands.scene.advance(0.6);
    };
    using Held = morphglass::KeyModifierFlags;
    press(at(0), Held::None);
    press(at(2), Held::Shift);
    require(
        namesOf(view()->selected()) == Names{"folder", "one.txt", "three.txt"}, "Shift does not select up to it"
    );
    press(at(1), Held::Control);
    require(namesOf(view()->selected()) == Names{"folder", "three.txt"}, "Control does not take one out");
    const auto below = lightmorph::Point{at(3).x, at(3).y + 200};
    press(below, Held::None);
    require(view()->selected().empty(), "An empty place does not let go of them");
    const lightmorph::Point corner{at(2).x - 20, at(2).y};
    send(morphglass::PointerPhase::Began, below, Held::None);
    send(morphglass::PointerPhase::Moved, {below.x, below.y - 50}, Held::None);
    send(morphglass::PointerPhase::Moved, corner, Held::None);
    send(morphglass::PointerPhase::Ended, corner, Held::None);
    require(
        namesOf(view()->selected()) == Names{"three.txt", "two.txt"}, "The box does not select what it touches"
    );

    // Two presses open it, and it comes back to where it was.
    hands.scene.tap(at(0));
    hands.scene.tap(at(0));
    hands.scene.advance(0.6);
    require(
        files->folder().title == "folder" && namesOf(view()->entries()) == Names{"inside.txt"},
        "It does not open"
    );
    command("[");
    require(
        files->folder().uri == all.uri() && namesOf(view()->selected()) == Names{"folder"},
        "It does not come back"
    );
    command("]");
    require(files->folder().title == "folder", "It does not go forward");
    key(Key::Up, morphglass::ControlModifier);
    require(files->folder().uri == all.uri(), "It does not go up");

    // The page before takes no presses until it is in its place.
    hands.scene.advance(0.4);
    // A name is typed in its place, without what the file is.
    press(at(1), Held::None);
    key(Key::Return);
    require(view()->field() && view()->field()->selectedText() == "one", "The name is not a field");
    view()->field()->insertText("first");
    key(Key::Return);
    require(
        !view()->field() && all.has("first.txt") && !all.has("one.txt"), "It has not the name that was typed"
    );
    require(namesOf(view()->selected()) == Names{"first.txt"}, "The one with a new name is not selected");
    key(Key::Return);
    view()->field()->insertText("no");
    key(Key::Escape);
    require(!view()->field() && all.has("first.txt"), "Escape does not leave the name as it was");
    // While it is typed the keys are for it.
    key(Key::Return);
    key(Key::ForwardDelete);
    require(view()->field() && all.has("first.txt"), "A key of the field was for the file");
    key(Key::Escape);

    // From one folder to another.
    command("x");
    require(clip.isCut && clip.uris == Names{all.uri("first.txt")}, "It is not cut");
    files->go(all.uri("folder"));
    hands.scene.advance(0.4);
    command("v");
    require(all.has("folder/first.txt") && !all.has("first.txt") && clip.uris.empty(), "It is not moved");
    key(Key::Unknown, morphglass::ControlModifier | morphglass::Shift, "n");
    require(all.has("folder/untitled folder") && view()->field(), "The new folder does not ask for its name");
    key(Key::Escape);
    files->goUp();
    hands.scene.advance(0.4);

    // What is deleted for good is asked for first.
    press(at(1), Held::None);
    key(Key::ForwardDelete, morphglass::Shift);
    require(all.has("three.txt"), "It is deleted without a question");
    require(window->presentedViewController() || files->presentedViewController(), "It does not ask");
    key(Key::Escape);
    hands.scene.advance(0.6);
    require(all.has("three.txt"), "Escape deletes it");

    // As a list, sorted by its titles, with what is hidden.
    command("2");
    require(kept.way == FilesWay::List && !view()->title(FileOrder::Name)->isHidden(), "It is not a list");
    hands.tap(view()->title(FileOrder::Name));
    require(
        !kept.isAscending && view()->entries().front().name == "two.txt", "The title does not turn it around"
    );
    command("h");
    require(view()->entries().size() == 4 && kept.showsHidden, "What is hidden is not seen");
    // The places: the arrows are theirs while one has the keyboard.
    const auto &places = files->places()->rows();
    const auto computer = static_cast<size_t>(
        std::ranges::find(places, std::string("Computer"), &PlaceRow::title) - places.begin()
    );
    require(computer < places.size(), "The computer is not one of the places");
    hands.tap(files->places()->row(computer));
    require(files->folder().uri == "file:///" && places[computer].isSelected, "The place does not open");
}

// Each of the ways begins at the same place: under the bar, and beside the places.
void filesSheet() {
    FilesDesk desk;
    const auto &files = desk.files;
    for (const char *way : {"1", "2", "3", "4"}) {
        desk.command(way);
        const auto sheet = morphglass::testing::all<ContentSheet>(files->view()).front();
        const auto safe = files->view()->safeAreaInsets();
        const auto place = sheet->frame();
        require(
            near(place.origin.y, 52) && safe.top >= 52 && near(place.origin.x, safe.left) &&
                files->pane(0)->isDescendantOfView(sheet) &&
                files->pane(0)->convertPointToView({}, sheet).value().y >= 0,
            std::string("The files are not in their sheet: ") + way
        );
    }
}

// The columns, the gallery, the tabs, what is found, and what is dragged.
void filesWays() {
    using morphglass::Key;
    using Names = std::vector<std::string>;
    FilesDesk desk;
    const auto &files = desk.files;
    const auto &all = desk.all;

    // A folder that is selected is the next column, and a file is seen at the end.
    desk.command("3");
    require(desk.kept.way == FilesWay::Columns && files->paneCount() == 1, "There are no columns");
    desk.key(Key::Down);
    require(
        files->paneCount() == 2 && namesOf(files->pane(1)->entries()) == Names{"inside.txt"},
        "There is no column"
    );
    require(desk.watched.size() == 2, "The next column does not know of changes");
    desk.key(Key::Right);
    require(
        files->folder().title == "folder" && namesOf(files->files()->selected()) == Names{"inside.txt"},
        "The keyboard does not go to the next column"
    );
    require(files->pane(0)->selected().size() == 1, "The path is not selected any longer");
    require(
        files->pane(0)->convertPointToView({}, files->view()).value().x <
            files->places()->bounds().size.width,
        "What is at the end is not in view"
    );
    desk.key(Key::Left);
    require(files->folder().uri == all.uri(), "The keyboard does not come back");
    desk.key(Key::Down);
    require(
        files->paneCount() == 1 && namesOf(files->files()->selected()) == Names{"one.txt"},
        "The column does not go"
    );
    desk.key(Key::Up);
    desk.key(Key::Right);
    desk.command("1");
    require(
        files->paneCount() == 1 && files->folder().title == "folder", "It is not the folder that it was at"
    );
    desk.command("[");

    // The gallery always has one that is seen.
    files->go(all.uri());
    desk.command("4");
    desk.key(Key::Right);
    require(
        files->preview()->entry().name == files->files()->selected().front().name,
        "It is not the one that is seen"
    );
    files->files()->select({all.uri("two.txt")});
    desk.hands.scene.advance(0.3);
    require(files->preview()->content().text == "two.txt", "What is in the file is not seen");
    desk.command("1");

    // The space bar, and the arrows go on while it is open.
    files->files()->select({all.uri("one.txt")});
    desk.key(Key::Space, 0, " ");
    require(
        files->quickLook() && files->quickLook()->preview()->content().text == "one.txt",
        "It is not looked at"
    );
    desk.key(Key::Right);
    require(files->quickLook()->preview()->entry().name == "three.txt", "The next one is not seen");
    desk.key(Key::Escape);
    require(!files->quickLook() && files->files()->selected().size() == 1, "Escape does only close it");
    files->files()->select({all.uri("folder")});
    desk.key(Key::Space, 0, " ");
    desk.hands.scene.advance(0.4);
    require(
        files->quickLook()->facts()->text().ends_with("item") ||
            files->quickLook()->facts()->text().ends_with("items"),
        "What is in a folder is not added up"
    );
    desk.key(Key::Escape);
    files->files()->select({all.uri("three.txt")});

    // Each tab is at its folder.
    files->openTab(all.uri("folder"));
    desk.hands.scene.advance(0.4);
    require(
        files->tabCount() == 2 && !files->tabStrip()->isHidden() && files->folder().title == "folder",
        "No tab"
    );
    desk.key(Key::Tab, morphglass::ControlModifier);
    require(files->folder().uri == all.uri(), "It is not the other tab");
    require(
        namesOf(files->files()->selected()) == Names{"three.txt"}, "What was selected in it is not any longer"
    );
    desk.hands.tap(files->tabStrip()->tab(1));
    require(files->folder().title == "folder", "A press does not choose the tab");
    desk.command("w");
    require(
        files->tabCount() == 1 && files->tabStrip()->isHidden() && files->folder().uri == all.uri(),
        "It stays"
    );

    // Of the folders in it too.
    desk.command("f");
    std::dynamic_pointer_cast<morphglass::TextField>(desk.hands.scene.window->firstResponder())
        ->insertText("inside");
    desk.hands.scene.advance(0.4);
    require(namesOf(files->files()->entries()) == Names{"inside.txt"}, "It is not found");
    desk.key(Key::Escape);
    desk.hands.scene.advance(0.4);
    require(files->files()->entries().size() == 4, "The folder is not back after a search");

    // Into a folder with the pointer, and back with the keyboard.
    desk.drag(desk.at(1), desk.at(0));
    require(all.has("folder/one.txt") && !all.has("one.txt"), "It is not dropped into the folder");
    desk.command("z");
    require(all.has("one.txt") && !all.has("folder/one.txt"), "It is not undone");
    desk.drag(desk.at(1), desk.at(2));
    require(all.has("one.txt") && !all.has("one copy.txt"), "Dropped where it was, something is done");
    desk.drag(desk.at(1), {500, -20}, false);
    require(desk.dragged == Names{all.uri("one.txt")}, "It does not leave the window");
    desk.send(morphglass::PointerPhase::Ended, {500, -20});
    desk.hands.scene.advance(0.6);

    // Where it is, to be copied, written or pressed.
    using morphglass::ControlModifier;
    using morphglass::Option;
    const auto path = [&](const char *name) { return pathText(all.uri(name)); };
    const auto &bar = files->pathBar();
    files->files()->select({});
    desk.key(Key::Unknown, ControlModifier | Option, "c");
    require(desk.text == path("") && desk.text.front() == '/', "The path of the folder is not copied");
    files->files()->select({all.uri("one.txt"), all.uri("two.txt")});
    desk.key(Key::Unknown, ControlModifier | Option, "c");
    require(desk.text == path("one.txt") + "\n" + path("two.txt"), "The paths are not copied");
    files->files()->select({all.uri("one.txt")});
    // It comes with the pointer.
    desk.hands.hover(desk.hands.scene.centerOf(bar));
    desk.hands.scene.advance(0.3);
    desk.hands.tap(bar->copyButton());
    desk.hands.scene.advance(1.5);
    require(desk.text == path("one.txt"), "The button does not copy it");
    const auto write = [&](const std::string &text) {
        desk.command("l");
        require(bar->field() && bar->field()->isFirstResponder(), "It cannot be written");
        bar->field()->insertText(text);
        desk.key(Key::Return);
        desk.hands.scene.advance(0.4);
    };
    write("folder");
    require(files->folder().uri == all.uri("folder") && !bar->field(), "It does not go to the folder");
    write(path("two.txt"));
    require(
        files->folder().uri == all.uri() && namesOf(files->files()->selected()) == Names{"two.txt"},
        "It does not go to the file"
    );
    desk.command("l");
    desk.key(Key::Escape);
    require(!bar->field() && files->folder().uri == all.uri(), "Escape does not leave it");
    files->go(all.uri("folder"));
    desk.hands.scene.advance(0.4);
    bar->setNeedsLayout();
    desk.hands.scene.advance(0.1);
    for (const auto &step : bar->steps()) {
        for (const auto &name : morphglass::testing::all<morphglass::Label>(step)) {
            const auto frame = name->frame();
            require(
                name->isHidden() || name->text().empty() ||
                    frame.origin.x + frame.size.width <= step->bounds().size.width + 0.5,
                "The names of the path lie one over another when it is laid out again"
            );
        }
    }
    desk.hands.tap(bar->steps()[bar->steps().size() - 2]);
    desk.hands.scene.advance(0.4);
    require(files->folder().uri == all.uri(), "A press does not go to the folder");
    write("nothing");
    require(
        files->presentedViewController() || desk.window->presentedViewController(),
        "It does not tell that it is not there"
    );
    desk.key(Key::Return);
    desk.hands.scene.advance(0.8);
    if (const auto told = files->presentedViewController() ? files->presentedViewController()
                                                           : desk.window->presentedViewController()) {
        told->dismiss(false);
        desk.hands.scene.advance(0.5);
    }
    require(
        pathOf("trash:///").front().title == "Trash" && pathOf("file:///").size() == 1,
        "The first one is another"
    );

    // Compressed, it is selected, and opened it comes out again. One with a password asks for it.
    files->files()->select({all.uri("one.txt")});
    const auto menuOf = [&](const std::string &title) {
        const auto menu = files->navigationItem()->trailingItemGroups().back()->items().back()->menu();
        for (const auto &part : menu->children()) {
            for (const auto &one : std::dynamic_pointer_cast<morphglass::Menu>(part)->children()) {
                if (const auto act = std::dynamic_pointer_cast<morphglass::Action>(one);
                    act && act->title() == title) {
                    return act;
                }
            }
        }
        return std::shared_ptr<morphglass::Action>();
    };
    const auto compress = menuOf("Compress “one.txt”");
    require(compress != nullptr, "It cannot be compressed");
    compress->performWithSender(nullptr);
    desk.hands.scene.advance(0.4);
    require(
        namesOf(files->files()->selected()) == Names{"one.txt.zip"} && menuOf("Extract"),
        "It is not compressed"
    );
    desk.key(Key::Down, ControlModifier);
    require(all.read("one 2.txt") == "one.txt", "Opening it does not extract it");
    pack(all.path / "locked.zip", {{"locked.txt", "l"}}, "key");
    files->refresh();
    files->files()->select({all.uri("locked.zip")});
    desk.key(Key::Down, ControlModifier);
    desk.hands.scene.advance(0.6);
    const auto password =
        std::dynamic_pointer_cast<morphglass::TextField>(desk.hands.scene.window->firstResponder());
    require(password && password->isSecureTextEntry(), "It does not ask for the password");
    password->insertText("key");
    desk.key(Key::Return);
    desk.hands.scene.advance(0.8);
    require(all.read("locked.txt") == "l", "The password does not open it");

    // Without the places what closes the window goes to the bar.
    const auto leading = [&] { return files->navigationItem()->leadingItemGroups().size(); };
    const size_t beside = leading();
    desk.key(Key::Unknown, ControlModifier | Option, "s");
    desk.hands.scene.advance(0.6);
    require(leading() == beside + 2, "The window cannot be closed without the places");
    desk.key(Key::Unknown, ControlModifier | Option, "s");
    desk.hands.scene.advance(0.6);
    require(leading() == beside, "The places do not come back");

    // What there is to know of it is in another window.
    files->files()->select({all.uri("one.txt")});
    desk.command("i");
    require(desk.informed == all.uri("one.txt"), "There is no information");
}

void fileInfo() {
    TestFolder all;
    all.write("one.txt", std::string(1234567, 'a'));
    std::string asked;
    double height = 0;
    const auto info = std::make_shared<FileInfo>(
        FileInfo::Actions{
            .setTags =
                [&](const auto &tags) {
                    for (const auto &tag : tags) {
                        asked += tag + " ";
                    }
                },
            .setProgram = [&](const auto &program) { asked = program; },
            .rename = [&](const auto &name) { asked = name; },
            .setComment = [&](const auto &comment) { asked = comment; },
            .resize = [&](double wanted) { height = wanted; },
            .close = [&] { asked = "closed"; }
        },
        FilePreview::Handlers{
            .load = [](const auto &entry, auto done) { done(FilePreview::read(entry)); },
            .look = [](const auto &, bool) { return nullptr; }
        }
    );
    Hands hands({FileInfo::width, 700});
    hands.scene.window->setRootViewController(info);
    const auto read = [&] {
        info->setDetails(readDetails(all.uri("one.txt")));
        hands.scene.advance(0.3);
    };
    read();
    const auto label = [&](const std::string &text) {
        for (const auto &each : morphglass::testing::all<morphglass::Label>(info->view())) {
            if (each->text().starts_with(text)) {
                return each;
            }
        }
        return std::shared_ptr<morphglass::Label>();
    };
    require(label("one.txt Info") && label("1,234,567 bytes (1.2 MB on disk)"), "It does not tell of it");
    require(!info->part("Open With"), "There are programs that are not known");
    info->setPrograms({{.id = "a", .name = "First"}, {.id = "b", .name = "Second"}});
    hands.scene.advance(0.3);
    const double before = height;
    require(before > 300 && info->part("Open With"), "The window is not as high as what is in it");
    hands.tap(info->part("General"));
    hands.scene.advance(0.3);
    require(height < before - 60, "A part is not folded");

    // The comment stays in the file, whatever it is written in, and the tags with it.
    const std::string comment = "Año \\x41 ▸\nnext";
    require(setComment(all.uri("one.txt"), comment).empty(), "The comment is not kept");
    require(setTags(all.uri("one.txt"), {"Red"}).empty(), "The tag is not kept");
    require(readDetails(all.uri("one.txt")).comment == comment, "The comment is another one");
    read();
    require(label("Red") != nullptr, "The tag is not seen");
    require(
        setComment(all.uri("one.txt"), "").empty() && setComment(all.uri("one.txt"), "").empty() &&
            readDetails(all.uri("one.txt")).comment.empty(),
        "The comment stays"
    );
    require(!setComment(all.uri("none"), "a").empty(), "It is written in nothing");
    hands.key(morphglass::Key::Escape);
    require(asked == "closed", "Escape does not close it");
}

} // namespace

// What is drawn on a screenshot, with each of the tools, and what is left of it in the file.
// The window that draws on a screenshot.
struct Editor : Hands {
    std::shared_ptr<const morphglass::Image> picture;
    std::shared_ptr<MarkupView> markup;
    std::string asked;
    Markup drawn;
    std::vector<Signature> signatures;
    // What it begins with, and what it keeps.
    MarkupTools tools;
    MarkupTools keptTools;
    bool hasMail = false;
    bool isEdited = false;
    Pointer pointer = Pointer::Arrow;

    explicit Editor(lightmorph::Size size = {1512, 900}, uint32_t width = 400, uint32_t height = 200)
        : Hands(size),
          picture(
              morphglass::Image::fromSource(
                  std::make_shared<Pixels>(
                      width, height, std::vector<uint32_t>(size_t{width} * height, 0xffffffff), true
                  ),
                  1
              )
          ) {}

    void open() {
        const auto leave = [this](const char *what) {
            asked = what;
            markup.reset();
        };
        const auto controller = MarkupView::makeController(
            picture,
            {.point = [this](Pointer shown) { pointer = shown; },
             .done =
                 [this, leave](Markup result) {
                     drawn = std::move(result);
                     leave("done");
                 },
             .remove = [leave] { leave("remove"); },
             .close = [leave] { leave("close"); },
             .change = [this](bool edited) { isEdited = edited; },
             .share =
                 [this](Markup result, Sharing sharing) {
                     drawn = std::move(result);
                     asked = "share " + std::to_string(static_cast<int>(sharing));
                 },
             .canMail = [this] { return hasMail; },
             .signatures = [this] { return signatures; },
             .keepSignatures = [this](const auto &kept) { signatures = kept; },
             .tools = [this] { return tools; },
             .keepTools = [this](const auto &kept) { keptTools = kept; }}
        );
        scene.window->setRootViewController(controller);
        markup = std::static_pointer_cast<MarkupView>(controller->view());
        asked.clear();
        scene.advance(0.5);
    }

    std::shared_ptr<morphglass::Button> button(const std::string &name) const {
        for (const auto &each : morphglass::testing::all<morphglass::Button>(scene.window)) {
            if (each->accessibilityLabel() == name && !each->isHidden()) {
                return each;
            }
        }
        return nullptr;
    }
};

// The compositor gives the window any size: all of it is always there, and the bar moves it.
void drawingInAnyWindow() {
    for (const lightmorph::Size size : {lightmorph::Size{1040, 700}, {690, 860}, MarkupView::smallest}) {
        const std::string when = " with " + std::to_string(std::lround(size.width));
        Editor editor(size, 1440, 900);
        editor.open();
        const auto &view = editor.markup;
        const auto canvas = view->canvas()->frame();
        require(
            canvas.origin.x >= 0 && canvas.origin.x + canvas.size.width <= size.width &&
                canvas.origin.y + canvas.size.height <= size.height && canvas.size.width > 380 &&
                near(canvas.size.width / canvas.size.height, 1.6, 0.01),
            "The picture is not whole" + when
        );
        // With something to revert and a frame to crop to, which have a button each.
        editor.scene.drag(
            {canvas.origin.x + 20, canvas.origin.y + 20}, {canvas.origin.x + 120, canvas.origin.y + 60}
        );
        editor.tap(editor.button("Crop"));
        std::vector<lightmorph::Rect> taken;
        for (const auto &each : morphglass::testing::all<morphglass::Button>(view)) {
            const auto origin = *each->convertPointToView({}, view);
            const auto extent = each->bounds().size;
            if (each->isHidden()) {
                continue;
            }
            require(
                origin.x >= 0 && origin.x + extent.width <= size.width &&
                    origin.y + extent.height <= view->canvas()->frame().origin.y,
                each->accessibilityLabel() + " is out of its place" + when
            );
            for (const auto &other : taken) {
                require(
                    origin.x >= other.origin.x + other.size.width ||
                        other.origin.x >= origin.x + extent.width ||
                        origin.y >= other.origin.y + other.size.height ||
                        other.origin.y >= origin.y + extent.height,
                    each->accessibilityLabel() + " is over another one" + when
                );
            }
            taken.push_back({origin.x, origin.y, extent.width, extent.height});
            require(
                !each->isEnabled() ||
                    !view->isGrip({origin.x + extent.width / 2, origin.y + extent.height / 2}),
                each->accessibilityLabel() + " moves the window" + when
            );
        }
        require(taken.size() == 17, "There are " + std::to_string(taken.size()) + " buttons" + when);
        require(
            view->isGrip({size.width / 2, 2}) && !view->isGrip({size.width / 2, size.height / 2}),
            "It is not moved from its bar" + when
        );
        editor.tap(editor.button("Line Style"));
        require(!view->isGrip({size.width / 2, 2}), "It moves with a menu open" + when);
    }
    const auto large = MarkupView::windowSize({1440, 900}, {1440, 860});
    require(
        large.width < 1440 && large.height < 860 && large.width > 1040, "It opens larger than the screen"
    );
    const auto little = MarkupView::windowSize({30, 20}, {1440, 860});
    require(little.width == 1040 && little.height == 400, "It opens without room for its tools");
}

// What was chosen in the bar is there in the next screenshot.
void keepingTools() {
    using Kind = Annotation::Kind;
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / ("dewmorph-tools-" + std::to_string(getpid()));
    require(keptMarkupTools(folder) == MarkupTools{}, "Something is kept from before");
    Editor desktop;
    const auto choose = [&](const char *menu, const char *choice) {
        desktop.tap(desktop.button(menu));
        desktop.tap(desktop.button(choice));
        desktop.scene.advance(0.5);
    };
    const auto draw = [&] {
        const auto origin = *desktop.markup->canvas()->convertPointToView({}, desktop.markup);
        desktop.scene.drag({origin.x + 100, origin.y + 50}, {origin.x + 200, origin.y + 150});
        desktop.scene.advance(0.2);
        return desktop.markup->marks().back();
    };
    desktop.open();
    require(desktop.button("Sketch")->isSelected(), "It does not begin with a line by hand");
    choose("Shapes", "Rectangle");
    choose("Border Color", "Blue");
    choose("Fill Color", "Green");
    choose("Line Style", "Thick");
    const auto first = draw();
    // It is not a tool to go on with.
    desktop.tap(desktop.button("Crop"));
    keep(desktop.keptTools, folder);
    desktop.tools = keptMarkupTools(folder);
    fs::remove_all(folder);
    require(desktop.tools == desktop.keptTools, "What is kept is not what was chosen");
    desktop.open();
    require(desktop.button("Shapes")->isSelected(), "The shape is forgotten");
    const auto second = draw();
    require(
        second.kind == Kind::Rectangle && second.color == first.color && second.fill == first.fill &&
            second.fill && second.size == 7,
        "The shape is drawn in another way"
    );
    desktop.tap(desktop.button("Border Color"));
    require(desktop.button("Blue")->isSelected(), "The color that was kept is none of those there are");

    MarkupTools letters{.kind = Kind::Highlight, .isUnderlined = true};
    letters.font = styled(letters.font.withSize(40), true, true);
    keep(letters, folder);
    const auto kept = keptMarkupTools(folder);
    fs::remove_all(folder);
    require(kept == letters, "The letters are forgotten");
}

void drawing() {
    using Kind = Annotation::Kind;
    using morphglass::Key;
    Editor desktop;
    const auto open = [&] { desktop.open(); };
    const auto marks = [&] { return desktop.markup->marks(); };
    const auto button = [&](const std::string &name) { return desktop.button(name); };
    // In points of the picture, which is as large as it is.
    const auto at = [&](double x, double y) {
        const auto origin = *desktop.markup->canvas()->convertPointToView({}, desktop.markup);
        return lightmorph::Point{origin.x + x, origin.y + y};
    };
    const auto drag = [&](double fromX, double fromY, double toX, double toY) {
        desktop.scene.drag(at(fromX, fromY), at(toX, toY));
        desktop.scene.advance(0.2);
    };
    const auto choose = [&](const char *menu, const char *choice) {
        desktop.tap(button(menu));
        desktop.tap(button(choice));
        desktop.scene.advance(0.5);
        require(!button(choice), std::string("The menu stays after ") + choice);
    };
    const auto type = [&](const char *text) {
        morphglass::testing::all<morphglass::TextField>(desktop.markup).front()->insertText(text);
    };

    open();
    require(near(desktop.markup->canvas()->bounds().size.width, 400), "It is not as large as it is");
    desktop.hover(at(200, 100));
    require(desktop.pointer == Pointer::Cross, "The pointer is not for drawing");
    require(!button("Revert"), "There is something to revert");
    drag(20, 20, 120, 60);
    require(
        marks().size() == 1 && marks()[0].kind == Kind::Line && marks()[0].points.size() == 2 &&
            near(marks()[0].points[1].y, 60) && button("Shape")->isSelected(),
        "A straight line by hand is not one"
    );
    desktop.tap(button("My Drawing"));
    require(
        marks().size() == 1 && marks()[0].kind == Kind::Pen && marks()[0].points.size() > 2 &&
            near(marks()[0].points.front().x, 20) && near(marks()[0].points.back().y, 60) &&
            marks()[0].size == 4 && button("My Drawing")->isSelected(),
        "What was drawn does not come back"
    );
    desktop.tap(button("Keep the Shape"));
    require(!button("Shape") && marks().size() == 1, "What asks for the shape does not go away");
    const auto red = marks()[0].color;
    // It is chosen, with handles: a drag of one makes it larger, and another line lets go of it.
    choose("Border Color", "Blue");
    require(marks().size() == 1 && marks()[0].color != red, "The chosen one does not change its color");
    drag(120, 60, 140, 80);
    require(
        marks().size() == 1 && near(boxOf(marks()[0]).size.width, 120) &&
            near(boxOf(marks()[0]).size.height, 60),
        "It does not grow from its corner"
    );
    drag(20, 150, 30, 160);
    drag(30, 150, 20, 160);
    require(marks().size() == 3, "A letter by hand is taken for a handle");
    desktop.markup->undo();
    desktop.markup->undo();

    // A shape goes from where a drag begins to where it ends, and the next one moves it.
    choose("Shapes", "Rectangle");
    desktop.hover(at(200, 100));
    require(
        marks().size() == 1 && button("Shapes")->isSelected() && desktop.pointer == Pointer::Cross,
        "A shape is there before it is drawn"
    );
    desktop.press(at(200, 100));
    require(marks().size() == 1 && button("Shapes")->isSelected(), "A press draws a shape");
    drag(280, 150, 120, 50);
    require(!button("Shapes")->isSelected(), "Another one is drawn after it");
    require(
        marks().size() == 2 && marks()[1].kind == Kind::Rectangle && !marks()[1].fill &&
            near(boxOf(marks()[1]).origin.x, 120) && near(boxOf(marks()[1]).origin.y, 50) &&
            near(boxOf(marks()[1]).size.width, 160),
        "A rectangle is not where it is drawn"
    );
    choose("Fill Color", "Green");
    choose("Line Style", "Thin");
    require(marks()[1].fill && marks()[1].size == 2 && marks()[0].size == 4, "It does not change");
    drag(200, 100, 240, 120);
    require(
        marks().size() == 2 && near(boxOf(marks()[1]).origin.x, 160) && near(boxOf(marks()[1]).origin.y, 70),
        "It does not move"
    );
    desktop.hover(at(320, 170));
    require(desktop.pointer == Pointer::Falling, "The pointer does not tell what the corner does");
    drag(320, 120, 100, 120);
    require(
        near(boxOf(marks()[1]).origin.x, 100) && near(boxOf(marks()[1]).size.width, 60) &&
            near(boxOf(marks()[1]).size.height, 100),
        "A side does not turn it over"
    );
    desktop.press(at(390, 10));
    drag(390, 10, 300, 20);
    require(marks().size() == 2, "It draws with no tool");
    choose("Shapes", "Arrow");
    drag(120, 150, 280, 50);
    require(marks()[2].kind == Kind::Arrow && !marks()[2].fill, "An arrow has something in it");
    drag(280, 50, 380, 20);
    require(
        near(marks()[2].points[1].x, 380) && near(marks()[2].points[0].x, 120), "Its end does not move alone"
    );
    // With Option it is a copy, which goes to the middle of the other one.
    choose("Shapes", "Oval");
    drag(120, 50, 280, 150);
    const auto dragCopy = [&](lightmorph::Point from, lightmorph::Point to) {
        for (const auto &[phase, point] :
             {std::pair(morphglass::PointerPhase::Began, from),
              std::pair(morphglass::PointerPhase::Moved, to),
              std::pair(morphglass::PointerPhase::Ended, to)}) {
            morphglass::PointerEvent event;
            event.phase = phase;
            event.identifier = 1;
            event.timestamp = desktop.scene.time;
            event.location = at(point.x, point.y);
            event.modifiers = morphglass::InputModifier::Option;
            morphglass::testing::sendTouch(desktop.scene.scene, event);
            desktop.scene.advance();
        }
    };
    dragCopy({200, 100}, {270, 103});
    require(
        marks().size() == 5 && marks()[4].kind == Kind::Oval && near(boxOf(marks()[3]).origin.x, 120) &&
            near(boxOf(marks()[4]).origin.x, 190) && near(boxOf(marks()[4]).origin.y, 50),
        "It is not copied, or not beside the other"
    );
    desktop.key(Key::Delete);
    desktop.press(at(200, 100));
    desktop.key(Key::Delete);
    require(marks().size() == 3, "The chosen one is not deleted");
    desktop.key(Key::Delete);
    require(marks().size() == 3, "One that is not chosen is deleted");

    // A text: with nothing it is none, a drag moves it, and a press on the chosen one writes it again.
    desktop.tap(button("Text"));
    desktop.key(Key::Escape);
    require(desktop.markup && marks().size() == 3, "There is a text with nothing");
    desktop.tap(button("Text"));
    type("Hi");
    desktop.key(Key::Delete);
    type("i");
    desktop.press(at(20, 180));
    require(marks().size() == 4 && marks()[3].text == "Hi", "A press beside it does not end the text");
    const auto corner = marks()[3].points[0];
    require(corner.x > 100 && corner.x < 200 && corner.y > 60 && corner.y < 100, "It is not in the middle");
    drag(corner.x + 4, corner.y + 4, corner.x + 44, corner.y + 24);
    require(
        marks().size() == 4 && near(marks()[3].points[0].x, corner.x + 40) &&
            near(marks()[3].points[0].y, corner.y + 20),
        "A text does not move"
    );
    desktop.press(at(corner.x + 44, corner.y + 24));
    type("!");
    desktop.key(Key::Return);
    require(desktop.markup && marks().size() == 4 && marks()[3].text.size() == 3, "It is not written again");
    desktop.markup->undo();
    require(marks()[3].text == "Hi", "It is not undone");
    desktop.markup->redo();
    require(marks()[3].text.size() == 3, "It is not done again");
    desktop.tap(button("Revert"));
    require(marks().empty() && !button("Revert"), "It does not go back to the picture");
    desktop.tap(button("Undo"));
    require(marks().size() == 4, "What was reverted is lost");

    // How letters look, in the panel for it.
    desktop.press(at(corner.x + 44, corner.y + 24));
    desktop.tap(button("Text Style"));
    desktop.scene.advance(0.5);
    require(button("Bold") && button("Underline"), "There is no panel for the letters");
    desktop.tap(button("Bold"));
    desktop.tap(button("Underline"));
    require(
        marks()[3].isUnderlined && marks()[3].font->weight() == morphglass::FontWeight::Bold,
        "The letters do not change"
    );
    desktop.press({5, 890});
    desktop.scene.advance(0.5);
    require(!button("Bold"), "The panel for the letters stays");

    // A loupe: one handle for its size, and one that goes around it for how much larger it shows.
    choose("Shapes", "Loupe");
    drag(150, 50, 250, 110);
    const auto loupe = [&] { return marks().back(); };
    require(
        loupe().kind == Kind::Loupe && loupe().zoom == 2 && near(boxOf(loupe()).size.width, 100), "No loupe"
    );
    const auto size = handlesOf(loupe())[0];
    drag(size.x, size.y, 200 + 2 * (size.x - 200), 100 + 2 * (size.y - 100));
    require(near(boxOf(loupe()).size.width, 200) && near(boxOf(loupe()).origin.x, 100), "It does not grow");
    const auto zoom = handlesOf(loupe())[1];
    require(zoom.x > 200 && zoom.y < 100, "Its zoom is not where a Mac has it");
    drag(zoom.x, zoom.y, 101, 100);
    require(loupe().zoom > 3 && loupe().zoom < 5 && near(boxOf(loupe()).size.width, 200), "It does not zoom");
    desktop.key(Key::Delete);
    require(marks().size() == 4, "The loupe is not deleted");

    // A signature: it is written once, and is there from then on.
    desktop.tap(button("Sign"));
    desktop.scene.advance(0.5);
    require(!button("Signature"), "There is a signature");
    desktop.tap(button("Create Signature"));
    desktop.scene.advance(1);
    require(button("Clear") && !button("Clear")->isEnabled(), "There is no pad to sign");
    const auto cancel = desktop.scene.centerOf(button("Cancel"));
    desktop.scene.drag({cancel.x - 200, cancel.y - 200}, {cancel.x - 50, cancel.y - 150});
    require(button("Clear")->isEnabled(), "It does not sign");
    desktop.tap(button("Clear"));
    require(!button("Clear")->isEnabled(), "It is not cleared");
    desktop.scene.drag({cancel.x - 200, cancel.y - 200}, {cancel.x - 50, cancel.y - 150});
    for (const auto &each : morphglass::testing::all<morphglass::Button>(desktop.scene.window)) {
        // That of the pad, and not that of the bar.
        if (each->superview() == button("Clear")->superview() && each != button("Clear") &&
            each != button("Cancel")) {
            desktop.tap(each);
            break;
        }
    }
    desktop.scene.advance(1);
    require(
        desktop.signatures.size() == 1 && marks().size() == 5 && marks()[4].kind == Kind::Signature &&
            near(boxOf(marks()[4]).size.width / boxOf(marks()[4]).size.height, 3, 0.2),
        "The signature is not there"
    );
    desktop.key(Key::Delete);
    desktop.tap(button("Sign"));
    desktop.scene.advance(0.5);
    desktop.tap(button("Signature"));
    desktop.scene.advance(0.5);
    require(marks().size() == 5, "The kept signature is not used");
    desktop.key(Key::Delete);
    desktop.tap(button("Sign"));
    desktop.scene.advance(0.5);
    desktop.tap(button("Delete the Signature"));
    desktop.scene.advance(1);
    require(desktop.signatures.empty() && button("Create Signature"), "The signature is not forgotten");
    desktop.press({5, 890});
    desktop.scene.advance(0.5);

    // It turns with what is drawn, and to the other side with Option.
    const auto canvasSize = [&] { return desktop.markup->canvas()->bounds().size; };
    const auto before = desktop.markup->markup();
    const auto turner = desktop.scene.centerOf(button("Rotate Left"));
    desktop.tap(button("Rotate Left"));
    require(
        desktop.markup->markup().turns == 1 && near(canvasSize().width, 200) &&
            near(canvasSize().height, 400) && near(boxOf(marks()[1]).size.width, 100) &&
            near(boxOf(marks()[1]).size.height, 60) && marks()[3].turns == 1,
        "It does not turn"
    );
    require(
        near(desktop.scene.centerOf(button("Rotate Left")).x, turner.x) &&
            near(desktop.scene.centerOf(button("Rotate Left")).y, turner.y),
        "The button goes from under the pointer"
    );
    for (const auto phase : {morphglass::PointerPhase::Began, morphglass::PointerPhase::Ended}) {
        morphglass::PointerEvent event;
        event.phase = phase;
        event.identifier = 1;
        event.timestamp = desktop.scene.time;
        event.location = turner;
        event.modifiers = morphglass::InputModifier::Option;
        morphglass::testing::sendTouch(desktop.scene.scene, event);
        desktop.scene.advance();
    }
    require(
        desktop.markup->markup().turns == 0 && near(canvasSize().width, 400) &&
            near(boxOf(marks()[1]).origin.x, boxOf(before.marks[1]).origin.x) &&
            near(marks()[3].points[0].x, before.marks[3].points[0].x),
        "It does not turn back"
    );

    // The crop has a frame, and its own button.
    desktop.tap(button("Crop"));
    require(
        button("Crop to the Frame") && !button("Crop to the Frame")->isEnabled(), "All of it can be cropped"
    );
    drag(0, 0, 40, 20);
    drag(200, 100, 190, 90);
    require(!desktop.markup->markup().crop, "It is cropped before it is asked for");
    desktop.key(Key::Escape);
    require(!button("Crop to the Frame") && !desktop.markup->markup().crop, "The frame does not go");
    desktop.tap(button("Crop"));
    // The half of a handle that is out of the picture works too.
    drag(-3, -3, 40, 20);
    drag(200, 100, 190, 90);
    desktop.tap(button("Crop to the Frame"));
    const auto crop = desktop.markup->markup().crop;
    require(
        crop && near(crop->origin.x, 30) && near(crop->origin.y, 10) && near(crop->size.width, 360) &&
            near(crop->size.height, 180) && near(canvasSize().width, 360) && !button("Crop to the Frame"),
        "It is not cropped"
    );
    const auto moved = boxOf(marks()[1]);
    desktop.press(at(moved.origin.x - 30 + 30, moved.origin.y - 10 + 50));
    desktop.key(Key::Delete);
    require(marks().size() == 3, "What is under the pointer is another one after the crop");
    desktop.markup->undo();

    // To something else, as it is by now.
    const auto share = [&](const char *name) {
        desktop.tap(button("Share"));
        desktop.scene.advance(0.7);
        for (const auto &each : morphglass::testing::all<morphglass::Control>(desktop.scene.window)) {
            if (each->accessibilityLabel() == name) {
                desktop.tap(each);
                desktop.scene.advance(0.7);
                return true;
            }
        }
        desktop.press({5, 890});
        desktop.scene.advance(0.7);
        return false;
    };
    require(share("Copy") && desktop.asked == "share 0" && desktop.drawn.crop, "It is not copied");
    require(!share("Mail"), "It offers to mail with nothing for it");
    desktop.hasMail = true;
    require(share("Mail") && desktop.asked == "share 2" && desktop.markup, "It is not mailed");
    desktop.asked.clear();

    // A key does not lose it.
    desktop.key(Key::Escape);
    require(desktop.markup && marks().size() == 4, "What is drawn is lost");
    desktop.tap(button("Done"));
    require(desktop.asked == "done" && desktop.drawn.marks.size() == 4 && !desktop.markup, "It is not kept");
    open();
    choose("Shapes", "Oval");
    desktop.key(Key::Escape);
    require(desktop.markup && !button("Shapes")->isSelected(), "Escape does not leave the shape alone");
    desktop.key(Key::Return);
    require(desktop.asked == "done" && desktop.drawn == Markup{}, "There is something on it");
    open();
    drag(20, 20, 120, 60);
    const auto leaving = desktop.markup;
    leaving->finish();
    desktop.asked.clear();
    leaving->finish();
    leaving->cancel();
    require(desktop.asked.empty(), "It is kept twice");
    open();
    drag(20, 20, 120, 60);
    require(desktop.isEdited, "The window does not know that something is drawn");
    desktop.markup->undo();
    desktop.scene.advance(0.1);
    require(!desktop.isEdited, "The window does not know that nothing is drawn");
    desktop.key(Key::Escape);
    desktop.key(Key::Escape);
    require(desktop.asked == "close" && !desktop.markup, "It does not close");
    open();
    desktop.tap(button("Delete"));
    require(desktop.asked == "remove" && !desktop.markup, "It is not deleted");

    // What a press takes.
    const Annotation oval{.kind = Kind::Oval, .points = {{0, 0}, {100, 50}}, .size = 2};
    require(isOn(oval, {50, 1}, 2) && !isOn(oval, {50, 25}, 2) && !isOn(oval, {2, 2}, 2), "An oval is wrong");
    const Annotation line{.kind = Kind::Line, .points = {{0, 0}, {100, 100}}, .size = 2};
    require(
        isOn(line, {50, 51}, 2) && !isOn(line, {50, 60}, 2) && !isOn(line, {110, 110}, 2), "A line is wrong"
    );
    const Annotation flat = stretched(oval, 4, {-100, 0});
    require(boxOf(flat).size.width > 0 && near(boxOf(flat).size.height, 50), "It ends flat");

    // The file: with twice the pixels, and cropped.
    const auto paper = morphglass::Image::fromSource(
        std::make_shared<Pixels>(80, 40, std::vector<uint32_t>(80 * 40, 0xff808080), true), 2
    );
    const morphglass::Color pure(1, 0, 0);
    const morphglass::Color yellow(1, 1, 0);
    const auto result = flatten(
        paper,
        {.marks =
             {{.kind = Kind::Rectangle,
               .points = {{30, 15}, {20, 5}},
               .color = pure,
               .fill = yellow,
               .size = 2},
              {.kind = Kind::Highlight, .points = {{5, 10}, {15, 10}}, .color = yellow, .size = 6}},
         .crop = lightmorph::Rect{5, 5, 30, 15}}
    );
    require(
        result->pixelSize().width == 60 && result->pixelSize().height == 30 && result->scale() == 2,
        "It is not cropped"
    );
    std::vector<uint8_t> bytes;
    result->source()->rasterize(60, 30, {60, 30}, bytes);
    const auto pixel = [&](size_t x, size_t y) {
        const uint8_t *from = bytes.data() + 4 * (y * 60 + x);
        return (from[2] << 16) | (from[1] << 8) | from[0];
    };
    require(pixel(40, 10) == 0xffff00, "The rectangle is not filled");
    require(pixel(30, 10) == 0xff0000, "The rectangle has no line");
    require(pixel(10, 10) == 0x808000, "The highlighter does not let what is under it through");
    require(pixel(10, 25) == 0x808080, "The rest is not as it was");

    // Turned, with a loupe over a line and a signature.
    std::vector<uint32_t> values(80 * 40, 0xffffffff);
    values[0] = 0xff0000ff;
    const auto corner1 = morphglass::Image::fromSource(std::make_shared<Pixels>(80, 40, values, true), 1);
    const auto left = turned(corner1, 1);
    left->source()->rasterize(40, 80, {40, 80}, bytes);
    require(
        left->pixelSize().width == 40 && bytes[4 * 79 * 40] == 0xff && bytes[4 * 79 * 40 + 2] == 0,
        "The picture does not turn to the left"
    );
    Pen pen;
    Signature signature{{{pen.move({0, 0}, 0), pen.move({20, 0}, 0.02), pen.move({40, 0}, 0.04)}}};
    require(signature.strokes[0][2].width < signature.strokes[0][0].width, "A fast hand is not thinner");
    const auto inked = flatten(
        corner1,
        {.marks = {
             {.kind = Kind::Line, .points = {{20, 0}, {20, 40}}, .color = pure, .size = 2},
             {.kind = Kind::Loupe, .points = {{10, 10}, {30, 30}}, .zoom = 4},
             {.kind = Kind::Signature,
              .points = {{50, 10}, {60, 30}},
              .color = pure,
              .signature = std::make_shared<const Signature>(signature),
              .turns = 1}
         }}
    );
    inked->source()->rasterize(80, 40, {80, 40}, bytes);
    const auto isRed = [&](size_t x, size_t y) {
        const uint8_t *from = bytes.data() + 4 * (y * 80 + x);
        return from[2] > 200 && from[1] < 60;
    };
    require(
        isRed(20, 5) && !isRed(17, 5) && isRed(17, 20) && isRed(22, 20), "The loupe does not show it larger"
    );
    require(isRed(55, 12) && isRed(55, 28) && !isRed(45, 20), "The signature is not along its side");

    // Only who signs can read them.
    const auto folder =
        std::filesystem::temp_directory_path() / ("dewmorph-sign-" + std::to_string(getpid()));
    keep({signature, signature}, folder);
    const auto kept = keptSignatures(folder);
    const auto permissions = std::filesystem::status(folder / "signatures").permissions();
    std::filesystem::remove_all(folder);
    require(
        kept.size() == 2 && kept[1].strokes.size() == 1 && kept[1].strokes[0].size() == 3 &&
            near(kept[1].strokes[0][1].point.x, 20) && keptSignatures(folder).empty(),
        "The signatures are not kept"
    );
    require(
        (permissions & (std::filesystem::perms::group_all | std::filesystem::perms::others_all)) ==
            std::filesystem::perms::none,
        "Others can read the signatures"
    );
}

// What a line by hand is taken for.
void sketches() {
    using Kind = Annotation::Kind;
    using lightmorph::Point;
    // Through these corners, by a hand that shakes this much.
    const auto drawn = [](const std::vector<Point> &corners, double shake) {
        Annotation stroke{.size = 4};
        for (size_t index = 1; index < corners.size(); ++index) {
            const Point from = corners[index - 1];
            const Point to = corners[index];
            const int steps = std::max(1, static_cast<int>(std::hypot(to.x - from.x, to.y - from.y) / 5));
            for (int step = 0; step <= steps; ++step) {
                const double part = static_cast<double>(step) / steps;
                const auto count = static_cast<double>(stroke.points.size());
                stroke.points.push_back(
                    {from.x + (to.x - from.x) * part + shake * std::sin(count * 1.3),
                     from.y + (to.y - from.y) * part + shake * std::cos(count * 1.7)}
                );
            }
        }
        return stroke;
    };
    const auto round = [&](double width, double height, double turns, double begin) {
        std::vector<Point> points;
        for (int step = 0; step <= 40; ++step) {
            const double angle = begin + turns * 2 * std::numbers::pi * step / 40;
            points.push_back({200 + width / 2 * std::cos(angle), 200 + height / 2 * std::sin(angle)});
        }
        return points;
    };
    const auto requireKind = [&](const std::vector<Point> &corners,
                                 std::optional<Kind> kind,
                                 const char *what) {
        for (const double shake : {0.0, 1.0, 2.0}) {
            const auto shape = recognize(drawn(corners, shake));
            require(
                shape ? shape->kind == kind : !kind,
                std::string(what) + " is " + (shape ? std::to_string(static_cast<int>(shape->kind)) : "none")
            );
        }
    };
    requireKind({{0, 0}, {200, 90}}, Kind::Line, "A line");
    requireKind({{100, 100}, {300, 104}, {298, 220}, {97, 216}, {102, 103}}, Kind::Rectangle, "A rectangle");
    requireKind(
        {{200, 100}, {300, 100}, {300, 220}, {100, 220}, {100, 100}, {215, 102}},
        Kind::Rectangle,
        "A rectangle from the middle of a side"
    );
    for (const double begin : {0.0, 0.8, 2.0, 4.0}) {
        requireKind(round(150, 160, 1, begin), Kind::Oval, "A circle");
        requireKind(round(150, 160, 1.12, begin), Kind::Oval, "A circle that goes on");
        requireKind(round(150, 160, 0.92, begin), Kind::Oval, "A circle that is not closed");
        requireKind(round(260, 110, 1, begin), Kind::Oval, "An oval");
    }
    // As in the film of a Mac: from the left, around, and back to the middle of where it began.
    requireKind(
        {{0, 0},
         {100, 0},
         {116, 10},
         {122, 40},
         {115, 75},
         {95, 102},
         {55, 105},
         {20, 85},
         {10, 50},
         {25, 20},
         {65, 7}},
        Kind::Oval,
        "One that begins out of it"
    );
    requireKind({{0, 0}, {200, 50}, {165, 20}, {200, 50}, {155, 62}}, Kind::Arrow, "An arrow");
    requireKind({{0, 0}, {200, 50}, {165, 20}, {155, 62}, {200, 50}}, Kind::Arrow, "A closed arrow");

    requireKind({{0, 0}, {60, 100}, {120, 0}, {180, 100}}, {}, "A zigzag");
    requireKind({{0, 0}, {100, 0}, {30, 150}}, {}, "A seven");
    requireKind({{100, 0}, {0, 100}, {150, 100}, {150, 101}, {90, 20}}, {}, "A triangle");
    requireKind({{0, 0}, {0, 100}, {100, 100}}, {}, "A corner");
    requireKind({{100, 0}, {200, 100}, {100, 200}, {0, 100}, {100, 0}}, {}, "A diamond");

    // Tidier than they were drawn.
    const auto square = boxOf(*recognize(drawn({{0, 0}, {100, 0}, {100, 92}, {0, 92}, {0, 0}}, 0)));
    require(near(square.size.width, 96) && near(square.size.height, 96), "A square has two sizes");
    const auto level = recognize(drawn({{0, 0}, {200, 10}}, 0))->points;
    require(near(level[0].y, 5) && near(level[1].y, 5), "A line is not level");
    require(
        !recognize({.points = {{0, 0}}}) && !recognize({.points = {{5, 5}, {5, 5}, {5, 5}}}), "A dot is one"
    );
}

void keyboard() {
    using Menu = StatusBar::Menu;
    using morphglass::Key;
    Desktop desktop(1512, 900);
    StatusBar &status = desktop.status();
    auto &focus = desktop.scene.window->focusSystem();
    status.setNetwork({.isPresent = true, .isOn = true, .networks = {{.name = "Home", .isKnown = true}}});
    status.setNotifications(
        {{.id = 1, .arrival = 1, .entry = "a", .title = "One"},
         {.id = 2, .arrival = 2, .entry = "b", .title = "Two"}}
    );
    const auto isWithin = [&](const std::shared_ptr<morphglass::View> &view) {
        auto focused = focus.focusedView();
        while (focused && focused != view) {
            focused = focused->superview();
        }
        return focused != nullptr;
    };

    // From menu to menu, and into the one that is open.
    desktop.bar->hear("menu");
    desktop.scene.advance(0.8);
    require(status.openMenu() == Menu::System && !focus.focusedView(), "The first menu does not open");
    desktop.key(Key::Down);
    require(isWithin(status.menu()->view()), "Down does not go into the menu");
    desktop.key(Key::Left);
    require(
        status.openMenu() == Menu::Clock && status.notificationCenter() != nullptr,
        "Left does not go around the end of the header"
    );

    // Tab does not go to the header, which is before the cards.
    desktop.key(Key::Tab);
    const auto focusedLabel = [&] {
        const auto view = focus.focusedView();
        return view ? view->accessibilityLabel() : std::string();
    };
    require(
        focusedLabel().starts_with("One"), "Tab does not go to the first notification: " + focusedLabel()
    );
    desktop.asked.clear();
    desktop.key(Key::Delete);
    require(
        desktop.asked == "remove 1" && focusedLabel().starts_with("Two"),
        "Delete does not clear it and go on: " + desktop.asked
    );
    desktop.key(Key::Escape);
    require(!status.openMenu(), "Escape does not close them");

    // The controls have uses for the arrows once one is reached.
    desktop.bar->hear("controls");
    desktop.scene.advance(0.8);
    desktop.key(Key::Tab);
    const auto first = focus.focusedView();
    desktop.key(Key::Down);
    require(
        first && status.openMenu() == Menu::ControlCenter && focus.focusedView() != first &&
            isWithin(status.controls()->view()),
        "The arrows do not go through the controls"
    );
    desktop.key(Key::Escape);

    desktop.bar->hear("screenshot");
    desktop.scene.advance(0.8);
    desktop.key(Key::Tab);
    require(isWithin(desktop.bar->capture()), "Tab does not go to the bar of the screenshots");
}

// A menu that comes without the picture for its glass is not followed by others that have it, with the first
// one in it.
void latePicture() {
    using Menu = StatusBar::Menu;
    Desktop desktop(1512, 900);
    desktop.tap(desktop.status().icon(Menu::System));
    desktop.status().open(Menu::Clock);
    desktop.scene.advance(0.8);
    require(desktop.pictured.size() == 1, "It is asked for again while there is a menu");
    desktop.status().open({});
    desktop.scene.advance(0.8);
    desktop.status().open(Menu::Clock);
    require(desktop.pictured.size() == 2, "The next time has no picture of its own");
}

void write(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

// As the kernel tells of a program, in ticks and in pages.
void writeProcess(
    const std::filesystem::path &root,
    int id,
    int parent,
    const std::string &name,
    int ticks,
    int pages,
    const std::string &command = {},
    const std::string &environment = {}
) {
    const auto folder = root / "proc" / std::to_string(id);
    write(
        folder / "stat",
        std::to_string(id) + " (" + name + ") S " + std::to_string(parent) + " 1 1 0 -1 0 0 0 0 0 " +
            std::to_string(ticks) + " 0 0 0 20 0 1 0 " + std::to_string(id * 10) + " 0 0"
    );
    write(folder / "statm", "9000 " + std::to_string(pages + 5) + " 5 0 0 0 0");
    write(folder / "status", "Name:\tx\nUid:\t" + std::to_string(parent == 2 ? 0 : getuid()) + "\t0\t0\t0\n");
    write(folder / "cmdline", command);
    write(folder / "environ", environment);
}

void usage() {
    namespace fs = std::filesystem;
    using namespace std::string_literals;
    const fs::path root = fs::temp_directory_path() / ("dewmorph-usage-" + std::to_string(getpid()));
    const auto computer = [&](int busy, int idle, int sectors, int received) {
        const auto line = [&](const char *name, int work) {
            return std::string(name) + " " + std::to_string(work) + " 0 0 " + std::to_string(idle) +
                   " 0 0 0 0 0 0\n";
        };
        write(root / "proc/stat", line("cpu", busy) + line("cpu0", busy) + "intr 1\n");
        write(
            root / "proc/diskstats",
            " 259 0 disk0 1 0 " + std::to_string(sectors) + " 0 1 0 0 0 0 0 0\n 259 1 disk0p1 1 0 " +
                std::to_string(sectors) + " 0 1 0 0 0 0 0 0\n"
        );
        write(
            root / "proc/net/dev",
            "Inter-| Receive\n face |bytes\n  lo: 999999 0 0 0 0 0 0 0 999999 0\n wlan0: " +
                std::to_string(received) + " 0 0 0 0 0 0 0 " + std::to_string(received / 2) + " 0\n"
        );
    };
    fs::create_directories(root / "sys/block/disk0/device");
    fs::create_directories(root / "sys/class/net/wlan0/device");
    write(
        root / "proc/meminfo",
        "MemTotal: 1000 kB\nMemFree: 100 kB\nMemAvailable: 400 kB\nSwapTotal: 50 kB\nSwapFree: 20 kB\n"
    );
    write(root / "sys/block/zram0/mm_stat", "4000 1000 1500 0 0 0 0 0 0\n");
    write(root / "proc/uptime", "93600.5 1.0\n");
    write(root / "proc/loadavg", "1.52 3.84 3.85 1/1211 108965\n");
    write(root / "proc/cpuinfo", "model name\t: AMD Ryzen 9 270 w/ Radeon 780M Graphics\n");
    computer(100, 900, 0, 0);
    const auto programs = [&](int ticks) {
        writeProcess(root, 2, 0, "kthreadd", 0, 0);
        writeProcess(root, 7, 2, "kworker/0:1", 0, 0);
        writeProcess(root, 50, 1, "term) (inal", ticks, 100, "terminal\0"s);
        writeProcess(root, 51, 50, "a-very-long-nam", 0, 10, "/usr/bin/a-very-long-name\0--type=page\0"s);
        writeProcess(
            root, 60, 1, "chat", 0, 30, "chat\0"s, "A=1\0GIO_LAUNCHED_DESKTOP_FILE=/x/org.chat.App.desktop\0"s
        );
        writeProcess(root, 70, 1, "daemon", 0, 1, "daemon\0"s);
    };
    programs(0);
    ActivityReader reader(root);
    const ComputerUse first = reader.read(10);
    computer(150, 950, 200, 4000);
    programs(25);
    const ComputerUse now = reader.read(12);
    fs::remove_all(root);
    require(
        first.processor == 0 && first.disk.inEach == 0 && first.network.inEach == 0,
        "It tells of what was before it looked"
    );
    require(
        near(now.processor, 0.5) && now.system == 0 && now.cores == 1 && now.memory == 600 * 1024 &&
            now.memoryTotal == 1000 * 1024 && now.swap == 30 * 1024,
        "The processor or the memory are others"
    );
    // The part of the disk is in it, and what goes to itself is not of the network.
    require(
        near(now.disk.inEach, 51200) && now.disk.in == 102400 && near(now.diskTimes.inEach, 0) &&
            near(now.network.inEach, 2000) && near(now.network.outEach, 1000) && now.network.in == 4000,
        "The disk or the network are others"
    );
    const auto program = [&](int id) {
        const auto found = std::ranges::find(now.processes, id, &ProcessUse::id);
        require(found != now.processes.end(), "A program is missing");
        return *found;
    };
    require(
        program(50).name == "term) (inal" && near(program(50).processor, 0.25) &&
            program(50).memory == 100 * static_cast<uint64_t>(sysconf(_SC_PAGESIZE)) && program(50).isOwn &&
            program(51).name == "a-very-long-name (page)" && program(60).entry == "org.chat.App" &&
            !program(7).isOwn,
        "A program is another"
    );

    const auto factOf = [&](const std::string &title) {
        const auto facts = resourceUse(Resource::Processor, now).others;
        const auto found = std::ranges::find(facts, title, &ResourceUse::Fact::title);
        return found == facts.end() ? std::string("missing") : found->value;
    };
    require(
        factOf("Threads") == "1,211" && factOf("Processes") == std::to_string(now.processes.size()),
        "The numbers of the processor are others"
    );
    require(
        now.compressed == 1500 && now.memoryCached == 300 * 1024, "The memory is shared out in another way"
    );
    // Plugged in for the last twenty minutes, and the one without a state is of when it started.
    PowerUse power{.charge = 0.9, .isPluggedIn = true};
    constexpr int64_t moment = 1000000;
    readHistory(
        power,
        {{moment - 600, 85, 1},
         {moment - 900, 0, 0},
         {moment - 1200, 80, 1},
         {moment - 21600, 50, 2},
         {moment - 50000, 70, 1}},
        moment
    );
    require(
        power.since == 1200 && power.history.size() == 4 && near(power.history.front().first, 0.5) &&
            power.history.front().second == 0.5 && power.history.back() == std::pair(1.0, 0.9),
        "The battery was something else"
    );
    ComputerUse charged;
    charged.power = power;
    charged.processes = {{.processor = 0.5, .graphics = 0.5}};
    const ResourceUse energy = resourceUse(Resource::Energy, charged);
    require(
        energy.levels == std::vector{2.0} && energy.facts.size() == 2 &&
            energy.facts.front().value == "90%" && energy.facts.back().title == "Time on AC" &&
            energy.facts.back().value == "0:20" && resourceUse(Resource::Energy, {}).facts.empty(),
        "The energy is another"
    );

    // Its window has another name than its entry in the first one, and the second has none open.
    const auto groups = groupProcesses(now.processes, {{50, "Terminal"}});
    const auto rows = [&](const ActivitySort &sort,
                          const std::set<std::string> &open,
                          const std::string &text) {
        std::vector<std::string> titles;
        for (const ActivityRow &row : activityRows(groups, sort, open, text, {{"org.chat.App", "Chat"}})) {
            titles.push_back(row.title);
        }
        return titles;
    };
    using Titles = std::vector<std::string>;
    require(
        rows({}, {}, "") == Titles{"Terminal", "Chat", "Background", "System"} &&
            rows({ActivityColumn::Name, true}, {}, "") ==
                Titles{"Chat", "Terminal", "Background", "System"} &&
            rows({ActivityColumn::Memory}, {"application Terminal"}, "") ==
                Titles{"Terminal", "term) (inal", "a-very-long-name (page)", "Chat", "Background", "System"},
        "The rows are in another order"
    );
    require(
        rows({}, {}, "LONG") == Titles{"Terminal", "a-very-long-name (page)"} &&
            rows({}, {}, "cha") == Titles{"Chat"} && rows({}, {}, "nothing").empty(),
        "It finds something else"
    );
    // Each by itself, where the one that began an application has its name.
    const auto programsOf = [&](const ActivitySort &sort, bool isOfUser, const std::string &text) {
        std::vector<std::string> titles;
        for (const ActivityRow &row : programRows(groups, sort, isOfUser, text, {{"org.chat.App", "Chat"}})) {
            titles.push_back(row.title);
        }
        return titles;
    };
    require(
        programsOf({}, true, "") ==
                Titles{"Terminal", "a-very-long-name (page)", "Chat", "daemon", "kthreadd"} &&
            programsOf({ActivityColumn::Id}, false, "k") == Titles{"kworker/0:1", "kthreadd"} &&
            programsOf({}, true, "term)") == Titles{"Terminal"},
        "The programs are others"
    );
    const ActivityRow used{.isProgram = true, .use = {.id = 12, .processor = 1.5, .processorTime = 3723.5}};
    require(
        percentText(0) == "0.00%" && percentText(0.123) == "12.30%" && sizeText(0) == "0 bytes" &&
            sizeText(1536 * 1024) == "1.5 MB" && sizeText(1023.0 * 1024 * 1024) == "1.00 GB" &&
            columnText(used, ActivityColumn::Processor) == "150.0" &&
            columnText(used, ActivityColumn::ProcessorTime) == "1:02:03.50" &&
            columnText(used, ActivityColumn::Id) == "12",
        "The numbers are written in another way"
    );

    // What goes through a connection of this program with itself.
    const int listener = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    const int one = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t length = sizeof(address);
    auto *place = reinterpret_cast<sockaddr *>(&address);
    require(
        bind(listener, place, length) == 0 && listen(listener, 1) == 0 &&
            getsockname(listener, place, &length) == 0 && connect(one, place, length) == 0,
        "There is no connection"
    );
    const int other = accept(listener, nullptr, nullptr);
    std::vector<char> bytes(5000, 'a');
    require(send(one, bytes.data(), bytes.size(), 0) == 5000, "It cannot send");
    require(recv(other, bytes.data(), bytes.size(), MSG_WAITALL) == 5000, "It does not come");
    struct stat ofOne{};
    struct stat ofOther{};
    fstat(one, &ofOne);
    fstat(other, &ofOther);
    const auto connections = readConnections(true);
    // The kernel counts the greeting too.
    require(
        connections.contains(ofOne.st_ino) && connections.contains(ofOther.st_ino) &&
            connections.at(ofOther.st_ino).received == 5000 && connections.at(ofOne.st_ino).sent >= 5000 &&
            connections.at(ofOne.st_ino).sent <= 5001 && !readConnections().contains(ofOne.st_ino),
        "What goes through a connection is another thing"
    );
    for (const int each : {listener, one, other}) {
        close(each);
    }
    std::string report =
        "Adding local address\n\nRefreshing:\n/usr/bin/a/12/1000\t9\t9\n\nRefreshing:\n"
        "/usr/bin/a --b=/c/12/1000\t0.5\t1.5\nunknown TCP/0/0\t3\t3\nno\n\nRefreshing:\n/x/7";
    std::map<int, Flow> sums;
    PacketWatcher::take(report, sums);
    require(
        sums == std::map<int, Flow>{{12, {.received = 1536, .sent = 512}}} && report == "\nRefreshing:\n/x/7",
        "The report is read in another way"
    );

    // One of these tests, which waits to be ended.
    const pid_t child = fork();
    if (child == 0) {
        pause();
        _exit(0);
    }
    ActivityReader own;
    const auto all = own.read(0).processes;
    const auto found = std::ranges::find(all, child, &ProcessUse::id);
    require(found != all.end() && found->parent == getpid(), "It does not see a program of its own");
    const auto facts = describeProcess(child, std::time(nullptr));
    const auto fact = [&](const std::string &title) {
        const auto one = std::ranges::find(facts, title, &std::pair<std::string, std::string>::first);
        return one == facts.end() ? "" : one->second;
    };
    require(
        fact("Process ID") == std::to_string(child) && fact("Started").starts_with("Today, ") &&
            fact("Started By").ends_with("(" + std::to_string(getpid()) + ")") &&
            fact("File").ends_with("DewmorphTests") && !fact("Command").empty(),
        "What is known of a program is something else"
    );
    require(endProcess(child, found->start + 1, true).empty(), "Another one is a problem");
    require(waitpid(child, nullptr, WNOHANG) == 0, "It ends another that has the number now");
    require(endProcess(child, found->start, false).empty(), "It cannot be ended");
    int status = 0;
    waitpid(child, &status, 0);
    require(WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM, "It is ended in another way");
}

void usageDetails() {
    const ComputerUse use{
        .processor = 0.5,
        .system = 0.2,
        .memory = 6U << 20,
        .memoryTotal = 10U << 20,
        .disk = {.in = 3U << 20, .outEach = 2048},
        .diskTimes = {.in = 1234567, .inEach = 5}
    };
    const auto isLevel = [&](Resource resource, std::vector<double> levels) {
        return resourceUse(resource, use).levels == levels;
    };
    require(
        isLevel(Resource::Processor, {0.5, 0.2}) && isLevel(Resource::Memory, {0.6}) &&
            isLevel(Resource::Disk, {5, 0}),
        "The charts are of something else"
    );
    const ResourceUse disk = resourceUse(Resource::Disk, use);
    require(
        disk.facts.front().value == "1,234,567" && disk.others.front().value == "3.0 MB" &&
            disk.others.back().value == "2 KB" &&
            resourceUse(Resource::Processor, use).facts[1].value == "30.00%",
        "The numbers of the disk or the processor are others"
    );
}

void usageWindow() {
    using morphglass::Key;
    Hands hands({900, 640});
    std::vector<std::pair<std::string, bool>> ended;
    std::vector<std::string> looks;
    std::vector<Pointer> pointers;
    const auto activity = std::make_shared<ActivityController>(ActivityActions{
        .quit = [&](const ActivityRow &row, bool isForced) { ended.emplace_back(row.title, isForced); },
        .findLook = [&](const std::string &application) { looks.push_back(application); },
        .describe = [](int id, const auto &done) { done({{"Process ID", std::to_string(id)}}); },
        .close = [] {},
        .point = [&](Pointer pointer) { pointers.push_back(pointer); }
    });
    hands.scene.window->setRootViewController(ActivityController::create(activity));
    const auto show = [&](double one, double other) {
        ComputerUse use{.processor = one + other, .cores = 2, .memory = 1 << 30, .memoryTotal = 1U << 31};
        use.processes = {
            {.id = 5, .start = 1, .name = "one", .isOwn = true, .processor = one, .memory = 100},
            {.id = 6, .parent = 5, .start = 1, .name = "help", .isOwn = true, .memory = 100},
            {.id = 8, .start = 1, .name = "other", .isOwn = true, .processor = other, .memory = 9000},
            {.id = 9, .start = 1, .name = "root", .memory = 1}
        };
        activity->show(use, {{5, "One"}, {8, "Other"}});
        hands.scene.advance(0.6);
    };
    hands.scene.advance(0.5);
    show(0.5, 0.1);
    const auto titles = [&] {
        std::vector<std::string> all;
        for (const ActivityRow &row : activity->table()->rows()) {
            all.push_back(row.title);
        }
        return all;
    };
    using Titles = std::vector<std::string>;
    require(titles() == Titles{"One", "Other", "help"}, "Those of the user are others");
    activity->choose(ActivityChoice::All);
    require(titles() == Titles{"One", "Other", "help", "root"}, "They are not all there");
    activity->choose(ActivityChoice::Applications);
    hands.scene.advance(0.6);
    require(titles() == Titles{"One", "Other", "System"}, "The applications are others");
    require(looks == std::vector<std::string>{"One", "Other"}, "Their icons are not asked for once");
    const auto press = [&](size_t resource) {
        const auto frame = activity->tabs()->segmentFrames()[resource];
        const auto origin = *activity->tabs()->convertPointToView({}, hands.scene.window);
        hands.scene.tap(
            {origin.x + frame.origin.x + frame.size.width / 2, origin.y + frame.size.height / 2}
        );
        hands.scene.advance(0.6);
    };
    require(activity->panel()->use().title == "CPU LOAD", "It does not begin with the processor");
    const auto cell = [&](size_t row) {
        return activity->table()->list()->cellForRowAtIndexPath(morphglass::IndexPath::forItem(row, 0));
    };

    // The one that is selected is so where it goes.
    hands.tap(cell(0));
    require(
        activity->table()->selected() && activity->table()->selected()->title == "One", "It is not selected"
    );
    show(0.1, 0.5);
    require(titles() == Titles{"Other", "One", "System"}, "The order stays");
    require(
        activity->table()->selected()->title == "One" && cell(1)->isSelected() && !cell(0)->isSelected(),
        "Another one is selected"
    );
    const auto focused = hands.scene.window->focusSystem().focusedView();
    require(focused && focused->isDescendantOfView(cell(1)), "The keyboard stays where the row was");
    hands.key(Key::Delete);
    const auto alert = std::dynamic_pointer_cast<morphglass::AlertController>(
        hands.scene.window->rootViewController()->presentedViewController()
            ? hands.scene.window->rootViewController()->presentedViewController()
            : activity->presentedViewController()
    );
    require(alert && ended.empty() && alert->title() == "Quit “One”?", "It does not ask before");
    show(0.5, 0.1);
    hands.key(Key::Return);
    require(ended == decltype(ended){{"One", false}}, "Another one is ended");

    // With the keyboard it opens, and closes.
    hands.tap(cell(0));
    hands.key(Key::Right);
    require(titles() == Titles{"One", "one", "help", "Other", "System"}, "It does not open");
    hands.key(Key::Left);
    require(titles() == Titles{"One", "Other", "System"}, "It does not close");
    hands.key(Key::Down);
    require(activity->table()->selected()->title == "Other", "The arrows do not select");
    hands.key(Key::Up);
    hands.key(Key::Up);
    require(activity->table()->selected()->title == "One", "The arrows go too far");

    // Each resource has its columns, its numbers and its order, which its title turns around.
    press(1);
    require(
        titles() == Titles{"Other", "One", "System"} && activity->panel()->use().title == "MEMORY USED" &&
            !activity->table()->title(ActivityColumn::Sent),
        "The resource does not sort"
    );
    hands.tap(activity->table()->title(ActivityColumn::Memory));
    require(titles() == Titles{"One", "Other", "System"}, "It does not turn around");
    hands.tap(activity->table()->title(ActivityColumn::Name));
    require(
        titles() == Titles{"One", "Other", "System"} && activity->panel()->use().title == "MEMORY USED",
        "The title does not sort"
    );

    // What is between two columns moves with the pointer, or an arrow, and stays once its resource is back.
    const auto table = activity->table();
    const auto widthOf = [&](ActivityColumn column) {
        hands.scene.advance(0.1);
        return table->title(column)->frame().size.width;
    };
    const auto send = [&](morphglass::PointerPhase phase, lightmorph::Point point) {
        morphglass::PointerEvent event;
        event.identifier = 1;
        event.kind = morphglass::PointerKind::Mouse;
        event.location = point;
        event.phase = phase;
        event.buttons = phase == morphglass::PointerPhase::Ended ? 0 : 1;
        event.timestamp = hands.scene.time;
        morphglass::testing::sendTouch(hands.scene.scene, event);
        hands.scene.advance(0.05);
    };
    const auto dragStart = [&](ActivityColumn column, double distance) {
        const auto divider = table->divider(column);
        const auto from = *divider->convertPointToView({4, 10}, hands.scene.window);
        hands.hover(from);
        require(pointers.back() == Pointer::LeftRight, "The pointer does not tell that it can be dragged");
        send(morphglass::PointerPhase::Began, from);
        send(morphglass::PointerPhase::Moved, {from.x + distance / 2, from.y});
        send(morphglass::PointerPhase::Moved, {from.x + distance, from.y});
        require(pointers.back() == Pointer::LeftRight, "The pointer is another one while it drags");
        send(morphglass::PointerPhase::Ended, {from.x + distance, from.y});
        hands.hover({from.x, from.y + 200});
        require(pointers.back() == Pointer::Arrow, "The pointer stays as it was");
    };
    const double name = widthOf(ActivityColumn::Name);
    const double memory = widthOf(ActivityColumn::Memory);
    const double threads = widthOf(ActivityColumn::Threads);
    require(!table->divider(ActivityColumn::Name), "There is something before the first column");
    dragStart(ActivityColumn::Memory, -60);
    require(
        widthOf(ActivityColumn::Name) == name - 60 && widthOf(ActivityColumn::Memory) == memory + 60,
        "A column does not get wider"
    );
    dragStart(ActivityColumn::Threads, 10);
    require(
        widthOf(ActivityColumn::Memory) == memory + 70 && widthOf(ActivityColumn::Threads) == threads - 10 &&
            widthOf(ActivityColumn::Name) == name - 60,
        "Two columns do not share what there is for both"
    );
    dragStart(ActivityColumn::Threads, 500);
    require(widthOf(ActivityColumn::Threads) == 44, "A column goes away");
    dragStart(ActivityColumn::Memory, -2000);
    require(widthOf(ActivityColumn::Name) == 120, "The names go away");
    require(titles() == Titles{"One", "Other", "System"}, "It sorts as it is dragged");
    hands.scene.window->focusSystem().focus(table->divider(ActivityColumn::Memory));
    hands.key(Key::Right);
    require(widthOf(ActivityColumn::Name) == 128, "An arrow does not move it");
    press(4);
    press(1);
    require(widthOf(ActivityColumn::Name) == 128, "What was given is forgotten");
    press(4);
    require(
        activity->panel()->use().title == "PACKETS" && activity->table()->title(ActivityColumn::Sent),
        "The network is not there"
    );
    press(0);
    show(0.3, 0.1);

    // What there is to know of one, which Escape closes and nothing else goes through.
    hands.tap(cell(0));
    hands.key(Key::Return);
    const auto window = hands.scene.window->rootViewController();
    require(
        activity->presentedViewController() || window->presentedViewController(), "There is no information"
    );
    ended.clear();
    hands.key(Key::Delete);
    hands.key(Key::Escape);
    hands.scene.advance(0.8);
    require(
        !activity->presentedViewController() && !window->presentedViewController(), "Escape does not close it"
    );

    // What is of the system is not to be ended.
    ended.clear();
    hands.tap(cell(2));
    hands.key(Key::Delete);
    require(!activity->presentedViewController() && ended.empty(), "The system can be ended");
}

// BlueZ turns it on by itself as the computer starts, and as the radio comes back.
void bluetoothMemory() {
    using std::chrono::seconds;
    const BluetoothMemory::Time start{};
    BluetoothMemory memory(true);
    require(!memory.mustTurnOff(true, false, start), "What is off is turned off");
    require(memory.mustTurnOff(true, true, start + seconds(1)), "It is left on after the computer starts");
    require(!memory.mustTurnOff(true, false, start + seconds(2)) && memory.isOff(), "It is forgotten");
    require(
        !memory.mustTurnOff(false, false, start + seconds(100)) && memory.isOff(), "It is on without a radio"
    );
    require(memory.mustTurnOff(true, true, start + seconds(101)), "It is left on after a sleep");
    // The user turns it on at once, and off with another program later.
    memory.choose(true);
    require(
        !memory.mustTurnOff(true, true, start + seconds(102)) && !memory.isOff(), "It cannot be turned on"
    );
    require(
        !memory.mustTurnOff(true, false, start + seconds(200)) && memory.isOff(), "The other is not heard"
    );
    BluetoothMemory fresh(false);
    require(!fresh.mustTurnOff(true, true, start) && !fresh.isOff(), "It is turned off at first");
}

// What is installed, to remove it, and what can be, with what the programs of the system write.
void packages() {
    using morphglass::Key;
    const auto owners = readOwners(
        "/usr/share/applications/a b.desktop is owned by one-more 1.2-3\n/x is owned by two 1:4-1\n"
    );
    require(
        owners.size() == 2 && owners.at("/usr/share/applications/a b.desktop") == "one-more" &&
            owners.at("/x") == "two",
        "It does not know whose a file is"
    );
    const auto read = readPackages(
        "Name            : one\nVersion         : 1.2-3\nDescription     : Does : things\n"
        "Depends On      : a  b\n                  c : d\nInstalled Size  : 2.00 MiB\n\n"
        "Name            : two\nInstalled Size  : 512.00 B\n"
    );
    require(
        read.size() == 2 && read.at("one").version == "1.2-3" && read.at("one").summary == "Does : things" &&
            read.at("one").size == 2097152 && read.at("two").size == 512,
        "A package is not read"
    );
    require(
        bytesOf("46.0\u00a0MB") == 46000000 && bytesOf("1.5 GiB") == 1610612736 && bytesOf("") == 0 &&
            bytesOf("None") == 0,
        "A size is another one"
    );
    const PackageChange removing = readChange("one", "library 500\none 1500\n", "");
    require(
        removing.size == 2000 && removing.others == std::vector<std::string>{"library"} &&
            removing.neededBy.empty() && removing.problem.empty(),
        "It does not tell what goes with it"
    );
    const PackageChange needed = readChange(
        "kitty",
        "",
        "error: failed to prepare transaction (could not satisfy dependencies)\n"
        ":: removing kitty breaks dependency 'kitty' required by desktop\n"
        ":: removing kitty breaks dependency 'kitty-terminfo' required by desktop\n"
    );
    require(needed.neededBy == std::vector<std::string>{"desktop"}, "It does not tell who needs it");
    // As `systemd-escape` does.
    require(
        escapedForUnit("install:notepad++-x.y") == "install:notepad\\x2b\\x2b\\x2dx\\x2ey",
        "The name of the unit is another one: " + escapedForUnit("install:notepad++-x.y")
    );

    const std::string list = R"x(<?xml version="1.0"?><components version="1.0" origin="extra">
<component type="desktop-application"><id>gimp.desktop</id><name>GIMP</name><name xml:lang="es">Editor</name>
<summary>Pictures</summary><summary xml:lang="fr">Images</summary><summary xml:lang="es">Fotos &amp; dibujos</summary>
<developer><name>Nobody</name></developer><pkgname>gimp</pkgname>
<icon type="cached" width="48" height="48">a.png</icon><icon type="cached" width="64" height="64">b.png</icon>
<icon type="cached" width="128" height="128">c.png</icon><icon type="stock">gimp</icon>
<keywords><keyword>paint</keyword></keywords></component>
<component type="font"><id>x</id><name>Font</name><pkgname>font</pkgname></component>
<component type="desktop-application"><id>none</id><name>Without a Package</name></component></components>)x";
    std::vector<Package> all;
    {
        CatalogReader reader({"es_AR", "es"}, all);
        // It comes in parts, which end anywhere.
        for (size_t at = 0; at < list.size(); at += 7) {
            require(reader.read(std::string_view(list).substr(at, 7)), "The list is not read");
        }
        require(!reader.read("</other>"), "It reads anything");
    }
    require(all.size() == 1, "Not only the applications are there");
    require(
        all[0].name == "gimp" && all[0].application.name == "Editor" && all[0].summary == "Fotos & dibujos" &&
            all[0].icon.ends_with("/icons/extra/64x64/b.png"),
        "An application is another one: " + all[0].application.name + ", " + all[0].summary + ", " +
            all[0].icon
    );
    require(
        findApplications({all[0].application}, "paint", std::nullopt).size() == 1 &&
            findApplications({all[0].application}, "gim", std::nullopt).size() == 1,
        "It is not found"
    );

    Hands hands({740, 625});
    std::shared_ptr<SettingsController> controller;
    std::string asked;
    controller = std::make_shared<SettingsController>(
        SettingsActions{
            .readPackages = [&] { asked += "read "; },
            .findPackages = [&](const auto &text) { asked += "find:" + text + " "; },
            .askPackage = [&](const auto &package) { asked += "ask:" + package.name + " "; },
            .changePackage =
                [&](const auto &package) {
                    asked += (package.isInstalled ? "remove:" : "install:") + package.name + " ";
                },
            .openApplication = [&](const auto &id) { asked += "open:" + id + " "; }
        },
        [] {}
    );
    hands.scene.window->setRootViewController(SettingsController::create(controller));
    hands.scene.advance(1);
    const auto label = [&](const std::string &text) {
        const auto labels = morphglass::testing::all<morphglass::Label>(controller->page()->view());
        // A row that is gone stays hidden, for the next one.
        const auto found = std::ranges::find_if(labels, [&](const auto &each) {
            bool isSeen = each->text() == text;
            for (morphglass::View *view = each.get(); view && isSeen; view = view->superview().get()) {
                isSeen = !view->isHidden() && view->alpha() > 0;
            }
            return isSeen;
        });
        return found == labels.end() ? nullptr : *found;
    };
    const auto press = [&](const std::string &text) {
        require(label(text) != nullptr, "There is no " + text);
        hands.tap(label(text));
        hands.scene.advance(1);
    };
    const auto change = [&](const auto &edit) {
        controller->change([&](SettingsState &state) { edit(state.packages); });
        hands.scene.advance(1);
    };
    controller->open(Pane::Applications);
    hands.scene.advance(1);
    Package one{
        .name = "one",
        .application = {.id = "one.desktop", .name = "One"},
        .others = {"One More"},
        .version = "1.2",
        .size = 2000000,
        .isInstalled = true
    };
    change([&](PackagesState &state) {
        state.isRead = true;
        state.installed = {one, {.name = "two", .application = {.name = "Two"}, .isInstalled = true}};
    });
    morphglass::testing::all<morphglass::SearchTextField>(controller->page()->view())
        .front()
        ->insertText("On");
    require(asked == "read find:On ", "It does not look for them: " + asked);
    change([&](PackagesState &state) {
        state.wanted = "On";
        state.found = {{.name = "onion", .application = {.name = "Onion"}, .summary = "Layers"}};
    });
    require(label("One") && !label("Two") && label("Onion"), "It shows others than what is looked for");
    press("One");
    require(asked.ends_with("ask:one ") && label("Uninstall"), "It has no page");
    const auto middle = [&](const std::string &text) {
        return label(text)->convertPointToView({}, controller->page()->view())->y;
    };
    require(near(middle("Open"), middle("Uninstall")), "Its buttons are not on one line");
    press("Uninstall");
    require(controller->page()->title() == "One", "It is removed before it is known what goes with it");
    change([](PackagesState &state) {
        state.asked = "one";
        state.change = PackageChange{.size = 3000000, .others = {"library"}};
    });
    press("Uninstall");
    require(controller->page()->title() == "Uninstall “One”?", "It does not ask first");
    press("Uninstall");
    require(asked.ends_with(" remove:one "), "It is not removed: " + asked);
    change([](PackagesState &state) { state.changing = "one"; });
    require(label("Uninstalling…") && !label("Uninstall"), "It does not tell that it goes");
    change([](PackagesState &state) {
        state.changing.clear();
        state.installed.erase(state.installed.begin());
    });
    require(controller->page()->title() == "Applications", "The page of one that is gone stays");
    press("Onion");
    change([](PackagesState &state) {
        state.asked = "onion";
        state.change = PackageChange{.isInstalling = true, .size = 1};
    });
    press("Install");
    require(asked.ends_with("ask:onion install:onion "), "It is not installed: " + asked);
    change([](PackagesState &state) { state.change->neededBy = {"desktop"}; });
    require(!label("Install") && label("Needed by desktop"), "One that is needed can be removed");
}

std::shared_ptr<const morphglass::Image> desktopPicture() {
    return morphglass::Image::fromSource(
        std::make_shared<Pixels>(2, 2, std::vector<uint32_t>(4, 0xff123456), true)
    );
}

void emptyDesktop() {
    Hands hands({1440, 900});
    const auto nothing = [](const auto &...) {};
    const auto controller = std::make_shared<DesktopController>(
        DesktopActions{
            .makeFolder = nothing,
            .showInfo = nothing,
            .openFolder = nothing,
            .ask = nothing,
            .keep = nothing,
            .capture = nothing,
            .picture = [] { return nullptr; }
        },
        std::vector<morphglass::WidgetPlacement>{},
        true
    );
    hands.scene.window->setRootViewController(controller);
    hands.scene.advance(1);
    const auto &board = *controller->board();
    std::vector<DesktopController::WallpaperLoaded> requests;
    const auto load = [&](auto complete) { requests.push_back(std::move(complete)); };
    controller->setWallpaperLoader(load);
    require(requests.empty(), "An empty desktop reads the wallpaper");
    controller->widgetBoardWillShowMenu(*controller->board());
    require(requests.size() == 1, "The menu does not ask for its wallpaper");
    controller->widgetBoardWillEndMenu(*controller->board());
    hands.scene.advance(1);
    requests[0](desktopPicture(), false);
    require(!hands.scene.window->backdropGroupName(), "A closed menu puts the wallpaper back");
    controller->widgetBoardWantsGallery(*controller->board());
    require(requests.size() == 2, "Editing the empty desktop needs the wallpaper");
    controller->setWallpaperLoader(load);
    require(requests.size() == 3, "A change of wallpaper is lost");
    requests[1](desktopPicture(), false);
    require(!hands.scene.window->backdropGroupName(), "An earlier wallpaper arrived late");
    auto image = desktopPicture();
    const std::weak_ptr<const morphglass::Image> kept = image;
    requests[2](std::move(image), false);
    require(!kept.expired() && hands.scene.window->backdropGroupName(), "The gallery lacks its wallpaper");
    controller->board()->addWidget("clock", morphglass::WidgetFamily::Small);
    controller->board()->dismissGallery();
    hands.scene.advance(2);
    require(board.placements().size() == 1 && !kept.expired(), "The widget lost its wallpaper");
    const auto id = board.placements().front().identifier;
    controller->board()->removeWidget(id);
    hands.scene.advance(2);
    require(kept.expired() && !hands.scene.window->backdropGroupName(), "The last widget left its wallpaper");
}

// The compositor gives less than what is asked for: the screen but its header.
void desktopWidgets() {
    emptyDesktop();
    const auto folder = std::filesystem::temp_directory_path() / ("dewmorph-desktop-" + std::to_string(getpid()));
    const std::vector<Charge> charges{{"laptopcomputer", "This Computer", 0.5, true}, {"mouse", "Mi ratón 2", 0.25}};
    const auto told = chargesOf(lineOf(charges));
    require(
        told.size() == 2 && told[0].isCharging && near(told[0].level, 0.5) && told[1].name == "Mi ratón 2" &&
            !told[1].isCharging && chargesOf("").empty() && chargesOf("nothing of ours").empty(),
        "The batteries are not told to the desktop"
    );
    using morphglass::WidgetFamily;
    const std::vector<morphglass::WidgetPlacement> some{
        {"1", "clock", WidgetFamily::Small, {24, 62}}, {"2", "calendar", WidgetFamily::Large, {3000, 2000}}
    };
    keepDesktopWidgets(some, "eDP-1", folder);
    require(
        keptDesktopWidgets("eDP-1", folder) == some && keptDesktopWidgets("DP-2", folder).empty(),
        "The widgets of the desktop are not kept"
    );
    std::filesystem::remove_all(folder);

    Hands hands({1440, 900});
    bool isOver = false;
    int pictures = 0;
    std::vector<morphglass::WidgetPlacement> saved;
    std::vector<std::string> asked;
    const auto nothing = [] {};
    const auto controller = std::make_shared<DesktopController>(
        DesktopActions{
            .makeFolder = nothing,
            .showInfo = nothing,
            .openFolder = nothing,
            .ask = [&](const auto &word) { asked.push_back(word); },
            .keep = [&](const auto &now) { saved = now; },
            .capture = [&](bool on) { isOver = on; },
            .picture =
                [&] {
                    ++pictures;
                    return nullptr;
                }
        },
        some,
        true
    );
    hands.scene.window->setRootViewController(controller);
    controller->setTaken({.top = 38, .bottom = 80});
    hands.scene.advance(1);
    const auto &board = controller->board();
    const auto size = morphglass::sizeOfWidget(WidgetFamily::Large);
    require(
        near(board->placements()[1].origin.x, 1440 - size.width) &&
            near(board->placements()[1].origin.y, 900 - size.height),
        "One of a larger screen is out of reach"
    );
    const auto isMenuOpen = [&] {
        return std::ranges::any_of(
            morphglass::testing::all<morphglass::View>(hands.scene.window),
            [](const auto &each) { return each->layer()->name() == "ContextMenuContent"; }
        );
    };
    for (const lightmorph::Point point : {lightmorph::Point{700, 400}, lightmorph::Point{60, 100}}) {
        hands.askAt(point);
        hands.scene.advance(1);
        require(isMenuOpen() && isOver, "The desktop or a widget does not open its menu over the windows");
        hands.press({1000, 120});
        hands.scene.advance(1);
        require(!isMenuOpen() && !isOver, "The desktop stays over the windows");
    }
    require(pictures == 2, "The windows are not kept in view behind the menu");
    controller->widgetBoardWantsGallery(*board);
    hands.scene.advance(1);
    require(board->showsGallery() && isOver, "The gallery does not open over the windows");
    hands.press({720, 860});
    hands.scene.advance(1);
    require(board->showsGallery(), "A press of the gallery ends it");
    require(board->addWidget("batteries", WidgetFamily::Small).has_value(), "There is no room for one");
    board->removeWidget("1");
    require(saved.size() == 2, "What changes is not kept");
    hands.press({700, 120});
    hands.scene.advance(2);
    require(!board->showsGallery() && !isOver, "A press of the desktop does not end the gallery");
    const auto chooseFromTheEnd = [&](int ups) {
        hands.askAt({700, 400});
        hands.scene.advance(1);
        for (int up = 0; up < ups; ++up) {
            hands.key(morphglass::Key::Up);
        }
        hands.key(morphglass::Key::Return);
        hands.scene.advance(1);
    };
    chooseFromTheEnd(1);
    chooseFromTheEnd(3);
    require(
        asked == std::vector<std::string>{"dock", "screenshot"} && !isOver,
        "The menu does not ask for the settings or for a screenshot"
    );
    chooseFromTheEnd(4);
    require(board->showsGallery(), "The menu does not open the gallery");
    hands.key(morphglass::Key::Escape);
    hands.scene.advance(2);
    require(!board->showsGallery() && !isOver, "Escape does not end the gallery");
}

void dockMenu() {
    DockSettings settings;
    const int usual = DockController::restingDepth(settings);
    require(usual < DockController::depth && usual > 2 * settings.size, "No room for the Dock to bounce");
    settings.isMagnified = true;
    require(DockController::restingDepth(settings) == DockController::depth, "The magnified Dock is clipped");
    settings.isMagnified = false;
    settings.edge = morphglass::DockEdge::Left;
    require(DockController::restingDepth(settings) == DockController::depth, "Side labels lose their room");
    Hands hands({1440, 900});
    hands.scene.window->setFrame({0, 0, 1440, double(usual)});
    bool isTall = false;
    lightmorph::Rect seen{};
    const auto nothing = [](const auto &...) {};
    const auto controller = std::make_shared<DockController>(
        DockActions{
            .findDownloads = nothing,
            .keep = nothing,
            .grow = [&](bool on) { isTall = on; },
            .capture = nothing,
            .take = nothing,
            .reserve = nothing,
            .picture =
                [&](lightmorph::Rect part) {
                    seen = part;
                    return nullptr;
                },
            .place = nothing
        },
        DockSettings{.applications = std::vector<std::string>{"one.desktop"}},
        lightmorph::Size{1440, 900}
    );
    hands.scene.window->setRootViewController(controller);
    controller->setApplications({{.id = "one.desktop", .name = "One"}});
    auto image = desktopPicture();
    const std::weak_ptr<const morphglass::Image> previous = image;
    controller->setWallpaper(image);
    image.reset();
    controller->setWallpaper(nullptr);
    hands.scene.advance(1);
    require(previous.expired(), "The Dock keeps the wallpaper it stopped showing");
    const auto menu = [&]() -> std::shared_ptr<morphglass::View> {
        for (const auto &each : morphglass::testing::all<morphglass::View>(hands.scene.window)) {
            if (each->layer()->name() == "ContextMenuContent") {
                return each;
            }
        }
        return nullptr;
    };
    controller->setWallpaper(
        morphglass::Image::fromSource(
            std::make_shared<Pixels>(8, 8, std::vector<uint32_t>(64, 0xff0000ff), true), 1
        )
    );
    hands.scene.advance(0.1);
    const double top = 900 - usual + controller->dock()->glassFrame().origin.y;
    controller->dock()->showMenu("one.desktop");
    require(
        seen.size.width == 1440 && near(seen.origin.y, 0) && near(seen.size.height, top, 1),
        "Its menu does not have what is behind it"
    );
    hands.scene.window->setFrame({0, 0, 1440, 900});
    hands.scene.advance(0.1);
    require(isTall && !menu(), "Its menu opens before the compositor answers");
    controller->setGiven({1440, 862});
    hands.scene.window->setFrame({0, 0, 1440, 862});
    hands.scene.advance(1);
    require(menu() != nullptr, "Its menu does not open");
    const auto corner = menu()->convertPointToView({0, menu()->bounds().size.height}, hands.scene.window);
    const double end = corner.value().y;
    const double glass = controller->dock()->glassFrame().origin.y;
    require(end < glass && end > glass - 30, "Its menu is not over the Dock: " + std::to_string(end));
}

void dock() {
    DockContent content{
        .applications =
            {{.id = "io.github.niiihuel.Dewmorph.Files.desktop", .name = "Files"},
             {.id = "firefox.desktop", .name = "Firefox"},
             {.id = "code.desktop", .name = "Code", .windowClass = "Code - OSS"},
             {.id = "kitty.desktop", .name = "Kitty"}},
        .kept = {"firefox.desktop", "gone.desktop", "code.desktop"},
        .windows = {
            {.id = "1", .application = "Code - OSS", .title = "main.cpp"},
            {.id = "2", .application = "kitty", .title = "~", .isMinimized = true},
            {.id = "3", .application = "steam_app_7", .title = "A game"},
            {.id = "4"}
        }
    };
    const auto shown = [&] {
        std::string all;
        for (const auto &item : dockItems(content, [](const std::string &) { return nullptr; })) {
            all += item.identifier + (item.isRunning ? "* " : " ");
        }
        return all;
    };
    require(
        shown() ==
            "io.github.niiihuel.Dewmorph.Files.desktop launcher firefox.desktop code.desktop* "
            "separator.open kitty.desktop* program:steam_app_7* separator.last window:2 downloads trash ",
        "The Dock has others: " + shown()
    );
    require(
        keptIn(dockItems(content, [](const std::string &) { return nullptr; })) ==
            std::vector<std::string>{"firefox.desktop", "code.desktop"},
        "It keeps what is only open"
    );
    content.windows.clear();
    require(
        shown().find("separator.open") == std::string::npos, "There is a separator with nothing after it"
    );
    require(
        requestForDock(
            "eDP-1",
            morphglass::DockEdge::Left,
            {{.application = "a\"b", .frame = {1, 2.25, 64, 64}}, {.window = "7"}, {}}
        ) == R"({"Dock":{"output":"eDP-1","edge":"Left","icons":[)"
             R"({"app_id":"a\"b","x":1.0,"y":2.2,"width":64.0,"height":64.0},)"
             R"({"window_id":7,"x":0.0,"y":0.0,"width":0.0,"height":0.0},)"
             R"({"x":0.0,"y":0.0,"width":0.0,"height":0.0}]}})",
        "niri is told something else"
    );
}

void settings() {
    namespace fs = std::filesystem;
    using morphglass::Key;
    // What is kept, and only what changed: the shell writes there too.
    const fs::path folder = fs::temp_directory_path() / ("dewmorph-settings-" + std::to_string(getpid()));
    const ShellSettings before = keptShellSettings(folder);
    ShellSettings now = before;
    now.idleMinutes = 10;
    now.silent = {"Mail", "Another, with a comma"};
    now.isBluetoothOff = true;
    now.isAutomatic = true;
    now.isWelcomed = true;
    now.language = "es";
    now.wantedPackages = "firefox:zed";
    now.dock = {
        .isShown = false,
        .applications = std::vector<std::string>{"b.desktop", "a.desktop"},
        .size = 48,
        .magnifiedSize = 96,
        .isMagnified = true,
        .hides = true,
        .edge = morphglass::DockEdge::Right
    };
    now.spaceUnderHeader = 0;
    now.spaceBesideDock = 32;
    now.glassTint = 0;
    now.usesLaunchpad = true;
    now.lockWallpaper = "/a b/ñ.jpg";
    now.listsApplications = true;
    now.nightShiftStrength = 80;
    now.isNightShiftScheduled = true;
    now.nightShiftStart = 0;
    now.nightShiftEnd = 23 * 60 + 59;
    keep("NightShift", 1, folder);
    keep(now, before, folder);
    const ShellSettings after = keptShellSettings(folder);
    fs::remove_all(folder);
    require(before.dock == DockSettings{} && after.dock == now.dock, "The Dock is not kept");
    require(
        after.spaceUnderHeader == 0 && after.spaceBesideDock == 32 && after.nightShiftStrength == 80 &&
            after.isNightShiftScheduled && after.nightShiftStart == 0 && after.nightShiftEnd == 23 * 60 + 59 &&
            before.spaceUnderHeader == 6 && before.nightShiftStrength == 50 && after.glassTint == 0 &&
            after.usesLaunchpad && after.lockWallpaper == now.lockWallpaper && after.listsApplications && !before.usesLaunchpad &&
            before.glassTint == 50,
        "The space of the windows or the hours of the night are not kept"
    );
    require(before.idleMinutes == ShellSettings::usualIdleMinutes, "The screen does not go off at first");
    require(
        after.isAutomatic && after.isWelcomed && after.language == "es" &&
            after.wantedPackages == now.wantedPackages && !before.isWelcomed &&
            before.wantedPackages.empty() && after.idleMinutes == 10 && after.silent == now.silent &&
            after.isNightShift && after.isBluetoothOff && !before.isBluetoothOff,
        "The settings are not kept"
    );

    const auto niri = findShortcuts(
        "Mod+Space repeat=false { spawn \"gapplication\" \"action\" \"io.github.niiihuel.Dewmorph\" "
        "\"search\"; }\n"
        "// Mod+X { spawn \"gapplication\" \"action\" \"io.github.niiihuel.Dewmorph\" \"lock\"; }\n"
        "Mod+T { spawn \"kitty\"; }\n"
    );
    require(
        niri.size() == 1 && niri.contains("search") && niri.at("search") == "Super + Space",
        "The keys of niri are others"
    );
    const auto hyprland = findShortcuts("hl.bind(\"SUPER + SPACE\", hl.dsp.global(\"dewmorph:search\"))\n");
    require(
        hyprland.contains("search") && hyprland.at("search") == "Super + Space",
        "The keys of Hyprland are others"
    );
    // Other keys go where the old ones were, and the rest of the file stays as the user has it.
    const std::string spawned = R"({ spawn "gapplication" "action" "io.github.niiihuel.Dewmorph" ")";
    const std::string ofNiri = "binds {\n    // mine\n    Mod+T     { spawn \"kitty\"; }\n    Mod+Space " +
                               spawned + "search\"; }\n    Ctrl+Mod+A   " + spawned + "lock\"; }\n}\n";
    const std::string ofHyprland = "hl.bind(\"SUPER + SPACE\", hl.dsp.event(\"dewmorph:search\")) -- mine\n";
    require(
        withShortcut(ofNiri, "search", "Super + Shift + K") ==
                "binds {\n    // mine\n    Mod+T     { spawn \"kitty\"; }\n    Mod+Shift+K " + spawned +
                    "search\"; }\n    Ctrl+Mod+A   " + spawned + "lock\"; }\n}\n" &&
            withShortcut(ofNiri, "lock", "F9") ==
                "binds {\n    // mine\n    Mod+T     { spawn \"kitty\"; }\n    Mod+Space " + spawned +
                    "search\"; }\n    F9           " + spawned + "lock\"; }\n}\n" &&
            withShortcut(ofNiri, "lock", "") ==
                "binds {\n    // mine\n    Mod+T     { spawn \"kitty\"; }\n    Mod+Space " + spawned +
                    "search\"; }\n}\n" &&
            !withShortcut(ofNiri, "menu", "F9"),
        "The keys of niri are not changed as they are written"
    );
    require(
        withShortcut(ofHyprland, "search", "Super + Shift + K") ==
            "hl.bind(\"SUPER + SHIFT + K\", hl.dsp.event(\"dewmorph:search\")) -- mine\n",
        "The keys of Hyprland are not changed"
    );
    require(
        findShortcuts(withNewShortcut(ofNiri, "menu", "Ctrl + F2", true)).at("menu") == "Ctrl + F2" &&
            withNewShortcut(ofNiri, "menu", "Ctrl + F2", true)
                .ends_with("Ctrl+F2 " + spawned + "menu\"; }\n}\n") &&
            withNewShortcut("", "menu", "F2", true) == "binds {\n    F2 " + spawned + "menu\"; }\n}\n" &&
            withNewShortcut("binds {\n    Mod+Q { quit; }\n}\n", "menu", "F2", true) ==
                "binds {\n    F2 " + spawned + "menu\"; }\n    Mod+Q { quit; }\n}\n" &&
            findShortcuts(withNewShortcut(ofHyprland, "menu", "Ctrl + F2", false)).size() == 2,
        "New keys are not written"
    );
    require(
        lineWithKeys(ofNiri, "Super + T") == 3 && lineWithKeys(ofNiri, "Super + Ctrl + A") == 5 &&
            lineWithKeys(ofNiri, "Super + X") == 0 && lineWithKeys(ofHyprland, "Super + Space") == 1,
        "It does not know which keys are in use"
    );
    require(
        shortcutKeys('k', SDL_KMOD_LGUI | SDL_KMOD_RSHIFT) == "Super + Shift + K" &&
            shortcutKeys(',', SDL_KMOD_LCTRL | SDL_KMOD_CAPS) == "Ctrl + Comma" &&
            shortcutKeys(0xf1, SDL_KMOD_LALT) == "Alt + Ntilde" &&
            shortcutKeys(SDLK_PRINTSCREEN, SDL_KMOD_NONE) == "Print" &&
            shortcutKeys(SDLK_F13, SDL_KMOD_NONE) == "F13",
        "The keys have other names"
    );
    require(
        shortcutKeys('k', SDL_KMOD_LSHIFT).empty() && shortcutKeys(SDLK_RETURN, SDL_KMOD_NONE).empty() &&
            shortcutKeys(SDLK_UNKNOWN, SDL_KMOD_LGUI).empty(),
        "A letter cannot be written any more"
    );

    Hands hands({740, 625});
    std::string said;
    ShellSettings shell;
    std::shared_ptr<SettingsController> controller;
    controller = std::make_shared<SettingsController>(
        SettingsActions{
            .status = {.scan = [] {}},
            .changeAppearance =
                [&](const auto &edit) {
                    controller->change([&](SettingsState &state) { edit(state.appearance); });
                },
            .changeShell = [&](
                               const auto &edit
                           ) { controller->change([&](SettingsState &state) { edit(state.shell); }); },
            .say = [&](const std::string &word) { said = word; },
            .typeShortcut = [&](
                                const std::string &word
                            ) { controller->change([&](SettingsState &state) { state.typed = word; }); },
            .changeKeyboard =
                [&](const auto &edit) {
                    controller->change([&](SettingsState &state) { edit(*state.keyboard); });
                },
        },
        [&] { said = "closed"; }
    );
    hands.scene.window->setRootViewController(SettingsController::create(controller));
    hands.scene.advance(0.8);
    const auto titleOf = [&] { return controller->page()->title(); };
    require(
        controller->openPane() == Pane::General && !controller->list()->row(Pane::WiFi), "It opens elsewhere"
    );

    // One that is asked for before it is known is gone to once it is, unless the user went elsewhere.
    controller->open(Pane::WiFi);
    require(controller->openPane() == Pane::General, "It opens what is not there");
    controller->open(Pane::General);
    controller->change([](SettingsState &state) { state.network = {.isPresent = true, .isOn = true}; });
    hands.scene.advance(0.8);
    require(controller->openPane() == Pane::General, "It leaves where the user went");
    controller->open(Pane::Battery);
    controller->change([](SettingsState &state) { state.battery.isPresent = true; });
    hands.scene.advance(0.8);
    require(controller->openPane() == Pane::Battery, "It does not go to what was asked for");
    controller->goBack();
    controller->change([](SettingsState &state) { state.battery.isPresent = false; });
    hands.scene.advance(0.8);
    require(controller->list()->row(Pane::WiFi) != nullptr, "What is there now is not in the list");
    hands.tap(controller->list()->row(Pane::WiFi));
    hands.scene.advance(1);
    require(controller->openPane() == Pane::WiFi, "A row of the list does not open");

    // As in a browser: back, forward, and another one takes the place of those after.
    controller->goBack();
    require(controller->openPane() == Pane::General, "It does not go back");
    controller->goBack();
    require(controller->openPane() == Pane::General && said.empty(), "It goes back from the first one");
    controller->goForward();
    require(controller->openPane() == Pane::WiFi, "It does not go forward");
    hands.key(Key::Escape);
    require(controller->openPane() == Pane::General, "Escape does not go back");
    controller->open(Pane::Bar);
    controller->goForward();
    require(
        controller->openPane() == Pane::Bar && titleOf() == "Menu Bar", "What was left is still after it"
    );

    // One that goes away while it is open leaves another one.
    controller->open(Pane::WiFi);
    controller->change([](SettingsState &state) { state.network = {}; });
    hands.scene.advance(1);
    require(!controller->list()->row(Pane::WiFi), "What is gone is in the list");

    // What is written in the field is looked for in all of them, and Escape only empties it first.
    controller->open(Pane::General);
    controller->list()->field()->becomeFirstResponder();
    hands.scene.advance(0.2);
    controller->list()->field()->insertText("seconds");
    hands.scene.advance(0.5);
    const auto &found = controller->list()->rows();
    const auto hit = std::ranges::find_if(found, &PaneList::Row::isHit);
    require(
        hit != found.end() && hit->pane == Pane::Bar && found.size() < allPanes().size(),
        "The field finds nothing"
    );
    hands.key(Key::Escape);
    require(
        controller->list()->field()->text().empty() && controller->openPane() == Pane::General &&
            std::ranges::none_of(controller->list()->rows(), &PaneList::Row::isHit),
        "Escape does not end the search"
    );

    // The lock screen has the wallpaper of the desktop, or keeps the one of when it was told not to.
    SettingsState wallpapersState;
    const auto lockRow = [&] {
        SettingsActions actions;
        actions.changeShell = [&](const auto &change) { change(wallpapersState.shell); };
        return paneSections(Pane::Wallpaper, wallpapersState, actions).front().rows.front();
    };
    require(lockRow().title != tr("Show on the lock screen"), "There is no wallpaper to keep");
    wallpapersState.appearance.wallpaper = "/all/Mist.jpg";
    require(lockRow().isOn && lockRow().detail.empty(), "The lock screen has another at first");
    lockRow().action();
    wallpapersState.appearance.wallpaper = "/all/Lake.jpg";
    require(
        !lockRow().isOn && wallpapersState.shell.lockWallpaper == "/all/Mist.jpg" &&
            lockRow().detail.ends_with("Mist"),
        "The lock screen does not keep the one that it had"
    );
    lockRow().action();
    require(lockRow().isOn && wallpapersState.shell.lockWallpaper.empty(), "It does not follow the desktop");

    // The plugins have a pane of their own, which also tells that there is none, and each one its page.
    const auto pluginRows = [&] {
        return paneSections(Pane::Plugins, controller->state(), SettingsActions{}, PaneViews{}).front().rows;
    };
    require(pluginRows().size() == 1 && !pluginRows()[0].action, "It does not tell that there is no plugin");
    controller->change([](SettingsState &state) {
        state.plugins = {
            {.id = "one",
             .name = "One",
             .version = "1.0",
             .settings =
                 {{.id = "small", .title = "Small", .value = "off"},
                  {.kind = PluginSetting::Kind::PopUp,
                   .id = "every",
                   .title = "Every",
                   .value = "1",
                   .options = {{"1", "One Second"}, {"2", "Two Seconds"}}}}},
            {.id = "two", .name = "Two"}
        };
        state.shell.plugins["two"] = false;
    });
    require(
        pluginRows().size() == 2 && pluginRows()[0].detail == "On" && pluginRows()[1].detail == "Off",
        "The plugins are not in the settings"
    );
    controller->open(Pane::Plugins);
    hands.scene.advance(1);
    hands.tap(controller->page()->cell("plugin one"));
    hands.scene.advance(1);
    require(titleOf() == "One", "The page of a plugin does not open");
    const auto ofPlugin = morphglass::testing::all<morphglass::Switch>(controller->page()->view());
    require(ofPlugin.size() == 2 && ofPlugin[0]->isOn() && !ofPlugin[1]->isOn(), "It has not its settings");
    hands.tap(ofPlugin[1]);
    require(
        controller->state().shell.pluginValues.at("one").at("small") == "on", "A setting of it is not chosen"
    );
    hands.tap(ofPlugin[0]);
    require(!controller->state().shell.plugins.at("one"), "It is not turned off in its page");
    hands.key(Key::Escape);
    hands.scene.advance(1);
    controller->offerPlugin({.problem = "No"});
    require(!controller->state().pluginOffer.manifest && controller->page()->cell("problem"), "It is not told");
    controller->offerPlugin({.manifest = PluginManifest{.id = "three", .name = "Three"}});
    hands.scene.advance(1);
    require(controller->page()->cell("confirm") != nullptr, "It does not ask before it installs one");
    hands.key(Key::Escape);
    hands.scene.advance(1);

    // As in the settings of a Mac: the name, and a slider that is not as wide as the row.
    controller->change([](SettingsState &state) { state.brightness = 0.5; });
    controller->open(Pane::Display);
    hands.scene.advance(1);
    const auto sliders = morphglass::testing::all<SliderRow>(controller->page()->view());
    require(
        sliders.size() == 2 &&
            std::ranges::all_of(
                sliders,
                [half = controller->page()->view()->bounds().size.width / 2](const auto &slider) {
                    return slider->bounds().size.width < half;
                }
            ),
        "The slider is as wide as its row"
    );
    hands.key(Key::Escape);

    controller->open(Pane::Bar);
    hands.scene.advance(1);
    const auto isShown = [&] {
        const auto header = wholeHeader(controller->state().shell.layout.header);
        return std::ranges::find(header, "focus", &HeaderPlace::name)->isIn;
    };
    const bool wasShown = isShown();
    const auto box = morphglass::testing::all<morphglass::Switch>(controller->page()->cell("icon focus"));
    require(box.size() == 1, "A control has no box");
    hands.tap(box[0]);
    require(isShown() != wasShown, "The box changes nothing");
    const auto options = morphglass::testing::all<morphglass::Button>(controller->page()->cell("clock"));
    require(options.size() == 1, "The clock has no options");
    hands.tap(options[0]);
    hands.scene.advance(1);
    require(titleOf() == "Clock Options", "The options of the clock do not open");
    const auto toggles = morphglass::testing::all<morphglass::Switch>(controller->page()->view());
    require(!toggles.empty(), "The bar has no switches");
    const bool was = controller->state().appearance.uses24HourClock;
    hands.tap(toggles[0]);
    require(controller->state().appearance.uses24HourClock != was, "A switch changes nothing");
    hands.key(Key::Escape);

    controller->open(Pane::Screenshots);
    hands.scene.advance(1);
    const auto over = morphglass::testing::all<morphglass::Switch>(
        controller->page()->cell("Open Markup Over Other Windows")
    );
    require(over.size() == 1 && over[0]->isOn(), "What draws on a picture does not come over the others");
    hands.tap(over[0]);
    require(controller->state().shell.capture.tilesEditor, "It cannot be beside them");
    hands.key(Key::Escape);

    // The sliders of the keys and of the Dock go to what there is and come back to the same.
    for (size_t index = 0; index < keyRates.size(); ++index) {
        require(valueAt(keyRates, partOf(keyRates, keyRates[index])) == keyRates[index], "A rate is another");
    }
    require(partOf(keyDelays, 600) == 0.4 && partOf(keyDelays, 590) == 0.4, "The nearest delay is another");
    DockSettings dock;
    magnify(dock, 0.02);
    require(!dock.isMagnified && magnifiedPart(dock) == 0, "It is magnified where it is off");
    for (const double part : {0.12, 0.5, 1.0}) {
        magnify(dock, part);
        require(dock.isMagnified && std::abs(magnifiedPart(dock) - part) < 0.01, "It is magnified otherwise");
    }
    controller->change([](SettingsState &state) { state.keyboard = Keyboard{.layouts = {{"us"}}}; });
    controller->open(Pane::Dock);
    hands.scene.advance(1);
    require(
        morphglass::testing::all<SliderRow>(controller->page()->view()).size() == 2 &&
            titleOf() == "Desktop & Dock",
        "The Dock has no sliders"
    );
    // They are those of the kit, which a mouse takes to where it presses.
    const auto size = morphglass::testing::all<morphglass::Slider>(controller->page()->view()).front();
    require(size->sliderStyle() == morphglass::SliderStyle::Default, "The thumb is not that of the kit");
    hands.press(*size->convertPointToView({size->bounds().size.width - 2, 12}, hands.scene.window));
    hands.scene.advance(1);
    require(
        controller->state().shell.dock.size == DockSettings::mostSize, "The slider does not change the Dock"
    );
    hands.key(Key::Escape);
    controller->open(Pane::Keyboard);
    hands.scene.advance(1);
    const auto rate = morphglass::testing::all<morphglass::Slider>(controller->page()->view()).front();
    const float fast = rate->value();
    hands.scene.window->focusSystem().focus(rate);
    hands.key(Key::Left);
    require(
        rate->allowsTickValuesOnly() && std::abs(fast - rate->value() - 1.0 / (keyRates.size() - 1)) < 1e-4,
        "An arrow does not go to the next mark"
    );

    controller->open(Pane::Shortcuts);
    hands.scene.advance(1);
    hands.tap(controller->page()->cell("search"));
    require(controller->state().typed == "search", "The keys of a word cannot be typed");
    hands.key(Key::Escape);

    const auto hits = findSettings("seconds", controller->state(), {});
    require(
        std::ranges::any_of(hits, [](const SettingsHit &hit) { return hit.pane == Pane::Bar; }) &&
            findSettings("nothing of the kind", controller->state(), {}).empty(),
        "The search finds something else"
    );
}

// What pacman wrote when nobody was there to answer.
constexpr const char *updateLog = R"(:: Dewmorph installs the updates
:: Synchronizing package databases...
 dewmorph downloading...
:: Starting full system upgrade...
looking for conflicting packages...

Packages (2) dewmorph-0.0.1-5  dewmorph-files-0.0.1-5

Total Download Size:   13.12 MiB

:: Proceed with installation? [Y/n] 
:: Retrieving packages...
 dewmorph-0.0.1-5-x86_64 downloading...
)";

void language() {
    require(tr("Settings") == std::string("Settings"), "English is not what is written");
    speak("es");
    require(
        tr("Settings") == std::string("Ajustes") && tr("A New One") == std::string("A New One"),
        "It does not speak Spanish"
    );
    require(tr("%1 %2, %3", {"mayo", "%1", "2026"}) == "%1 de mayo de 2026", "The values are not in place");
    for (const auto &[english, spanish] : spanishTranslations()) {
        const auto places = [](std::string_view text) { return std::ranges::count(text, '%'); };
        require(*spanish && places(english) == places(spanish), "It loses a value: " + std::string(english));
    }
    speak("en");
    require(tr("Settings") == std::string("Settings"), "It does not go back to English");
}

// The first time that the user enters.
void welcome() {
    using morphglass::Key;
    using Step = WelcomeAssistant::Step;
    require(isNight(23) && isNight(6) && !isNight(7) && !isNight(18) && isNight(19), "The night is another");
    require(
        packageUnit(true, {"firefox", "zed"}) == "dewmorph-package@install:firefox:zed.service",
        "They are not installed together"
    );
    std::vector<std::string> names;
    for (const Suggestion &each : suggestedApplications()) {
        names.push_back(each.package);
    }
    require(packageUnit(true, names).size() < 256, "All of them are too many for the name of a unit");

    std::string asked;
    const auto assistant = WelcomeAssistant::create(
        {.setLanguage =
             [&](const std::string &code) {
                 asked += code + " ";
                 speak(code);
             },
         .setLayout = [&](const KeyboardLayout &layout) { asked += layout.name + " "; },
         .changeAppearance =
             [&](const auto &edit) {
                 Appearance now;
                 edit(now);
                 asked += now.isDark ? *now.isDark ? "dark " : "light " : now.wallpaper.string() + " ";
             },
         .setAutomatic = [&](bool isAutomatic) { asked += isAutomatic ? "auto " : "fixed "; },
         .setScale = [&](double) { asked += "scale "; },
         .measure = [&](const auto &packages) { asked += "measure" + std::to_string(packages.size()) + " "; },
         .finish =
             [&](const auto &packages) {
                 asked += "finish";
                 for (const std::string &each : packages) {
                     asked += ":" + each;
                 }
             }}
    );
    Hands hands({1440, 900});
    hands.scene.window->setRootViewController(assistant);
    hands.scene.advance(1);
    require(
        !assistant->step() && assistant->steps() == std::vector{Step::Language, Step::Shortcuts},
        "It does not greet"
    );
    const auto seen = [&](const std::string &text) -> std::shared_ptr<morphglass::Label> {
        for (const auto &each : morphglass::testing::all<morphglass::Label>(assistant->view())) {
            bool isSeen = each->text() == text;
            for (morphglass::View *view = each.get(); view && isSeen; view = view->superview().get()) {
                isSeen = !view->isHidden() && view->alpha() > 0;
            }
            if (isSeen) {
                return each;
            }
        }
        return nullptr;
    };
    assistant->change([](WelcomeState &state) {
        state.keyboard = Keyboard{.layouts = {{"us"}}};
        state.layoutNames = {{{"us"}, "English (US)"}, {{"latam"}, "Spanish (Latin American)"}};
        state.appearance.isDark = true;
        state.appearance.accent = "blue";
        state.wallpapers = {{.file = "/a.png", .name = "a"}, {.file = "/b.png", .name = "b"}};
        Package one{.name = "one", .summary = "Browser"};
        one.application.name = "One";
        Package two{.name = "two", .isInstalled = true};
        two.application.name = "Two";
        state.suggested = {one, two};
        state.shortcuts = {{"search", "Super + Space"}};
    });
    require(
        assistant->steps() ==
            std::vector{
                Step::Language,
                Step::Keyboard,
                Step::Appearance,
                Step::Wallpaper,
                Step::Applications,
                Step::Shortcuts
            },
        "It asks what cannot be chosen"
    );
    // Once the greeting is written.
    hands.scene.advance(8);
    hands.key(Key::Return);
    hands.scene.advance(3);
    require(assistant->step() == Step::Language && seen("Set Up Later"), "It does not begin");
    hands.tap(seen("Español"));
    require(asked == "es " && seen("Elige tu idioma") && seen("Continuar"), "It does not speak it: " + asked);
    hands.tap(seen("English"));
    require(asked == "es en " && seen("Choose Your Language"), "It does not go back to English: " + asked);
    hands.key(Key::Escape);
    require(assistant->step() == Step::Language, "It goes back from the first one");
    hands.key(Key::Return);
    asked.clear();
    // The keyboard is another matter.
    require(assistant->step() == Step::Keyboard && !seen("Set Up Later"), "It does not ask for the keyboard");
    hands.tap(seen("Latin American"));
    require(asked == "latam ", asked);
    hands.key(Key::Return);
    asked.clear();
    hands.tap(seen("Light"));
    require(asked == "fixed light ", asked);
    hands.key(Key::Return);
    require(assistant->step() == Step::Wallpaper && !seen("Set Up Later"), "It does not go on");
    hands.key(Key::Escape);
    require(assistant->step() == Step::Appearance, "It does not go back");
    hands.key(Key::Return);
    hands.key(Key::Return);
    asked.clear();
    require(assistant->step() == Step::Applications && assistant->chosen().empty(), "Something is chosen");
    hands.tap(seen("Two"));
    require(assistant->chosen().empty(), "It installs what there is");
    hands.tap(seen("One"));
    require(asked == "measure1 " && seen("1 Application"), asked);
    assistant->change([](WelcomeState &state) { state.change = PackageChange{.size = 2000000}; });
    require(seen("1 Application · 2.0\u00a0MB to download") != nullptr, "It does not tell how much it is");
    // Back and forth, it stays.
    hands.key(Key::Escape);
    hands.key(Key::Return);
    require(
        assistant->chosen().contains("one") && seen("1 Application · 2.0\u00a0MB to download"), "It forgets"
    );
    hands.key(Key::Return);
    require(assistant->step() == Step::Shortcuts && seen("Space"), "The keys are not there");
    asked.clear();
    hands.key(Key::Return);
    hands.key(Key::Return);
    hands.scene.advance(1);
    require(asked == "finish:one", asked);
}

void updates() {
    require(
        readUpdates("amd-ucode 1:20261224-2 -> 1:20261224-3\nnot one\nglibc 2.44-1 -> 2.44-2\n") ==
            std::vector<Update>{{"amd-ucode", "1:20261224-2", "1:20261224-3"}, {"glibc", "2.44-1", "2.44-2"}},
        "The updates are others"
    );
    const std::string began = updateLog;
    require(readUpdateLog("").step == "Preparing", "It says something before it begins");
    UpdatesState state = readUpdateLog(began);
    require(
        state.step == "Downloading 1 of 2" && state.progress == 0.25 && state.problem.empty(), state.step
    );
    // As pacman tells it with `VerbosePkgLists`.
    require(
        readUpdateLog("Package (2)  Old Version  New Version\n one-1-1-any downloading...\n").step ==
            "Downloading 1 of 2",
        "It does not count them in a table"
    );
    const std::string done = began + " dewmorph-files-0.0.1-5-x86_64 downloading...\nchecking keyring...\n"
                                     "upgrading dewmorph...\nupgrading dewmorph-files...\n";
    state = readUpdateLog(done);
    require(state.step == "Installing 2 of 2" && state.progress > 0.9 && !state.needsRestart, state.step);
    // What was installed before stays so until the computer starts again, and its problems do not.
    const std::string failed =
        "error: failed to commit transaction (download library error)\nerror: another\n";
    state = readUpdateLog(began + "upgrading glibc...\n" + failed + began);
    require(
        state.needsRestart && state.problem.empty() && state.step == "Downloading 1 of 2", "It has to restart"
    );
    require(
        readUpdateLog(began + failed).problem == "failed to commit transaction (download library error)",
        "What happened is not told"
    );

    // Its page: with updates, without power, while they are installed and after it.
    int installs = 0;
    std::string said;
    const SettingsActions actions{
        .say = [&](const std::string &word) { said = word; }, .installUpdates = [&] { ++installs; }
    };
    SettingsState settings{.updates = {.isPresent = true, .wasChecked = true, .found = {{"one", "1", "2"}}}};
    const auto row = [&](const std::string &title) {
        for (const MenuSection &section : paneSections(Pane::Updates, settings, actions)) {
            for (const MenuRow &each : section.rows) {
                if (each.title == title) {
                    return std::optional(each);
                }
            }
        }
        return std::optional<MenuRow>();
    };
    require(row("1 Update Available") && row("Update Now")->isEnabled, "There is nothing to install");
    row("Update Now")->action();
    settings.battery = {.isPresent = true, .level = 0.1};
    require(installs == 1 && !row("Update Now")->isEnabled, "It is installed without power");
    settings.updates.isInstalling = true;
    settings.updates.step = "Installing 1 of 1";
    require(row("Installing 1 of 1") && !row("Update Now") && !row("Check Now"), "It is installed twice");
    settings.updates = {.isPresent = true, .wasChecked = true, .needsRestart = true};
    row("Restart")->action();
    require(said == "restart" && !row("Restart")->title.empty(), "It does not end");
}

// What an update brings, as its project tells it.
void releaseNotes() {
    require(
        repositoryOf("https://github.com/one/two.git") == "one/two" &&
            repositoryOf("https://github.com/one/two/wiki?a") == "one/two" &&
            repositoryOf("https://github.com/one").empty() && repositoryOf("https://llvm.org/").empty() &&
            repositoryOf("https://github.com/one/two%2e").empty(),
        "The repository is another"
    );
    using Kind = NoteBlock::Kind;
    const std::string markdown =
        "## **New** things\r\n\r\n- A [link](https://x.org) and `code` by @who in "
        "https://github.com/a/b/pull/1\n"
        "* [x] Snake_case_stays & &lt;b&gt;\nSee ![it](https://github.com/a/b/releases/download/v1/it.png) "
        "here\n"
        "![badge](https://img.shields.io/one.svg)\n<img width=\"3\" "
        "src='https://raw.githubusercontent.com/a.png'>\n"
        "https://github.com/user-attachments/assets/1-2\n![x](https://github.com.evil.org/a.png)\n"
        "```sh\nsudo rm\n```\n| a | b |\n---\n**Full Changelog**: https://github.com/a/b/compare/1...2\n# "
        "Nothing\n"
        "<!-- es -->\n- Hola\n<!-- a comment -->\n<!-- fr -->\n- Salut\n";
    const std::vector<NoteBlock> blocks{
        {Kind::Heading, "New things"},
        {Kind::Item, "A link and code"},
        {Kind::Item, "Snake_case_stays & <b>"},
        {Kind::Media, "https://github.com/a/b/releases/download/v1/it.png"},
        {Kind::Text, "See  here"},
        {Kind::Media, "https://raw.githubusercontent.com/a.png"},
        {Kind::Media, "https://github.com/user-attachments/assets/1-2"}
    };
    const auto read = readNotes(markdown, "en");
    std::string all;
    for (const NoteBlock &each : read) {
        all += std::to_string(static_cast<int>(each.kind)) + each.text + "\n";
    }
    require(read == blocks, "The notes are others: " + all);
    require(
        readNotes(markdown, "es") == std::vector<NoteBlock>{{Kind::Item, "Hola"}}, "It is not in Spanish"
    );
    require(readNotes("\xff\xfe", "en").empty(), "What is not text is read");

    const auto release = [](const std::string &tag, const std::string &body, bool isEarly = false) {
        return "{\"tag_name\": \"" + tag + "\", \"prerelease\": " + (isEarly ? "true" : "false") +
               ", \"author\": {\"login\": \"a\"}, \"body\": \"" + body + "\"}";
    };
    const std::string answer = "[" + release("v1.4", "- Later") + "," +
                               release("v1.3", "- Three \\u00e1\\n- \\\"b\\\"") + "," +
                               release("v1.3-rc", "- Early", true) + "," + release("v1.2", "- Two") + "," +
                               release("v1.1", "- One") + "]";
    const auto versions = [&](const Update &update) {
        std::string found;
        for (const ReleaseNotes &each : readReleases(answer, update, "en")) {
            found += each.version + ":" + each.blocks.front().text + " ";
        }
        return found;
    };
    require(
        versions({"one", "1.1-1", "1:1.3-2"}) == "v1.3:Three á v1.2:Two ",
        versions({"one", "1.1-1", "1:1.3-2"})
    );
    require(versions({"one", "0.9-1", "1.3-2"}) == "v1.3:Three á ", "It tells what was there before");
    require(versions({"one", "1.3-1", "1.3-2"}).empty(), "The same version brings something");
    require(readReleases("<html>", {"one", "1", "2"}, "en").empty(), "What is not an answer is read");

    std::vector<Update> updates{{"one", "1-1", "2-1"}, {"two", "1-1", "2-1"}};
    readDetails(
        updates,
        "Repository      : best\nName            : two\nDescription     : It : is\nURL             : "
        "https://two.org\n"
        "Depends On      : a\n                  b : c\nDownload Size   : 1.50 MiB\n\nName            : two\n"
        "Description     : Another\n"
    );
    require(
        updates[0].summary.empty() && updates[1].summary == "It : is" &&
            updates[1].website == "https://two.org" && updates[1].size == 1572864,
        "What is told of them is another"
    );

    // Its page, from the list: an application, the system, and Dewmorph in one.
    std::string asked;
    std::string opened;
    const SettingsActions actions{
        .status = {.openUri = [&](const std::string &uri) { opened = uri; }},
        .openUpdates = [&] { asked = "all"; },
        .openUpdate = [&](const std::string &name) { asked = name; }
    };
    SettingsState settings{
        .updates =
            {.isPresent = true,
             .wasChecked = true,
             .found =
                 {{"dewmorph", "1-1", "1-2", "A shell", "https://github.com/Niiihuel/Dewmorph", 10},
                  {"dewmorph-files", "1-1", "1-2", "", "", 5},
                  {"dewmorph-niri", "1-1", "2-1", "", "https://github.com/niri-wm/niri"},
                  {"fire", "1-1", "2-1"},
                  {"glibc", "1-1", "1-2"}}},
        .packages = {.installed = {{.name = "fire", .application = {.id = "fire", .name = "Fire"}}}}
    };
    std::string list;
    for (const MenuSection &section : paneSections(Pane::Updates, settings, actions)) {
        for (const MenuRow &row : section.rows) {
            if (row.isPage) {
                list += row.title + " " + row.value + ",";
                row.action();
                list += asked + ";";
            }
        }
    }
    require(list == "Dewmorph 1-2,dewmorph;Fire ,fire;System Components 2,all;", list);
    require(updateOf(settings, "dewmorph")->size == 15, "Its packages are not all of it");
    const auto notes = NotesView::create();
    const auto page = [&](const std::string &name) {
        std::string rows;
        for (const MenuSection &section : updatePage(settings, name, actions, notes, [] {})) {
            for (const MenuRow &row : section.rows) {
                rows += row.title + ",";
                if (row.kind == MenuRow::Kind::Button) {
                    row.action();
                }
            }
        }
        return rows;
    };
    require(page("dewmorph").find("Looking for What Changes…") != std::string::npos, page("dewmorph"));
    require(opened == "https://github.com/Niiihuel/Dewmorph", "Its repository does not open");
    settings.notes = {.update = settings.updates.found[4]};
    require(page("glibc").find("Prepared Again") != std::string::npos, page("glibc"));
    settings.notes = {
        .update = settings.updates.found[0],
        .releases = {{"v1-2", {{Kind::Text, "A text"}, {Kind::Media, "picture"}, {Kind::Media, "gone"}}}}
    };
    notes->setNotes(settings.notes);
    const double waiting = notes->sizeThatFits({600, 0}).height;
    const int before = notes->revision();
    settings.notes.media = {{"picture", {.picture = plain(200, 100, 0xff0000ff)}}, {"gone", {}}};
    notes->setNotes(settings.notes);
    const double loaded = notes->sizeThatFits({600, 0}).height;
    require(
        loaded > 100 && loaded < 200 && waiting > 2 * 300 && notes->revision() > before,
        "It is not its height"
    );
    require(
        page("dewmorph").find("What Is New") != std::string::npos && page("none").empty(), page("dewmorph")
    );
}

void keyboards() {
    const Keyboard read = readKeyboard(
        "input {\n keyboard {\n  xkb {\n   layout \"de\"\n   variant \"nodeadkeys\"\n  }\n }\n}\n"
        "layout {\n gaps 8\n}\n// layout \"fr\"\n"
        "input { keyboard { xkb { layout \"us, latam\"; options \"caps:escape,compose:ralt\"; }; repeat-rate "
        "40; } }"
    );
    require(
        read ==
            Keyboard{.layouts = {{"us"}, {"latam"}}, .options = {"caps:escape", "compose:ralt"}, .rate = 40},
        "The keyboard is another"
    );
    Keyboard changed = read;
    changed.layouts[1].variant = "dvorak";
    changed.setOption({"caps:", "ctrl:nocaps"}, "ctrl:nocaps");
    changed.setOption({"grp:"}, "grp:alt_shift_toggle");
    require(readKeyboard(writtenKeyboard(changed)) == changed, "It is not written as it is read");
    require(changed.options.front() == "compose:ralt", "The options of the user are lost");
    const auto names = readLayoutNames(
        "! model\n  pc86  Generic\n! layout\n  us   English (US)\n  custom A user-defined one\n"
        "  latam  Spanish (Latin American)\n! variant\n  dvorak   latam: Spanish (Dvorak)\n! option\n  grp  "
        "Switching\n"
    );
    require(
        names.size() == 3 && layoutTitle(names, {"latam", "dvorak"}) == "Spanish (Dvorak)",
        "It has another name"
    );

    // The space around the windows is what the user wants, whatever niri leaves.
    const auto space = readWindowSpace(
        "layout {\n gaps 12 // gaps 40\n struts {\n  top -4\n  left 8\n }\n}\n// struts { bottom 9; }\n"
    );
    require(space == WindowSpace{.gaps = 12, .top = -4, .left = 8}, "The space of niri is another");
    require(readWindowSpace("") == WindowSpace{}, "There is no space at first");
    const WindowShape shape{.gaps = 8, .cornerRadius = 0};
    const auto both = readWindowSpace(
        "layout { gaps 16; }\nwindow-rule {\n geometry-corner-radius 20 // 30\n}\n" + writtenWindowShape(shape)
    );
    require(
        readWindowShape(writtenWindowShape(shape)) == shape && both.gaps == 8 && both.cornerRadius == 0 &&
            readWindowShape(writtenWindowShape({.gaps = 4})) == WindowShape{.gaps = 4} &&
            readWindowSpace("window-rule { geometry-corner-radius 20; }").cornerRadius == 20,
        "The settings do not have the last word on the windows"
    );
    require(
        extraUnderHeader(space, 6) == -2 &&
            extraBesideDock(space, morphglass::DockEdge::Bottom, 20) == 8 &&
            extraBesideDock(space, morphglass::DockEdge::Left, 6) == -14 && extraUnderHeader({}, 6) == 0,
        "The windows are not where the user wants them"
    );

    // All of the screen as large as in a Mac at first, and then more or less.
    const auto screen = readScreen(
        R"j({"name":"eDP-1","make":"Some (Corp.)","model":"X-0","serial":null,"physical_size":[300,190],)j"
        R"j("modes":[{"width":1920,"height":1200},{"width":2880,"height":1800}],"current_mode":1,)j"
        R"j("logical":{"x":0,"y":0,"width":1440,"height":900,"scale":2.0,"transform":"Normal"}})j"
    );
    require(screen && screen->width == 2880 && screen->scale == 2, "The screen is another");
    require(!readScreen("null") && !readScreen(""), "There is a screen where there is none");
    require(
        screenScales(*screen) == std::vector{2.5, 2.25, 2.0, 1.8, 1.6} &&
            screenSizeText(*screen, 1.8) == "1600 × 1000",
        "The sizes are others"
    );
    Screen odd = *screen;
    odd.scale = 1.75;
    require(screenScales(odd)[3] == 1.8 && screenScales(odd)[4] == 1.75, "The one of now is not there");
    const auto few = screenScales({.width = 1920, .height = 1080, .length = 530});
    require(
        few.size() == 3 && few[1] == 1.2 && few[2] == 1,
        "A screen of few pixels has less than one for a point"
    );
    const std::string kept = "/- output \"eDP-1\" {\n    scale 1\n}\n";
    require(
        withScale(kept + "output \"eDP-1\" {\n    // scale 3\n    scale 2 // {\n}\n", *screen, 1.8) ==
            kept + "output \"eDP-1\" {\n    // scale 3\n    scale 1.8 // {\n}\n",
        "Another line is changed"
    );
    require(
        withScale("output \"some (corp.) x-0 unknown\" { mode \"1x1\"; }", *screen, 2.5) ==
            "output \"some (corp.) x-0 unknown\" {\n    scale 2.5\n mode \"1x1\"; }",
        "It has no scale by its other name"
    );
    require(!withScale(kept + "output \"DP-1\" {}", *screen, 1), "The one of another screen is changed");

    // One is added from its page, and goes away from its own.
    std::string opened;
    SettingsState state{.keyboard = Keyboard{.layouts = {{"us"}}}, .layoutNames = names};
    const SettingsActions actions{
        .changeKeyboard = [&](const auto &edit) { edit(*state.keyboard); },
        .openLayouts = [&](const std::string &language) { opened = language; }
    };
    const auto pages = layoutsPage(state, "", actions, [] {});
    require(pages.back().rows.size() == 2 && !pages.back().rows[0].isEnabled, "There are other languages");
    pages.back().rows[1].action();
    require(opened == "latam", "The language has no page");
    layoutsPage(state, "latam", actions, [] {}).back().rows.front().action();
    require(
        state.keyboard->layouts.size() == 2 && !state.keyboard->option({"grp:"}).empty(),
        "There is no way to it"
    );
    layoutPage(state, {"us"}, actions, [] {}).back().rows.back().action();
    require(
        state.keyboard->layouts.size() == 1 && layoutPage(state, {"latam"}, actions, [] {}).empty(),
        "It stays"
    );
}

void loginPrograms() {
    const auto folder =
        std::filesystem::temp_directory_path() / ("dewmorph-login-" + std::to_string(getpid()));
    const auto own = folder / "own";
    const std::vector system{folder / "system"};
    std::filesystem::create_directories(system.front());
    const auto write = [&](const char *name, const std::string &more) {
        std::ofstream(system.front() / name) << "[Desktop Entry]\nType=Application\nExec=true\n" << more;
    };
    write("one.desktop", "Name=One\nX-Kept=yes\n");
    write("two.desktop", "Name=Two\nNoDisplay=true\n");
    write("three.desktop", "Name=Three\nOnlyShowIn=Another;\n");
    auto items = loginItems(own, system);
    require(items.size() == 1 && items[0].name == "One" && items[0].isOn, "What opens is another");
    require(setLoginItem("one.desktop", false, own, system), "It cannot be turned off");
    items = loginItems(own, system);
    require(items.size() == 1 && !items[0].isOn, "It is still on");
    std::ifstream kept(own / "one.desktop");
    const std::string text{std::istreambuf_iterator<char>(kept), {}};
    require(text.find("X-Kept=yes") != std::string::npos, "The rest of it is lost");
    require(
        setLoginItem("one.desktop", true, own, system) && loginItems(own, system)[0].isOn, "It stays off"
    );
    require(!setLoginItem("none.desktop", true, own, system), "There is one that is not there");
    std::filesystem::remove_all(folder);
}

// What NetworkManager keeps of how a network gives its address, and what is changed of it.
void addresses() {
    using Value = std::unique_ptr<GVariant, decltype(&g_variant_unref)>;
    const auto parsed = [](const char *text) {
        return Value(g_variant_ref_sink(g_variant_new_parsed(text)), g_variant_unref);
    };
    const auto written = [](const Value &before, const IPSettings &wanted) {
        return Value(g_variant_ref_sink(writeAddresses(before.get(), wanted)), g_variant_unref);
    };
    const auto isThere = [](const Value &settings, const char *name) {
        return Value(g_variant_lookup_value(settings.get(), name, nullptr), g_variant_unref) != nullptr;
    };
    const IPSettings wanted{
        .isManual = true,
        .address = "192.168.2.50",
        .mask = "255.255.255.0",
        .router = "192.168.2.1",
        .servers = "1.1.1.1, 8.8.8.8"
    };
    require(!wrongIn(wanted).any() && maskOf(20) == "255.255.240.0", "What is right is wrong");
    const auto wrong = [&](std::string IPSettings::*value, const char *text) {
        IPSettings edited = wanted;
        edited.*value = text;
        return wrongIn(edited);
    };
    require(
        wrong(&IPSettings::address, "192.168.2").address && wrong(&IPSettings::address, "").address &&
            wrong(&IPSettings::mask, "255.0.255.0").mask && wrong(&IPSettings::mask, "").mask &&
            wrong(&IPSettings::router, "192.168.1.1").router && !wrong(&IPSettings::router, "").any() &&
            wrong(&IPSettings::servers, "1.1.1.1, one").servers && !wrong(&IPSettings::servers, "").any(),
        "What is wrong is right"
    );

    const auto automatic =
        parsed("{'method': <'auto'>, 'addresses': <@aau []>, 'dns': <@au []>, 'route-metric': <int64 -1>}");
    require(!readAddresses(automatic.get()).isManual, "It is not automatic");
    const auto manual = written(automatic, wanted);
    require(readAddresses(manual.get()) == wanted, "What is written is not what is read");
    // With both forms NetworkManager could take the old one.
    require(
        !isThere(manual, "addresses") && !isThere(manual, "dns") && isThere(manual, "route-metric"),
        "It has what it should not, or lost what it had"
    );
    IPSettings back = wanted;
    back.isManual = false;
    const auto again = written(manual, back);
    const IPSettings read = readAddresses(again.get());
    require(
        !read.isManual && !isThere(again, "gateway") && !isThere(again, "address-data") &&
            read.servers == wanted.servers,
        "It keeps what was written by hand"
    );
    const auto several = parsed(
        "{'method': <'manual'>, 'address-data': <[{'address': <'10.0.0.5'>, 'prefix': <uint32 8>}, "
        "{'address': <'10.0.0.6'>, 'prefix': <uint32 8>}]>}"
    );
    const auto changed = written(several, wanted);
    const Value list(g_variant_lookup_value(changed.get(), "address-data", nullptr), g_variant_unref);
    require(g_variant_n_children(list.get()) == 2, "The address that is not seen is lost");
}

// The page where they are changed.
void addressesPages() {
    Desktop desktop(1512, 900);
    using Menu = StatusBar::Menu;
    StatusBar &status = desktop.status();
    const auto cell = [&](const std::string &id) { return status.menu()->cell(id); };
    const auto press = [&](const std::string &id) {
        desktop.tap(cell(id));
        desktop.scene.advance(0.5);
    };
    const auto row = [&](const std::string &id) { return status.menu()->rows().at(id); };
    NetworkState state = wifi();
    state.networks[0].ip = {
        .path = "/1",
        .address = "192.168.1.34",
        .mask = "255.255.255.0",
        .router = "192.168.1.1",
        .given = "192.168.1.1"
    };
    status.setNetwork(state);
    desktop.scene.advance();
    desktop.tap(status.icon(Menu::WiFi));
    desktop.ask(cell("network home"));
    require(row("addresses /1").value == "Automatic", "It does not tell how it gets its address");
    press("addresses /1");
    require(
        row("IP Address").kind == MenuRow::Kind::Property && row("DNS").placeholder == "192.168.1.1" &&
            !row("save").isEnabled,
        "What the network gives can be written"
    );
    const auto choose = [&](size_t option) {
        const auto choose = row("way").choose;
        choose(option);
        desktop.scene.advance(0.5);
    };
    choose(1);
    const auto field = [&](const std::string &id) {
        return morphglass::testing::all<morphglass::TextField>(cell(id)).front();
    };
    const auto write = [&](const std::string &id, const char *text) {
        field(id)->setText(text);
        field(id)->sendActionsForControlEvents(morphglass::ControlEvent::EditingChanged);
        desktop.scene.advance(0.3);
    };
    // It starts from what it has, with the servers that the network would not give any more.
    require(
        field("IP Address")->text() == "192.168.1.34" && field("DNS")->text() == "192.168.1.1" &&
            row("save").isEnabled,
        "It starts from nothing"
    );
    write("Router", "10.0.0.1");
    require(row("Router").isWrong && !row("save").isEnabled, "It takes a router that cannot be reached");
    desktop.asked.clear();
    field("Router")->sendActionsForControlEvents(morphglass::ControlEvent::PrimaryActionTriggered);
    require(desktop.asked.empty(), "Return saves what is wrong: " + desktop.asked);
    write("Router", "192.168.1.1");
    write("IP Address", "192.168.1.50");
    // What is written stays while the networks change.
    state.networks[1].strength = 1;
    status.setNetwork(state);
    desktop.scene.advance(0.5);
    require(field("IP Address")->text() == "192.168.1.50", "What is written is lost");
    press("save");
    require(
        desktop.asked == "/1 manual 192.168.1.50 255.255.255.0 192.168.1.1 192.168.1.1" && cell("leave"),
        "It does not save them: " + desktop.asked
    );
    state.networks[0].ip.isManual = true;
    state.networks[0].ip.servers = "192.168.1.1";
    status.setNetwork(state);
    desktop.scene.advance(0.5);
    require(row("addresses /1").value == "Manual", "It does not tell that it is by hand");
    press("addresses /1");
    choose(0);
    require(!status.menu()->rows().contains("IP Address"), "It tells an address that it will not have");
    press("save");
    require(
        desktop.asked.starts_with("/1 automatic ") && desktop.asked.ends_with(" "),
        "It keeps the servers: " + desktop.asked
    );
}

void tunnels() {
    std::string asked;
    const SettingsActions actions{
        .setTunnel = [&](const auto &path, bool isOn) { asked = path + (isOn ? " on" : " off"); },
        .setTunnelUser = [&](const auto &path, const auto &user) { asked = path + " is " + user; },
        .setTunnelPassword = [&](const auto &path,
                                 const auto &password) { asked = path + " with " + password; },
        .openTunnel = [&](const auto &path) { asked = "open " + path; }
    };
    Tunnel office{
        .path = "/2",
        .name = "Office",
        .kind = "OpenVPN",
        .hasPassword = true,
        .needsUser = true,
        .needsPassword = true
    };
    SettingsState state;
    state.network.isManaged = true;
    state.network.wired = {{.name = "enp3s0", .speed = "1 Gb/s"}};
    state.network.tunnels = {{.path = "/1", .name = "Home", .kind = "WireGuard"}, office};
    const auto links = paneSections(Pane::Network, state, actions);
    const auto wired = wiredPage(state.network.wired[0], actions, [] {});
    require(
        links.size() == 1 && links[0].rows[0].detail == "Inactive" && !wired[1].rows[0].isEnabled,
        "It is connected without a cable"
    );
    const auto sections = paneSections(Pane::VPN, state, actions);
    sections[0].rows[0].action();
    require(asked == "/1 on", "It is not turned on: " + asked);
    sections[0].rows[1].action();
    require(asked == "open /2", "It does not ask who the user is: " + asked);
    const auto rows = [&] { return tunnelPage(office, actions, [] {}, [] {})[1].rows; };
    require(rows()[0].isReadable, "The name is hidden");
    rows()[1].enter("me");
    require(asked == "/2 is me", "The name is lost: " + asked);
    office.needsUser = false;
    require(!rows()[0].isReadable, "The password is seen");
    rows()[0].enter("secret");
    require(asked == "/2 with secret", "The password is lost: " + asked);
    office.needsPassword = false;
    office.isOn = true;
    rows()[0].action();
    require(asked == "/2 off", "It is not turned off: " + asked);
}

void turnedPictures() {
    using namespace std::string_literals;
    // Around and back, also those that are seen as in a mirror.
    for (int start = 1; start <= 8; ++start) {
        int now = start;
        for (int time = 0; time < 4; ++time) {
            require(turnedOrientation(turnedOrientation(now, true), false) == now, "It does not turn back");
            now = turnedOrientation(now, true);
        }
        require(now == start, "Four quarters are not a whole turn");
    }
    require(
        turnedOrientation(1, true) == 8 && turnedOrientation(1, false) == 6, "It turns to the other side"
    );

    // With nothing said, after JFIF, and then over what was said. The rest stays as it is.
    const std::string jfif = "\xFF\xE0\0\x04"s + "ab";
    const std::string rest = "\xFF\xDA\0\x02pixels\xFF\xD9"s;
    const std::string plain = "\xFF\xD8"s + jfif + rest;
    const auto eighth = withOrientation(plain, 8);
    require(
        eighth && orientationOf(plain) == 1 && orientationOf(*eighth) == 8 &&
            eighth->starts_with("\xFF\xD8"s + jfif) && eighth->ends_with(rest),
        "A picture without Exif does not turn"
    );
    const auto third = withOrientation(*eighth, 3);
    require(third && orientationOf(*third) == 3 && third->size() == eighth->size(), "It is written twice");
    // That of a camera, with its maker, which is told by its place.
    const std::string tiff = "II\x2A\0\x08\0\0\0\x01\0\x0F\x01\x02\0\x05\0\0\0\x1A\0\0\0\0\0\0\0Acme\0"s;
    const std::string camera =
        "\xFF\xD8\xFF\xE1\0"s + static_cast<char>(tiff.size() + 8) + "Exif\0\0"s + tiff + rest;
    const auto turned = withOrientation(camera, 6);
    require(
        turned && orientationOf(*turned) == 6 && turned->find("Acme") == camera.find("Acme"),
        "What the camera told is lost"
    );
    // Cut anywhere, it is never read beyond its end.
    for (size_t size = 0; size < turned->size(); ++size) {
        orientationOf(turned->substr(0, size));
        withOrientation(turned->substr(0, size), 3);
    }
    require(!withOrientation("text", 3) && !turnedPng("text", true), "It turns what is not a picture");

    TestFolder folder;
    const std::vector<uint32_t> colors{
        0xFF0000FF, 0xFF00FF00, 0xFFFF0000, 0xFFFFFFFF, 0xFF000000, 0x80800000
    };
    const auto png = encode(*morphglass::Image::fromSource(std::make_shared<Pixels>(3, 2, colors, false)));
    folder.write("one.png", {png.begin(), png.end()});
    folder.write("none.png", "nothing");
    const auto pixels = [&](const std::string &name) {
        std::vector<uint8_t> bytes;
        const auto picture = loadImage(folder.path / name);
        const auto size = picture->pixelSize();
        picture->source()->rasterize(size_t(size.width), size_t(size.height), size, bytes);
        std::vector<uint32_t> values(bytes.size() / 4);
        std::memcpy(values.data(), bytes.data(), bytes.size());
        return values;
    };
    const auto was = pixels("one.png");
    const FileOutcome left = turnPictures({folder.uri("one.png"), folder.uri("none.png")}, true);
    require(
        !left.problem.empty() && left.change.places.size() == 1 && folder.read("none.png") == "nothing",
        "One that cannot turn stops the others, or is lost"
    );
    require(
        loadImage(folder.path / "one.png")->pixelSize() == lightmorph::Size{2, 3} &&
            pixels("one.png") == std::vector<uint32_t>{was[2], was[5], was[1], was[4], was[0], was[3]},
        "Its pixels are elsewhere"
    );
    require(undoChange(left.change).problem.empty() && pixels("one.png") == was, "It is not as it was");
}

// Two pages with a word in each, and a link in the first one to the second.
constexpr const char *twoPages = R"(%PDF-1.4
1 0 obj <</Type/Catalog/Pages 2 0 R>> endobj
2 0 obj <</Type/Pages/Kids[3 0 R 4 0 R]/Count 2/MediaBox[0 0 200 300]/Resources<</Font<</F 5 0 R>>>>>> endobj
3 0 obj <</Type/Page/Parent 2 0 R/Contents 6 0 R/Annots[<</Type/Annot/Subtype/Link/Rect[20 40 120 60]/Dest[4 0 R/XYZ 0 300 0]>>]>> endobj
4 0 obj <</Type/Page/Parent 2 0 R/Contents 7 0 R>> endobj
5 0 obj <</Type/Font/Subtype/Type1/BaseFont/Helvetica>> endobj
6 0 obj <</Length 44>> stream
BT /F 20 Tf 20 250 Td (Hello morning) Tj ET 
endstream endobj
7 0 obj <</Length 44>> stream
BT /F 20 Tf 20 250 Td (Hello evening) Tj ET 
endstream endobj
trailer <</Root 1 0 R>>
)";

void documents() {
    using lightmorph::Point;
    using lightmorph::Size;
    TestFolder folder;
    folder.write("two.pdf", twoPages);
    folder.write("broken.pdf", "nothing");
    folder.write("note.txt", "text");
    const std::string file = folder.path / "two.pdf";
    // A place goes around and comes back.
    const Size page{200, 300};
    const Point corner{10, 20};
    require(
        turned(corner, page, 1) == Point{280, 10} && turned(corner, page, 2) == Point{190, 280} &&
            turned(turned(corner, page, 1), turned(page, 1), 3) == corner,
        "A page is turned to another side"
    );
    require(
        !openDocument(folder.path / "broken.pdf").document &&
            !openDocument(folder.path / "broken.pdf").problem.empty() &&
            !openDocument(folder.path / "none.png").document &&
            !openDocument(folder.path / "note.txt").document,
        "It opens what it cannot"
    );
    const auto document = openDocument(file).document;
    require(document && document->pages().size() == 2 && document->pages()[0] == page, "It has other pages");
    const auto places = document->find(1, "EVENING");
    require(
        places.size() == 1 && places[0].origin.y > 25 && places[0].origin.y < 50 &&
            document->find(0, "evening").empty(),
        "The word is somewhere else"
    );
    const auto word = document->select({0, {30, 45}}, {0, {30, 45}}, Document::Unit::Word);
    const auto all = document->select({}, {1, {}}, Document::Unit::Everything);
    require(
        word.text == "Hello" && word.marks.size() == 1 && all.text == "Hello morning\nHello evening" &&
            all.marks.size() == 2,
        "It selects something else: " + word.text + ", " + all.text
    );
    const auto link = document->linkAt({0, {50, 250}});
    require(
        link && link->spot && link->spot->page == 1 && !document->linkAt({0, {50, 100}}), "The link is lost"
    );
    require(document->draw(0, 2, 1)->pixelSize() == Size{600, 400}, "It is drawn with another size");

    // A picture of two pixels, turned: the one at the left goes above.
    const auto pair = morphglass::Image::fromSource(
        std::make_shared<Pixels>(2, 1, std::vector<uint32_t>{0xffff0000, 0xff0000ff}, true)
    );
    const auto bytes = encode(*pair);
    folder.write("b.png", std::string(bytes.begin(), bytes.end()));
    folder.write("a10.png", std::string(bytes.begin(), bytes.end()));
    folder.write("a9.png", std::string(bytes.begin(), bytes.end()));
    const auto picture = openDocument(folder.path / "b.png").document;
    require(picture && picture->isPicture(), "The picture is not read");
    const auto upright = picture->draw(0, 1, 1);
    std::vector<uint8_t> pixels;
    require(
        upright->pixelSize() == Size{1, 2} && upright->source()->rasterize(1, 2, {1, 2}, pixels) &&
            pixels[2] == 255 && pixels[0] == 0 && pixels[4] == 255,
        "The picture is turned to another side"
    );
    const auto beside = picturesBeside(folder.path / "b.png");
    require(
        beside.size() == 3 && beside[0].ends_with("a9.png") && beside[1].ends_with("a10.png"),
        "The pictures of the folder are in another order"
    );
}

void viewer() {
    using morphglass::Key;
    TestFolder folder;
    folder.write("two.pdf", twoPages);
    const std::string file = folder.path / "two.pdf";
    Hands hands{{800, 580}};
    std::string copied;
    std::string address;
    const auto viewer = std::make_shared<ViewerController>(
        std::vector{file},
        0,
        openDocument(file),
        ViewerActions{
            .perform =
                [](ViewerQueue, const auto &work, const auto &done, unsigned) {
                    work();
                    done();
                },
            .copy = [&](const std::string &text) { copied = text; },
            .openAddress = [&](const std::string &where) { address = where; },
            .rename = [](const auto &) {},
            .fillScreen = [] {},
            .choose = [] {},
            .close = [] {}
        }
    );
    const auto window = ViewerController::create(viewer);
    hands.scene.window->setRootViewController(window);
    hands.scene.advance(1);
    const auto sheets = viewer->sheets();
    const auto press = [&](Key key, uint32_t modifiers = 0, const std::string &characters = "") {
        hands.scene.key(key, modifiers, characters);
        hands.scene.advance(0.8);
    };
    const auto command = [&](const char *input) { press(Key::Unknown, morphglass::ControlModifier, input); };
    require(
        sheets->page() == 0 && sheets->sheet(0) && sheets->sheet(0)->image(), "The first page is not drawn"
    );
    require(viewer->thumbnails()->cell(1) != nullptr, "The pages are not at the side");

    // As wide as the window, then with its own size and larger, and turned.
    const double fitted = sheets->zoom();
    command("0");
    require(near(sheets->zoom(), 1, 0.001) && fitted > 1.5, "It has not its own size");
    const double sharp = sheets->sheet(0)->image()->pixelSize().width;
    command("=");
    require(
        sheets->zoom() > 1.2 && sheets->sheet(0)->image()->pixelSize().width > sharp * 1.2, "It is blurred"
    );
    command("9");
    require(near(sheets->zoom(), fitted, 0.001), "It does not fit again");
    command("r");
    require(sheets->turns() == 1 && sheets->zoom() < fitted, "It is not turned");
    for (int turn = 0; turn < 3; ++turn) {
        command("r");
    }

    press(Key::Right);
    require(sheets->page() == 1, "The next page is not seen");
    press(Key::Home);
    command("a");
    command("c");
    require(copied == "Hello morning\nHello evening", "The text is not copied");

    // The pointer selects from one letter to another, and a press on a link goes where it does.
    const auto at = [&](double x, double y) {
        const auto sheet = sheets->sheet(0);
        const auto size = sheet->bounds().size;
        return sheet->convertPointToView({x / 200 * size.width, y / 300 * size.height}, hands.scene.window)
            .value();
    };
    const auto send = [&](morphglass::PointerPhase phase, lightmorph::Point point) {
        const bool isDown = phase != morphglass::PointerPhase::Ended;
        hands.scene.scene->sendEvent(
            morphglass::TouchesFrame{
                .timestamp = hands.scene.time,
                .contacts =
                    {{.identifier = 7,
                      .phase = phase,
                      .location = point,
                      .kind = morphglass::PointerKind::Mouse}},
                .buttonMask =
                    isDown ? morphglass::EventButtonMask::Primary : morphglass::EventButtonMask::None
            }
        );
        hands.scene.advance(0.1);
    };
    send(morphglass::PointerPhase::Began, at(18, 45));
    send(morphglass::PointerPhase::Moved, at(40, 45));
    send(morphglass::PointerPhase::Moved, at(71, 45));
    send(morphglass::PointerPhase::Ended, at(71, 45));
    require(
        viewer->selectedText().starts_with("Hello") && viewer->selectedText().size() < 8,
        "It selects " + viewer->selectedText()
    );
    hands.scene.advance(1);
    sheets->go({0, {0, 200}}, false);
    hands.scene.advance(0.5);
    send(morphglass::PointerPhase::Began, at(50, 250));
    send(morphglass::PointerPhase::Ended, at(50, 250));
    hands.scene.advance(1);
    require(sheets->page() == 1 && address.empty(), "The link does not go to its page");

    // What is found, one after another.
    command("f");
    std::dynamic_pointer_cast<morphglass::TextField>(hands.scene.window->firstResponder())
        ->insertText("hello");
    hands.scene.advance(1);
    require(
        viewer->found() == std::pair<size_t, size_t>(0, 2) && sheets->page() == 0, "It finds something else"
    );
    command("g");
    require(viewer->found().first == 1, "It does not go to the next one");
}

std::string calculate(const std::string &keys, bool isProgrammer = false, int base = 10) {
    Calculation calculation;
    calculation.setProgrammer(isProgrammer);
    calculation.setBase(base);
    std::istringstream all(keys);
    for (std::string key; all >> key;) {
        calculation.press(key);
    }
    return textOf(calculation.shown());
}

void calculations() {
    // What comes after "P" and a base is for a programmer.
    const std::vector<std::pair<std::string, std::string>> basic{
        {"1 + 2 * 3 =", "7"},
        {"0 . 1 + 0 . 2 =", "0.3"},
        {"1 / 3 = * 3 =", "1"},
        {"1 0 0 + 1 5 % =", "115"},
        {"2 0 0 * 1 5 % =", "30"},
        // The last operation again, on what came of it or on another number.
        {"1 * 2 = = = =", "16"},
        {"1 0 0 + 1 5 % = 1 5 0 =", "172.5"},
        {"1 / 0 =", "Undefined"},
        {"2 + 3 clear 4 =", "6"},
        {"2 + 3 * back back 4 =", "6"},
        {"2 + * 4 =", "8"},
        {"5 sign sq =", "25"},
        {"3 * sign 5 =", "−15"},
        {"1 2 3 4 5 6 7 . 5", "1,234,567.5"},
        {"9 9 9 9 9 9 9 9 9 9 9 9 9 9 9 9 9 9", "9,999,999,999,999,999"},
        {"1 . 5 ee 3 sign =", "0.0015"},
        {"1 ee 2 0 * 2 =", "2e20"},
        {"9 sqrt =", "3"},
        {"sqrt 9 ) + 1 =", "4"},
        {"2 7 sign root 3 =", "−3"},
        {"2 ^ 3 ^ 2 =", "512"},
        {"3 0 sin =", "0.5"},
        {"9 0 tan =", "Undefined"},
        {"rad pi sin =", "0"},
        {"5 ! =", "120"},
        {"8 logy 2 =", "3"},
        {"( 2 + 3 ) * 4 =", "20"},
        {"7 m+ clear mr * 2 =", "14"},
        {"= + ) =", "0"}
    };
    for (const auto &[keys, expected] : basic) {
        const std::string made = calculate(keys);
        require(made == expected, keys + " is " + made + ", not " + expected);
    }
    require(calculate("9 9 / 1 0 =", true) == "9", "A programmer has fractions");
    require(calculate("F F and 0 F =", true, 16) == "F16", "AND does not work");
    require(calculate("5 neg", true, 16) == "FFFFFFFFFFFFFFFB16", "It has no sign of 64 bits");
    require(calculate("7 + 1 = 9", true, 8) == "108", "It takes a digit that it has not");
    require(calculate("1 2 3 4 flip8", true, 16) == "341216", "The bytes are not flipped");
    require(
        calculate("5 / 0 =", true) == "Undefined" && calculate("5 mod 0 =", true) == "Undefined",
        "It divides by 0"
    );
    require(calculate("1 rol rol ror", true) == "2", "The bits do not go around");

    const auto requireAnswer = [](const char *text, const std::optional<std::string> &expected) {
        const auto made = calculated(text);
        require(made == expected, std::string(text) + " is " + made.value_or("nothing"));
    };
    requireAnswer("2(3+4)", "14");
    requireAnswer("1,234.5 + 1", "1235.5");
    requireAnswer("1,5*2", "3");
    requireAnswer("3*-5", "-15");
    requireAnswer("sqrt(16)+1", "5");
    for (const char *text : {"42", "7zip", "firefox 2", "e", "1/0", "x", "-5", "2-", ""}) {
        requireAnswer(text, std::nullopt);
    }

    const auto unit = [](std::string_view name) -> const Unit & {
        for (const UnitKind &kind : unitKinds()) {
            const auto found = std::ranges::find(kind.units, name, [](const Unit &each) {
                return std::string_view(each.name);
            });
            if (found != kind.units.end()) {
                return *found;
            }
        }
        throw std::runtime_error("There is no such unit");
    };
    const auto requireConverted = [&](double value, const char *from, const char *to, double expected) {
        const auto made = static_cast<double>(convert(value, unit(from), unit(to)));
        require(near(made, expected, 1e-6), std::string(from) + " to " + to + " is " + std::to_string(made));
    };
    requireConverted(100, "Celsius", "Fahrenheit", 212);
    requireConverted(-40, "Fahrenheit", "Celsius", -40);
    requireConverted(525600, "Minutes", "Years", 1);
    requireConverted(5, "Liters per 100 Kilometers", "Kilometers per Liter", 20);
    requireConverted(30, "Miles per Gallon", "Liters per 100 Kilometers", 7.840486);

    TestFolder folder;
    const std::vector<PastCalculation> past{{20, {"1 + 2", "3"}}, {10, {"9 sqrt", "3"}}};
    writePast(folder.path / "past", past);
    require(readPast(folder.path / "past") == past, "What was calculated is not kept");
    folder.write("broken", "what\n5\n\t\t\nx\t1\t2\n7\t1 + 1\t2\n");
    require(readPast(folder.path / "broken").size() == 1, "What is not one of them is read");
    const std::time_t now = std::time(nullptr);
    require(dayText(now, now) == "Today" && dayText(now - 86400, now) == "Yesterday", "The days are others");
}

void calculatorWindow() {
    using morphglass::Key;
    using Mode = CalculatorController::Mode;
    TestFolder folder;
    lightmorph::Size size;
    const auto make = [&] {
        return std::make_shared<CalculatorController>(
            CalculatorActions{.resize = [&](auto, auto now) { size = now; }, .close = [] {}}, folder.path
        );
    };
    auto calculator = make();
    Hands hands{{230, 408}};
    const auto open = [&] {
        hands.scene.window->setRootViewController(CalculatorController::create(calculator));
        hands.scene.advance(0.5);
    };
    open();
    const auto shown = [&] { return textOf(calculator->calculation().shown()); };
    const auto type = [&](const std::string &text, uint32_t modifiers = 0) {
        for (const char each : text) {
            hands.scene.key(Key::Unknown, modifiers, std::string(1, each));
        }
        hands.scene.advance(0.4);
    };
    // The same with the pointer and with the keyboard.
    for (const char *name : {"7", "*", "8", "="}) {
        hands.tap(calculator->key(name));
    }
    require(shown() == "56", "The keys do not press: " + shown());
    type("+4,5");
    hands.scene.key(Key::Return);
    require(shown() == "60.5" && calculator->past().size() == 2, "The keyboard does not write: " + shown());
    hands.scene.key(Key::Delete);
    type("0");
    require(shown() == "56+4.50", "It is not written on: " + shown());
    hands.scene.key(Key::Escape);
    hands.scene.key(Key::Escape);
    require(shown() == "0", "Escape does not clear it: " + shown());

    // What was calculated comes back, and is copied and pasted.
    type("s", morphglass::ControlModifier | morphglass::Option);
    require(near(size.width, 230 + 220, 0.1), "The window does not grow for what was calculated");
    hands.tap(calculator->pastView()->rows().at(1));
    require(shown() == "56" && textOf(calculator->calculation().above()) == "7×8", "It does not come back");
    type("c", morphglass::ControlModifier);
    type("+");
    type("v", morphglass::ControlModifier);
    require(shown() == "56+56", "It is not pasted: " + shown());

    type("c", morphglass::ControlModifier | morphglass::Option);
    require(
        near(size.height, 408 + 51, 0.1) && calculator->converted() == "112,000",
        "It is not converted: " + calculator->converted()
    );

    type("2", morphglass::ControlModifier);
    require(
        calculator->mode() == Mode::Scientific && shown() == "56+56", "Another one forgets what was written"
    );
    hands.scene.window->setFrame({0, 0, 894, 408});
    hands.scene.advance(0.4);
    calculator->press("allclear");
    hands.tap(calculator->key("second"));
    hands.tap(calculator->key("log2"));
    type("8=");
    require(shown() == "3" && !calculator->key("log10"), "The second functions are not there: " + shown());

    type("3", morphglass::ControlModifier);
    hands.scene.window->setFrame({0, 0, 488, 582});
    hands.scene.advance(0.4);
    require(
        calculator->mode() == Mode::Programmer && shown() == "3" && !calculator->key("A")->isEnabled(),
        "It is not in decimal"
    );
    const auto bit =
        calculator->bits()->convertPointToView(calculator->bits()->pointOf(4), calculator->view());
    hands.press(*bit);
    require(shown() == "19", "A bit does not change: " + shown());
    type("r");
    require(shown() == "1316" && calculator->key("A")->isEnabled(), "The base does not change: " + shown());

    // It opens as it was left.
    calculator = make();
    open();
    require(
        calculator->mode() == Mode::Programmer && calculator->calculation().base() == 16 &&
            calculator->past().size() == 3,
        "It is not as it was left"
    );
}

void texts() {
    using Encoding = TextForm::Encoding;
    TestFolder folder;
    const auto file = folder.path / "one";
    const auto bytes = [&] {
        std::ifstream stream(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };

    // As each one was, once something is added.
    struct Case {
        std::string before;
        std::string text;
        TextForm form;
        std::string after;
    };

    const std::vector<Case> cases{
        {"ma\u00f1ana\n", "ma\u00f1ana\n", {}, "ma\u00f1ana\n\u00e9"},
        {"a\r\nb\r\n", "a\nb\n", {.hasReturns = true}, "a\r\nb\r\n\u00e9"},
        {"\xEF\xBB\xBFhi", "hi", {Encoding::UTF8Marked}, "\xEF\xBB\xBFhi\u00e9"},
        {"ma\xF1"
         "ana",
         "ma\u00f1ana",
         {Encoding::Western},
         "ma\xF1"
         "ana\xE9"},
        {std::string("\xFF\xFEh\0i\0", 6),
         "hi",
         {Encoding::UTF16Little},
         std::string("\xFF\xFEh\0i\0\xE9\0", 8)},
        {std::string("\xFE\xFF\0h", 4), "h", {Encoding::UTF16Big}, std::string("\xFE\xFF\0h\0\xE9", 6)},
        {"", "", {}, "\u00e9"}
    };
    for (const auto &[before, text, form, after] : cases) {
        folder.write("one", before);
        OpenedText opened = openText(file);
        require(
            opened.problem.empty() && opened.text == text && opened.form == form,
            "It is read as " + opened.text
        );
        const auto saved = saveText(file, opened.text + "\u00e9", opened.form, opened.version);
        require(saved.problem.empty() && bytes() == after, "It is not written as it was: " + text);
    }
    // What the old encoding has not.
    folder.write(
        "one",
        "ma\xF1"
        "ana"
    );
    OpenedText western = openText(file);
    require(
        saveText(file, "\u65e5", western.form, western.version).problem.empty() && bytes() == "\u65e5" &&
            western.form.encoding == Encoding::UTF8,
        "A letter is lost"
    );
    folder.write("one", std::string("ELF\0\1", 5));
    require(
        !openText(file).problem.empty() && !openText(folder.path).problem.empty(),
        "It opens what is not a text"
    );
    require(openText(folder.path / "none").isMissing, "One that is not there is");
    // Someone else wrote in it.
    folder.write("one", "mine");
    OpenedText mine = openText(file);
    std::filesystem::last_write_time(
        file, std::filesystem::file_time_type::clock::now() + std::chrono::seconds(5)
    );
    const auto refused = saveText(file, "other", mine.form, mine.version);
    require(refused.isChanged && bytes() == "mine", "It goes over what another program wrote");

    const auto drafts = folder.path / "drafts";
    {
        Draft draft(drafts);
        require(
            !draft.take() && draft.write("something long") && draft.write("short"), "A draft is not written"
        );
        require(!Draft(drafts).take(), "A draft is taken from who has it");
    }
    Draft next(drafts);
    require(next.take() == "short", "A draft is lost");
    next.remove();
    require(std::filesystem::is_empty(drafts), "A draft stays");
}

void editorWindow() {
    using morphglass::Key;
    TestFolder folder;
    folder.write("one.txt", "first\nsecond\n");
    const std::string file = folder.path / "one.txt";
    const auto bytes = [](const std::string &path) {
        std::ifstream stream(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };
    std::string name;
    std::string chosen;
    std::string opened;
    int closed = 0;
    const auto make = [&](const std::string &path) {
        return std::make_shared<EditorController>(
            path,
            EditorActions{
                .rename = [&](const std::string &now) { name = now; },
                .choose = [] {},
                .chooseNew = [&](const std::string &, const auto &done) { done(chosen); },
                .openWindow = [&](const std::string &path) { opened = path; },
                .showInFolder = [](const std::string &) {},
                .close = [&] { ++closed; }
            },
            folder.path
        );
    };
    Hands hands{{680, 540}};
    std::shared_ptr<EditorController> editor;
    const auto open = [&](const std::string &path) {
        editor = make(path);
        hands.scene.window->setRootViewController(EditorController::create(editor));
        hands.scene.advance(1);
    };
    const auto command = [&](const char *input) {
        hands.scene.key(Key::Unknown, morphglass::ControlModifier, input);
        hands.scene.advance(0.6);
    };
    const auto answer = [&](const std::string &title) {
        require(editor->isCovered(), "Nothing is asked");
        for (const auto &label : morphglass::testing::all<morphglass::Label>(hands.scene.window)) {
            if (label->text() == title) {
                hands.tap(label);
                hands.scene.advance(1);
                return;
            }
        }
        throw std::runtime_error("There is no " + title);
    };

    // It is written by itself, a moment after the last letter.
    open(file);
    require(
        name == "one.txt" && editor->text()->isFirstResponder() && !editor->isEdited(),
        "It is not ready to write"
    );
    editor->text()->insertText("new ");
    hands.key(Key::Tab);
    require(editor->isEdited() && bytes(file) == "first\nsecond\n", "It does not wait");
    hands.scene.advance(3);
    require(bytes(file) == "new \tfirst\nsecond\n" && !editor->isEdited(), "It is not saved: " + bytes(file));
    editor->revert();
    command("s");
    require(bytes(file) == "first\nsecond\n", "It does not go back to what it was");
    command("z");
    require(editor->text()->text() == "new \tfirst\nsecond\n", "Going back cannot be undone");

    // Not over what another one wrote, unless it is said.
    hands.scene.advance(3);
    folder.write("one.txt", "theirs");
    std::filesystem::last_write_time(
        file, std::filesystem::file_time_type::clock::now() + std::chrono::seconds(5)
    );
    editor->text()->insertText("mine");
    hands.scene.advance(3.5);
    require(bytes(file) == "theirs", "It goes over what another program wrote");
    answer("Take the File");
    require(editor->text()->text() == "theirs" && !editor->isEdited(), "It does not take what there is");
    command("w");
    require(closed == 1, "It does not close");

    // A new one asks, and is not lost with the program.
    open("");
    command("w");
    require(closed == 2, "An empty one asks");
    editor->text()->insertText("idea");
    command("w");
    require(closed == 2, "It closes without asking");
    answer("Cancel");
    require(editor->text()->isFirstResponder(), "The keyboard does not come back");
    hands.tap(editor->title()->button());
    hands.scene.advance(1);
    require(!editor->text()->isFirstResponder(), "Its menu does not open");
    hands.key(Key::Escape);
    hands.scene.advance(1);
    require(editor->text()->isFirstResponder(), "The keyboard does not come back from a menu");
    editor->finish();
    editor.reset();
    hands.scene.window->setRootViewController(nullptr);
    open("");
    require(editor->text()->text() == "idea", "What was written is lost");
    chosen = folder.path / "idea.txt";
    command("w");
    answer("Save");
    require(
        closed == 3 && bytes(chosen) == "idea" && std::filesystem::is_empty(folder.path / "drafts"),
        "It is not saved"
    );

    // Its place.
    open(file);
    editor->text()->insertText("my ");
    editor->duplicate();
    require(
        bytes(file) == "my theirs" && opened != file && bytes(opened) == "my theirs",
        "It is not duplicated as it is: " + opened
    );
    editor->rename("two.txt");
    const std::string second = folder.path / "two.txt";
    require(
        name == "two.txt" && editor->file() == second && !std::filesystem::exists(file), "It is not renamed"
    );
    editor->rename("idea.txt");
    require(editor->file() == second && bytes(chosen) == "idea", "It goes over another one");
    hands.scene.advance(1);
    answer("OK");
    chosen = folder.path / "moved.txt";
    editor->move();
    editor->text()->insertText("all ");
    hands.scene.advance(3);
    require(
        editor->file() == chosen && bytes(chosen) == "my all theirs" && !std::filesystem::exists(second),
        "It is not written where it went: " + editor->file() + " has " + bytes(chosen)
    );

    // What is looked for is found as it is written, and replaced.
    editor->text()->setText("one two one");
    editor->text()->setSelectedTextRange({0, 0});
    const auto &finding = editor->finding();
    command("f");
    require(finding->isOpen() && finding->field()->isFirstResponder(), "It does not look for anything");
    finding->field()->insertText("one");
    hands.scene.advance(0.4);
    hands.key(Key::Return);
    require(editor->text()->text() == "one two one" && finding->isOpen(), "Return goes to the text");
    hands.scene.key(Key::Unknown, morphglass::ControlModifier | morphglass::Option, "f");
    hands.scene.advance(0.4);
    require(finding->isReplacing() && finding->height() > 32, "It does not replace");
    finding->replacement()->insertText("six");
    finding->replace(false);
    require(editor->text()->text() == "six two one", "The first is not replaced: " + editor->text()->text());
    finding->replace(true);
    require(editor->text()->text() == "six two six", "It is not replaced: " + editor->text()->text());
    finding->field()->becomeFirstResponder();
    hands.key(Key::Escape);
    require(
        !finding->isOpen() && finding->height() == 0 && editor->text()->isFirstResponder(),
        "Escape does not close it"
    );

    // Its letters.
    editor->text()->setText("don't stop\nstraße");
    editor->text()->setSelectedTextRange({2, 0});
    editor->changeCase(LetterCase::Capitalized);
    editor->goToLine(2);
    require(editor->text()->selectedText() == "straße", "It does not go to a line");
    editor->changeCase(LetterCase::Upper);
    require(
        editor->text()->text() == "Don't stop\nSTRASSE" && editor->text()->selectedText() == "STRASSE",
        "The letters are not changed: " + editor->text()->text()
    );
    require(
        withCase("don't STOP el ñandú", LetterCase::Capitalized) == "Don't Stop El Ñandú" &&
            wordAt("one two", 3) == morphglass::TextRange{0, 3} &&
            wordAt("a , b", 2) == morphglass::TextRange{2, 0} &&
            lineOf("a\n\n😀b", 3) == morphglass::TextRange{3, 3} &&
            lineOf("a\nb\n", 9) == morphglass::TextRange{4, 0} && lineOf("ab\ncd\n", 1).length == 2,
        "A word or a line is another one"
    );
    require(
        curvedQuote('"', "") == "“" && curvedQuote('"', "a") == "”" && curvedQuote('\'', "n") == "’" &&
            curvedQuote('\'', "(") == "‘",
        "A quote goes to the other side"
    );

    // Its folder is no longer there, and the window can be closed all the same.
    std::filesystem::create_directory(folder.path / "gone");
    folder.write("gone/one.txt", "one");
    open(folder.path / "gone" / "one.txt");
    std::filesystem::remove_all(folder.path / "gone");
    editor->text()->insertText("two");
    command("w");
    require(closed == 3, "It closes without saying that it is not saved");
    answer("Don’t Save");
    require(closed == 4 && std::filesystem::is_empty(folder.path / "drafts"), "It cannot be closed");

    folder.write("picture", std::string("\0\1\2", 3));
    open(folder.path / "picture");
    require(editor->file().empty() && editor->isCovered(), "It takes what is not a text");
}

void playerWindow() {
    using lightmorph::Size;
    const Size screen{1512, 945};
    require(
        PlayerController::windowSize({960, 540}, screen) == Size{960, 540} &&
            near(PlayerController::windowSize({3840, 2160}, screen).width, 1209.6, 1) &&
            near(PlayerController::windowSize({1080, 1920}, screen).height, 889, 1) &&
            PlayerController::windowSize({160, 90}, screen).width >= 500,
        "The window of a video has another size"
    );

    Hands hands({960, 540});
    const auto media = std::make_shared<morphglass::testing::Media>();
    int closed = 0;
    const auto player = std::make_shared<PlayerController>(
        "film.mp4",
        media,
        PlayerActions{
            .resize = [](auto) {},
            .play = [](bool) {},
            .fillScreen = [](bool) {},
            .choose = [] {},
            .close = [&closed] { ++closed; }
        }
    );
    hands.scene.window->setRootViewController(player);
    hands.scene.advance(0.5);
    // What is over the video is of it too: it does not leave from under the pointer.
    for (const lightmorph::Point point :
         {lightmorph::Point{480, 270}, {480, 26}, {26, 26}, {27, 26}, {480, 26}}) {
        hands.hover(point);
        require(player->player()->showsControls(), "The controls leave with the pointer over the video");
    }
    hands.hover({}, true);
    require(!player->player()->showsControls(), "The controls stay without the pointer");
    hands.scene.key(morphglass::Key::Unknown, morphglass::ControlModifier, "w");
    require(closed == 1, "Its key does not close it");
    require(
        player->isGrip({480, 16}) && !player->isGrip({480, 270}), "Its title is not what moves the window"
    );
}

void storage() {
    const TestFolder folder;
    const std::string root = folder.path.string();
    const std::string large(3 << 20, 'x');
    folder.write("big/one.bin", large);
    folder.write("big/deep/two.bin", large);
    folder.write("big/note.txt", "a");
    folder.write("small/three.bin", large);
    std::filesystem::create_hard_link(folder.path / "small/three.bin", folder.path / "small/same.bin");
    std::filesystem::create_symlink(folder.path / "big", folder.path / "small/shortcut");
    folder.write("closed/hidden.bin", large);
    std::filesystem::permissions(folder.path / "closed", std::filesystem::perms::none);

    const auto found = scanStorage(root, {});
    std::filesystem::permissions(folder.path / "closed", std::filesystem::perms::owner_all);
    require(found.has_value(), "The folder is not measured");
    StorageTree tree{root, *found};
    const auto *big = tree.find(root + "/big");
    const auto *small = tree.find(root + "/small");
    require(big && small && big->size > 2 * large.size() - 1, "What is in the folders is not counted");
    require(tree.item.children.front().name == "big" && big->count == 3, "The largest is not the first");
    require(
        small->size < 2 * large.size() && small->count == 3,
        "A file of two names is counted twice, or a shortcut is followed"
    );
    require(
        getuid() == 0 || (tree.item.unread == 1 && tree.find(root + "/closed")->size < large.size()),
        "What cannot be read is not told"
    );
    require(!tree.find(root + "/big/note.txt") && !tree.find(root + "x/big"), "What is not there is found");

    // The folders around what changes follow it.
    const uint64_t before = tree.item.size;
    const uint64_t deep = tree.find(root + "/big/deep")->size;
    const auto kept = *tree.find(root + "/big/deep");
    tree.replace(root + "/big/deep", std::nullopt);
    require(tree.item.size == before - deep && !tree.find(root + "/big/deep"), "It is still counted");
    tree.replace(root + "/big/deep", kept);
    require(tree.item.size == before && tree.find(root + "/big/deep"), "It does not come back");

    std::stop_source stop;
    stop.request_stop();
    require(!scanStorage(root, stop.get_token()), "It goes on after it is stopped");
    require(!scanStorage(root + "/nowhere", {}), "What is not there has a size");

    // The colors stay as others go.
    const auto colors = storageColors(tree.item);
    for (const auto &slice : StorageRing::slices(tree.item, colors)) {
        uint64_t parts = 0;
        for (const uint64_t part : slice.parts) {
            parts += part;
        }
        require(!slice.color || parts == slice.size, "What is around the ring is not where it should be");
    }
    require(
        StorageRing::slices(*tree.find(root + "/big/deep"), {{"two.bin", 0}}).front().parts.empty(),
        "There is something in a file"
    );
    StorageItem less = tree.item;
    less.children.erase(less.children.begin());
    const auto after = storageColors(less, colors);
    require(!after.contains("big") && after.at("small") == colors.at("small"), "The colors change");
}

void storageWindow() {
    using morphglass::Key;
    const TestFolder folder;
    const std::string root = folder.path.string();
    const std::string large(4 << 20, 'x');
    folder.write("films/a.bin", large + large);
    folder.write("films/old/b.bin", large);
    folder.write("music/c.bin", large);
    folder.write(".settings/d.bin", large.substr(0, 2 << 20));
    folder.write("Trash/files/gone.bin", large.substr(0, 2 << 20));
    folder.write("Trash/info/gone.bin.trashinfo", "");
    Hands hands({980, 620});
    std::vector<std::string> shown;
    const auto storage = std::make_shared<StorageController>(
        StorageActions{
            .perform = [](StorageQueue, const auto &work, const auto &done) { work(), done(); },
            .post = [](const auto &work) { work(); },
            .showInFolder = [&](const std::string &path) { shown.push_back(path); },
            .cleanPackages = [] { return std::string(); },
            .close = [] {}
        },
        std::vector<StoragePlace>{
            {.title = "Home", .symbol = "house", .path = root},
            {.title = "Trash",
             .symbol = "trash",
             .path = root + "/Trash/files",
             .kind = StoragePlace::Kind::Trash}
        },
        root
    );
    hands.scene.window->setRootViewController(StorageController::create(storage));
    hands.scene.advance(1);
    const auto list = [&] { return storage->list(); };
    const auto cell = [&](size_t row) {
        return list()->list()->cellForRowAtIndexPath(morphglass::IndexPath::forItem(row, 0));
    };
    const auto alert = [&]() -> std::shared_ptr<morphglass::AlertController> {
        const auto window = hands.scene.window->rootViewController()->presentedViewController();
        return std::dynamic_pointer_cast<morphglass::AlertController>(
            window ? window : storage->presentedViewController()
        );
    };
    require(list()->count() >= 4 && !storage->button()->isEnabled(), "The folder is not shown");
    const auto hasButton = [&] { return !storage->navigationItem()->trailingItemGroups().empty(); };
    require(!hasButton(), "There is a button for nothing");
    const std::string whole = storage->ring()->size();

    // The ring and the list tell of the same.
    hands.tap(cell(0));
    require(
        list()->selected() == "films" && storage->ring()->size() != whole && storage->button()->isEnabled() &&
            hasButton(),
        "The largest is not selected"
    );
    const auto ring = storage->ring();
    const auto size = ring->bounds().size;
    // Beside the top, where the first one begins.
    const double radius = std::min(size.width, size.height - 34) / 2;
    const lightmorph::Point place{size.width / 2 + radius * 0.3, (size.height - 34) / 2 - radius * 0.55};
    require(
        ring->sliceAt(place) == "films", "The largest does not begin at the top: " + ring->sliceAt(place)
    );
    require(ring->sliceAt({size.width / 2, (size.height - 34) / 2}).empty(), "The middle is of one of them");
    const auto point = ring->convertPointToView(place, hands.scene.window);
    require(point.has_value(), "The ring is not in the window");
    // It is selected, so a press goes in.
    hands.press(*point);
    hands.scene.advance(0.6);
    require(storage->path() == root + "/films", "A press on the ring does not go in: " + storage->path());
    hands.tap(cell(0));
    hands.key(Key::Left);
    require(storage->path() == root && list()->selected() == "films", "The arrow does not go out");
    hands.scene.key(Key::Right);
    hands.scene.advance(0.6);
    require(storage->path() == root + "/films", "The arrow does not go in");
    storage->goBack();
    hands.scene.advance(0.6);
    require(storage->path() == root, "It does not go back");

    // Two presses go in too.
    hands.press(hands.scene.centerOf(cell(0)));
    hands.press(hands.scene.centerOf(cell(0)));
    hands.scene.advance(0.6);
    require(storage->path() == root + "/films", "Two presses do not go in");
    storage->leave();
    hands.scene.advance(0.6);

    // From the list to the ring, what is under the pointer is told, and the arrow of a row goes in.
    const auto told = [&] { return storage->ring()->size(); };
    list()->select("");
    hands.hover(hands.scene.centerOf(cell(1)));
    const std::string second = told();
    hands.hover(*point);
    require(second != whole && told() != second && told() != whole, "The ring does not tell what is under");
    const auto row = cell(0)->bounds().size;
    const auto arrow = cell(0)->convertPointToView({row.width - 26, 4}, hands.scene.window);
    require(arrow.has_value(), "The row is not in the window");
    hands.press(*arrow);
    hands.scene.advance(0.6);
    require(storage->path() == root + "/films", "The arrow of the row does not go in");
    // The keyboard goes on from there.
    hands.key(Key::Left);
    require(storage->path() == root, "The keyboard is not in the list");

    // What programs keep is asked about, and the trash is not put in itself.
    list()->select(".settings");
    hands.key(Key::Delete);
    require(alert() != nullptr && std::filesystem::exists(folder.path / ".settings"), "It does not ask");
    alert()->dismiss();
    hands.scene.advance(0.6);
    list()->select("Trash");
    require(!storage->button()->isEnabled(), "The trash can be thrown away");

    // Emptying asks, and then leaves nothing.
    hands.tap(storage->places()->row(1));
    hands.scene.advance(0.6);
    require(list()->count() == 1 && storage->button()->isEnabled(), "The trash is not shown");
    storage->trashSelected();
    hands.tap(storage->button()->view());
    require(alert() && std::filesystem::exists(folder.path / "Trash/files/gone.bin"), "It does not ask");
    hands.scene.advance(1);
    for (const auto &label : morphglass::testing::all<morphglass::Label>(alert()->view())) {
        if (label->text() == "Empty Trash") {
            hands.tap(label);
            break;
        }
    }
    hands.scene.advance(1);
    require(
        !std::filesystem::exists(folder.path / "Trash/files/gone.bin") &&
            !std::filesystem::exists(folder.path / "Trash/info/gone.bin.trashinfo") &&
            std::filesystem::exists(folder.path / "music/c.bin"),
        "The trash is not empty, or something else is gone"
    );
    require(storage->ring()->size() == "Empty" && !storage->button()->isEnabled(), "It is not told");
}

// Unit and integration tests for the out-of-process declarative plugin system.
// Of a plugin: what its manifest offers, what it says that is in them, and their presses.
void pluginWidgets(const std::filesystem::path &temp) {
    namespace fs = std::filesystem;
    using morphglass::WidgetFamily;
    const fs::path folder = temp / "widgets" / "weather";
    fs::create_directories(folder);
    std::ofstream(folder / "run.sh") << "#!/bin/sh\n";
    chmod((folder / "run.sh").c_str(), 0755);
    std::ofstream(folder / "plugin.json") <<
        R"({"apiVersion":1,"id":"weather","name":"Weather","exec":"run.sh","widgets":[)"
        R"({"id":"now","name":"Now","families":["medium","small","huge"],"shellAction":"activity"},)"
        R"({"id":"now","name":"Again"},{"id":"Bad Id","name":"Bad"},{"id":"nameless"}]})";
    const auto manifest = parsePluginManifest(folder / "plugin.json");
    require(
        manifest && manifest->widgets.size() == 1 &&
            manifest->widgets[0].families == std::vector{WidgetFamily::Small, WidgetFamily::Medium},
        "The widgets of a manifest are not read, or a wrong one is"
    );
    PluginItem item{.manifest = *manifest};
    require(
        parsePluginUpdate(
            R"({"widgets":{"other":{},"now":{"small":{"kind":"column","background":["#101010","#4080ff"],"children":[)"
            R"({"kind":"text","value":"39°","size":40},{"kind":"ring","value":7,"symbol":"cpu"},{"kind":"nothing"},)"
            R"({"kind":"image","file":"../../../secret.png"},{"kind":"chart","values":[1,2,"x",3]},)"
            R"({"kind":"button","id":"next","value":"a\nb","title":"Next"}]}}}})",
            item
        ) && item.widgets.size() == 1 && !item.visible,
        "What is in a widget is not read"
    );
    const PluginPress some{"weather", "next", "a b", "activity"};
    require(pressOf(lineOf(some)) == some && !pressOf("display"), "A press does not get to the shell");

    std::vector<PluginPress> pressed;
    const auto all = PluginWidgets::create([&](const PluginPress &press) { pressed.push_back(press); });
    require(all->setPlugins({*manifest}) && !all->setPlugins({*manifest}), "It tells of no change");
    const std::string kind = PluginWidgets::kindOf(*manifest, manifest->widgets[0]);
    keepDesktopWidgets({{"1", kind, WidgetFamily::Small, {24, 62}}}, "eDP-1", temp);
    require(keptDesktopWidgets("eDP-1", temp)[0].kind == kind, "The name of one cannot be kept");

    Hands hands({1440, 900});
    const auto board = morphglass::WidgetBoard::create(
        centerWidgets([] { return std::vector<Charge>{}; }, all.get()), {{"1", kind, WidgetFamily::Small, {24, 62}}}
    );
    hands.scene.root->view()->addSubview(board);
    board->setFrame({0, 0, 1440, 900});
    hands.scene.advance(1);
    const auto shows = [&](const std::string &text) {
        const auto labels = morphglass::testing::all<morphglass::Label>(board);
        return std::ranges::any_of(labels, [&](const auto &each) { return each->text() == text; });
    };
    require(!shows("39°"), "It shows what nobody said");
    all->setContent(kind, item.widgets["now"]);
    hands.scene.advance(1);
    require(shows("39°"), "It does not show what the plugin says");
    const auto views = morphglass::testing::all<PluginWidgetView>(board);
    const auto button = morphglass::testing::all<morphglass::Button>(views.at(0)).at(0);
    const auto size = button->bounds().size;
    const auto middle = button->convertPointToView({size.width / 2, size.height / 2}, hands.scene.root->view());
    require(middle && size.width > 20, "Its button has no room");
    hands.press(*middle);
    hands.scene.advance(1);
    require(pressed == std::vector{PluginPress{"weather", "next", "a b", ""}}, "Its button tells nobody");
    all->press(kind);
    require(
        pressed.size() == 2 && pressed[1] == PluginPress{"weather", "widget", "now", "activity"},
        "A press of it tells nobody"
    );
    std::string deep;
    for (int each = 0; each < 400; ++each) {
        deep += R"({"kind":"column","children":[)";
    }
    for (const auto &wrong : {deep, std::string("[1"), std::string("{}"), std::string(R"({"small":{"kind":"ring"}})")}) {
        all->setContent(kind, wrong);
        hands.scene.advance(0.1);
    }
}

void plugins() {
    namespace fs = std::filesystem;
    const fs::path temp = fs::temp_directory_path() / ("dewmorph-plugin-tests-" + std::to_string(getpid()));
    std::error_code ec;
    fs::remove_all(temp, ec);
    const fs::path userDir = temp / "user";
    const fs::path sysDir = temp / "sys";
    fs::create_directories(userDir / "demo");
    fs::create_directories(sysDir / "demo");
    fs::create_directories(sysDir / "bad-api");
    fs::create_directories(sysDir / "traversal");

    const auto writeExec = [](const fs::path &file, const std::string &body) {
        std::ofstream out(file);
        out << body;
        out.close();
        chmod(file.c_str(), 0755);
    };
    const auto writeFile = [](const fs::path &file, const std::string &body) {
        std::ofstream out(file);
        out << body;
    };

    // Priority override: user "demo" shadows system "demo".
    writeExec(userDir / "demo" / "run.sh", "#!/bin/sh\necho '{\"visible\":true,\"segments\":[{\"kind\":\"text\",\"value\":\"USER\"}]}'\n");
    writeFile(
        userDir / "demo" / "plugin.json",
        R"({"apiVersion":1,"id":"demo","name":"Demo User","exec":"run.sh","mode":"poll","intervalMs":500})"
    );
    writeExec(sysDir / "demo" / "run.sh", "#!/bin/sh\necho '{\"visible\":true,\"segments\":[{\"kind\":\"text\",\"value\":\"SYS\"}]}'\n");
    writeFile(
        sysDir / "demo" / "plugin.json",
        R"({"apiVersion":1,"id":"demo","name":"Demo System","exec":"run.sh","mode":"poll","intervalMs":500})"
    );
    // Mismatched API version must be rejected.
    writeExec(sysDir / "bad-api" / "run.sh", "#!/bin/sh\nexit 0\n");
    writeFile(
        sysDir / "bad-api" / "plugin.json",
        R"({"apiVersion":99,"id":"bad-api","name":"Bad","exec":"run.sh"})"
    );
    // Path traversal escaping plugin directory must be rejected.
    writeFile(
        sysDir / "traversal" / "plugin.json",
        R"({"apiVersion":1,"id":"traversal","name":"Bad","exec":"../demo/run.sh"})"
    );

    const auto discovered = discoverPlugins({userDir, sysDir});
    require(discovered.size() == 1, "Expected 1 valid deduplicated plugin");
    require(
        discovered.front().id == "demo" && discovered.front().name == "Demo User",
        "User plugin must shadow system plugin"
    );

    // Settings with pages, and what is not kept goes to the program itself.
    fs::create_directories(temp / "more" / "keys");
    writeExec(
        temp / "more" / "keys" / "run.sh",
        "#!/bin/sh\n[ \"$1 $2\" = '--setting one.key' ] || { echo 'Not known'; exit 1; }\nread text\necho \"Saved $text\"\n"
    );
    writeFile(
        temp / "more" / "keys" / "plugin.json",
        R"({"apiVersion":1,"id":"keys","name":"Keys","exec":"run.sh","settings":[)"
        R"({"kind":"title","id":"t","title":"Providers"},)"
        R"({"kind":"page","id":"one.page","title":"One","settings":[)"
        R"({"kind":"switch","id":"one","title":"Show","default":false},)"
        R"({"kind":"secret","id":"one.key","title":"API key"}]},)"
        R"({"kind":"secret","id":"../bad","title":"Bad"}]})"
    );
    const auto withKeys = discoverPlugins({temp / "more"});
    require(withKeys.size() == 1 && withKeys[0].settings.size() == 4, "the settings of a page are not read");
    require(
        withKeys[0].settings[0].page.empty() && withKeys[0].settings[2].page == "one.page" &&
            withKeys[0].settings[3].page == "one.page",
        "the settings are not in their page"
    );
    const auto kept = tellPlugin(withKeys[0], "one.key", "a b");
    require(kept.isDone && kept.text == "Saved a b", "a secret does not get to the plugin: " + kept.text);
    const auto refused = tellPlugin(withKeys[0], "other", "");
    require(!refused.isDone && refused.text == "Not known", "a failure of the plugin is not told");

    // Payload parser: all segment kinds, tones, hex RGB, menu rows, shellAction.
    PluginItem parsed{.number = 1, .manifest = discovered.front()};
    const std::string payload =
        R"({"visible":true,"accessibility":"Stats","segments":[)"
        R"({"kind":"stacked","label":"CPU","value":"19%","tone":"default","minWidth":28},)"
        R"({"kind":"stacked","label":"GPU","value":"96%","tone":"red","minWidth":28},)"
        R"({"kind":"pair","top":"↑155 kB/s","bottom":"↓3.4 MB/s","minWidth":62},)"
        R"({"kind":"text","value":"OK","tone":"#00ff88"},)"
        R"({"kind":"symbol","name":"cpu","tone":"blue"},)"
        R"({"kind":"meter","progress":0.75,"tone":"green","minWidth":32})"
        R"(],"menu":[{"title":"","rows":[)"
        R"({"kind":"title","id":"t","title":"System Monitor","value":"1h"},)"
        R"({"kind":"property","id":"cpu","title":"Processor","value":"19%"},)"
        R"({"kind":"choice","id":"refresh","title":"Refresh"},)"
        R"({"kind":"choice","id":"act","title":"Open Activity Monitor","icon":"chart.bar.fill","shellAction":"activity"})"
        R"(]}]})";
    require(parsePluginUpdate(payload, parsed), "Valid NDJSON payload failed to parse");
    require(parsed.visible && parsed.accessibility == "Stats", "Visibility/accessibility mismatch");
    pluginWidgets(temp);
    require(parsed.segments.size() == 6, "Expected 6 parsed segments");
    require(parsed.segments[1].valueColor.tone == PluginTone::Red, "GPU tone should be red");
    require(
        parsed.segments[2].kind == SegmentKind::Pair && parsed.segments[2].label == "↑155 kB/s",
        "Pair segment mismatch"
    );
    require(parsed.segments[3].valueColor.rgb == 0x00ff88u, "Hex RGB color failed to parse");
    require(parsed.segments[5].progress > 0.7 && parsed.segments[5].progress < 0.8, "Meter progress mismatch");
    require(parsed.menu.size() == 1 && parsed.menu[0].rows.size() == 4, "Menu rows mismatch");
    require(parsed.menu[0].rows[3].shellAction == "activity", "shellAction mismatch");

    // Malformed & oversized inputs rejected safely.
    require(!parsePluginUpdate("{bad json", parsed), "Malformed JSON must fail");
    require(!parsePluginUpdate(std::string(300 * 1024, ' '), parsed), "Oversized line must fail");

    // PluginView layout.
    auto pv = PluginView::create();
    pv->setSegments(parsed.segments);
    const auto sz = pv->sizeThatFits({500, 24});
    require(
        sz.width >= 28 + 28 + 62 + 32 + 4 * PluginView::segmentGap,
        "PluginView width smaller than minWidths + gaps"
    );
    require(near(sz.height, PluginView::viewHeight), "PluginView height mismatch");

    // StatusBar integration: popover open/close, invoke, edit-mode drag-out disable.
    Desktop desktop;
    desktop.show();
    StatusBar &status = desktop.status();
    status.setPlugins({parsed});
    desktop.scene.advance();
    const auto pMenu =
        static_cast<StatusBar::Menu>(static_cast<uint32_t>(StatusBar::Menu::Plugin) + parsed.number);
    const auto pButton = status.icon(pMenu);
    require(!pButton->isHidden(), "Plugin button should be visible");
    require(
        desktop.scene.centerOf(pButton).x < desktop.scene.centerOf(status.icon(StatusBar::Menu::Clock)).x,
        "Plugin should appear to the left of Clock by default"
    );

    desktop.pluginEvents.clear();
    desktop.tap(pButton);
    desktop.requireMenu(pMenu, "after plugin button is pressed");
    require(
        desktop.pluginEvents == std::vector<std::string>{"popover-open demo"},
        "Expected popover-open event, got: " + desktop.asked
    );
    require(status.menu()->rows().size() == 4, "Plugin popover should render 4 rows");

    desktop.pluginEvents.clear();
    desktop.tap(status.menu()->cell("refresh"));
    desktop.scene.advance(0.6);
    require(
        desktop.pluginEvents == std::vector<std::string>{"plugin-invoke demo refresh", "popover-close demo"},
        "Expected plugin-invoke then popover-close, got: " + desktop.asked
    );

    // Edit-mode drag-out disables plugin (hover first, as with a real mouse pointer).
    status.open({});
    desktop.scene.advance(0.6);
    status.editControls();
    desktop.scene.advance(0.6);
    const auto start = desktop.scene.centerOf(pButton);
    desktop.hover(start);
    desktop.pluginEvents.clear();
    desktop.scene.drag(start, {start.x, start.y + 80});
    desktop.scene.advance(0.8);
    require(
        desktop.pluginEvents == std::vector<std::string>{"plugin-disable demo"},
        "Dragging plugin out should disable it, got: " + desktop.asked
    );

    // What its author lets the user choose. What cannot be is left out.
    writeFile(
        sysDir / "demo" / "plugin.json",
        R"({"apiVersion":1,"id":"demo","name":"Demo","exec":"run.sh","settings":[)"
        R"({"kind":"switch","id":"small","title":"Small","default":true},)"
        R"({"kind":"popup","id":"every","title":"Every","default":"9",)"
        R"("options":[{"value":"1 s","title":"One"},{"value":"2 s"}]},)"
        R"({"kind":"popup","id":"none","title":"None","options":[]},)"
        R"({"kind":"switch","id":"small","title":"Twice"},{"kind":"switch","id":"a b","title":"Bad"}]})"
    );
    const auto chosen = parsePluginManifest(sysDir / "demo" / "plugin.json");
    require(
        chosen && chosen->settings.size() == 2 && chosen->settings[0].value == "on" &&
            chosen->settings[1].value == "1 s" && chosen->settings[1].options[1].title == "2 s",
        "The settings of a plugin are not read"
    );
    require(
        chosen->valid({{"small", "off"}, {"every", "3 s"}, {"other", "on"}}) == PluginValues{{"small", "off"}},
        "A setting can be what it cannot"
    );

    // ShellSettings persistence round-trip.
    const fs::path keptDir = temp / "kept";
    ShellSettings beforeSettings;
    ShellSettings afterSettings;
    afterSettings.plugins["system-stats"] = false;
    afterSettings.plugins["custom-net"] = true;
    afterSettings.pluginValues["demo"] = {{"small", "off"}, {"every", "2 s"}};
    keep(afterSettings, beforeSettings, keptDir);
    const auto reloaded = keptShellSettings(keptDir);
    require(
        reloaded.plugins.size() == 2 && reloaded.plugins.at("system-stats") == false &&
            reloaded.plugins.at("custom-net") == true,
        "ShellSettings plugin overrides round-trip failed"
    );
    require(
        reloaded.pluginValues == afterSettings.pluginValues &&
            pluginValue(*chosen, chosen->settings[1], reloaded) == "2 s" &&
            pluginValue(*chosen, chosen->settings[1], {}) == "1 s",
        "What was chosen of a plugin is not kept"
    );

    // One that is told of a setting, and that has another chosen in its own menu.
    {
        const fs::path root = temp / "told";
        fs::create_directories(root / "t");
        writeExec(
            root / "t" / "t.sh",
            "#!/bin/sh\n"
            "while IFS= read -r line; do\n"
            "  printf '%s\\n' \"$line\" >> heard\n"
            "  case $line in *action*) echo '{\"settings\":{\"small\":\"on\",\"no\":\"x\"},\"visible\":true}';; esac\n"
            "done\n"
        );
        writeFile(
            root / "t" / "plugin.json",
            R"({"apiVersion":1,"id":"t","name":"Told","exec":"t.sh",)"
            R"("settings":[{"kind":"switch","id":"small","title":"Small"}]})"
        );
        std::mutex lock;
        std::vector<PluginItem> last;
        PluginService service(
            [&](const auto &items) {
                const std::scoped_lock guard(lock);
                last = items;
            },
            {root}
        );
        service.setValues({{"t", {{"small", "off"}, {"other", "on"}}}});
        service.setEnabledOverrides({});
        const auto heard = [&] {
            std::ifstream file(root / "t" / "heard");
            return std::string(std::istreambuf_iterator<char>(file), {});
        };
        const auto waitFor = [](const auto &isDone) {
            for (int turn = 0; turn < 200 && !isDone(); ++turn) {
                g_main_context_iteration(nullptr, FALSE);
                g_usleep(10000);
            }
            return isDone();
        };
        const std::string told = "{\"event\":\"setting\",\"id\":\"small\",\"value\":\"off\"}\n";
        require(waitFor([&] { return heard() == told; }), "A plugin is not told what was chosen: " + heard());
        service.sendAction("t", "turn");
        waitFor([&] {
            SDL_PumpEvents();
            const std::scoped_lock guard(lock);
            return !last.empty() && last[0].changes == 1;
        });
        {
            const std::scoped_lock guard(lock);
            require(
                !last.empty() && last[0].changes == 1 && last[0].values == PluginValues{{"small", "on"}},
                "What is chosen in its menu is not known"
            );
        }
        // It knows that already.
        const std::string before = heard();
        service.setValues({{"t", {{"small", "on"}}}});
        g_usleep(150000);
        require(heard() == before, "It is told of what it said itself");
    }

    // One that the user brings.
    {
        const fs::path folder = temp / "data" / "plugins";
        const fs::path made = temp / "made" / "brought";
        fs::create_directories(made);
        writeExec(made / "run.sh", "#!/bin/sh\n");
        writeFile(
            made / "plugin.json",
            R"({"apiVersion":1,"id":"brought.one","name":"Brought","version":"2","exec":"run.sh"})"
        );
        FileTask task;
        const auto uri = [](const fs::path &path) { return "file://" + path.string(); };
        require(compressFiles({uri(made)}, task).problem.empty(), "The archive is not made");
        const fs::path archive = temp / "made" / "brought.zip";
        require(fs::exists(archive), "There is no archive");
        const auto offer = openPlugin(archive, folder);
        require(offer.manifest && offer.manifest->id == "brought.one", "It is not seen: " + offer.problem);
        require(discoverPlugins({folder}).empty(), "It is there before the user says so");
        require(installPlugin(*offer.manifest, folder).empty(), "It is not installed");
        const auto there = discoverPlugins({folder});
        require(
            there.size() == 1 && isOfUser(there[0], folder) && !isOfUser(*chosen, folder) &&
                !fs::exists(temp / "data" / "plugin-offer"),
            "It is not in its place"
        );
        fs::create_directories(folder / "taken");
        auto other = *openPlugin(archive, folder).manifest;
        other.id = "taken";
        require(
            !installPlugin(other, folder).empty() && fs::exists(folder / "taken"),
            "It takes the place of something else"
        );
        writeFile(temp / "made" / "no.zip", "nothing");
        require(!openPlugin(temp / "made" / "no.zip", folder).problem.empty(), "Anything is a plugin");
    }

    // Stream plugin smoke test via PluginService (spawn, sendAction, clean teardown).
    const fs::path streamDir = temp / "stream-root";
    fs::create_directories(streamDir / "s");
    writeExec(
        streamDir / "s" / "stream.sh",
        "#!/bin/sh\n"
        "echo '{\"visible\":true,\"segments\":[{\"kind\":\"stacked\",\"label\":\"TEST\",\"value\":\"42%\"}]}'\n"
        "while IFS= read -r line; do\n"
        "  echo '{\"visible\":true,\"segments\":[{\"kind\":\"stacked\",\"label\":\"TEST\",\"value\":\"99%\"}]}'\n"
        "done\n"
    );
    writeFile(
        streamDir / "s" / "plugin.json",
        R"({"apiVersion":1,"id":"s","name":"Stream Test","exec":"stream.sh","mode":"stream"})"
    );
    {
        PluginService service([](const std::vector<PluginItem> &) {}, {streamDir});
        service.setEnabledOverrides({});
        g_usleep(120000);
        service.sendAction("s", "ping");
        g_usleep(80000);
    }

    // Verify bundled system-stats plugin binary emits valid parseable NDJSON.
    const fs::path selfExe = fs::read_symlink("/proc/self/exe", ec);
    const fs::path statsBin = selfExe.parent_path() / "plugins" / "system-stats" / "dewmorph-plugin-stats";
    if (!ec && fs::exists(statsBin, ec)) {
        const std::string cmd = "'" + statsBin.string() + "' --once";
        if (FILE *pipe = popen(cmd.c_str(), "r")) {
            std::string line;
            std::array<char, 1024> buf{};
            while (const size_t got = std::fread(buf.data(), 1, buf.size(), pipe)) {
                line.append(buf.data(), got);
            }
            const int statusCode = pclose(pipe);
            while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
                line.pop_back();
            }
            require(statusCode == 0, "dewmorph-plugin-stats --once exited with error");
            PluginItem statsItem{.number = 2};
            require(parsePluginUpdate(line, statsItem), "Failed to parse live system-stats JSON: " + line);
            require(statsItem.visible && statsItem.segments.size() >= 3, "system-stats missing core segments");
            require(
                statsItem.segments[0].label == "CPU" && statsItem.segments[1].label == "MEM",
                "system-stats first segments should be CPU and MEM"
            );
            require(!statsItem.menu.empty(), "system-stats missing popover menu");
        }
    }

    // A menu with views of its own, whose parts are pressed.
    {
        PluginItem own{.number = 7};
        own.manifest.id = "own";
        own.manifest.name = "Own";
        const auto said = [](const std::string &tab, int lines) {
            std::string more;
            for (int index = 0; index < lines; ++index) {
                more += R"(,{"kind":"text","value":"line"})";
            }
            return R"({"visible":true,"segments":[{"kind":"image","svg":"<svg xmlns='http://www.w3.org/2000/svg' )"
                   R"(viewBox='0 0 9 9'><rect width='9' height='9'/></svg>"}],"menu":[{"id":"tabs","rows":[)"
                   R"({"kind":"view","id":"tabs","content":{"kind":"column","children":[{"kind":"text","value":")" +
                   tab + R"(","press":"tab","pressValue":"two","padding":4,"background":"accent","radius":6},)"
                   R"({"kind":"bar","value":0.5,"width":200,"marks":[{"value":0.2},{"value":0.7,"tone":"red"}]})" +
                   more + R"(]}}]},{"id":"last","rows":[{"kind":"choice","id":"settings","title":"Settings…",)"
                   R"("shellAction":"plugin-settings"}]}]})";
        };
        require(parsePluginUpdate(said("one", 0), own), "a menu with a view is not understood");
        require(own.segments.size() == 1 && own.segments[0].kind == SegmentKind::Image, "the image of the bar is lost");
        status.open({});
        desktop.scene.advance(0.6);
        status.setPlugins({parsed, own});
        desktop.scene.advance();
        const auto ownMenu =
            static_cast<StatusBar::Menu>(static_cast<uint32_t>(StatusBar::Menu::Plugin) + own.number);
        desktop.tap(status.icon(ownMenu));
        desktop.requireMenu(ownMenu, "after the icon of a plugin with views is pressed");
        const auto cell = status.menu()->cell("tabs");
        require(cell != nullptr, "the view is not in the menu");
        const double before = cell->frame().size.height;
        const auto buttons = morphglass::testing::all<morphglass::Button>(cell);
        require(buttons.size() == 1, "a part with a press is not a button");
        desktop.pluginEvents.clear();
        desktop.tap(buttons[0]);
        desktop.scene.advance(0.2);
        require(
            desktop.pluginEvents == std::vector<std::string>{"plugin-invoke own tab two"},
            "the press of a part is not told"
        );
        desktop.requireMenu(ownMenu, "after a part of it is pressed");
        require(parsePluginUpdate(said("two", 4), own), "another view is not understood");
        status.setPlugins({parsed, own});
        desktop.scene.advance(0.5);
        require(
            status.menu()->cell("tabs")->frame().size.height > before + 40, "the row does not grow with its view"
        );
        status.open({});
        desktop.scene.advance(0.6);
        status.setPlugins({parsed});
    }

    // Verify bundled awake plugin binary emits valid v1.1 NDJSON (header, segmented, switches, footer).
    const fs::path awakeBin = selfExe.parent_path() / "plugins" / "awake" / "dewmorph-plugin-awake";
    if (!ec && fs::exists(awakeBin, ec)) {
        const std::string cmd = "'" + awakeBin.string() + "' --once";
        if (FILE *pipe = popen(cmd.c_str(), "r")) {
            std::string line;
            std::array<char, 1024> buf{};
            while (const size_t got = std::fread(buf.data(), 1, buf.size(), pipe)) {
                line.append(buf.data(), got);
            }
            const int statusCode = pclose(pipe);
            while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
                line.pop_back();
            }
            require(statusCode == 0, "dewmorph-plugin-awake --once exited with error");
            PluginItem awakeItem{.number = 3};
            awakeItem.manifest.id = "awake";
            awakeItem.manifest.name = "Awake";
            awakeItem.manifest.mode = PluginMode::Stream;
            require(parsePluginUpdate(line, awakeItem), "Failed to parse live awake JSON: " + line);
            require(
                awakeItem.segments.size() == 1 && awakeItem.segments[0].kind == SegmentKind::Symbol &&
                    awakeItem.segments[0].value == "awake.laptop.idle",
                "awake idle symbol segment mismatch"
            );
            require(awakeItem.menu.size() == 4, "awake popover should have its name, segmented, controls and settings");
            require(
                awakeItem.menu[0].rows[0].kind == PluginMenuRow::Kind::Title && awakeItem.menu[0].rows[0].hasSwitch &&
                    !awakeItem.menu[0].rows[0].isOn,
                "awake row 0 must be its name with a switch"
            );
            require(
                awakeItem.menu[1].rows[0].kind == PluginMenuRow::Kind::Segmented &&
                    awakeItem.menu[1].rows[0].options.size() == 7,
                "awake segmented picker must have 7 durations"
            );
            require(
                awakeItem.menu.back().rows[0].shellAction == "plugin-settings", "awake last row must open its settings"
            );
            require(line.find("#FF") == std::string::npos, "awake has the color of the system: " + line);
            // Exit edit mode from the drag-out test above, then verify Awake popover mounts cleanly.
            status.open({});
            desktop.scene.advance(0.6);
            status.setPlugins({parsed, awakeItem});
            desktop.scene.advance();
            const auto awakeMenu =
                static_cast<StatusBar::Menu>(static_cast<uint32_t>(StatusBar::Menu::Plugin) + awakeItem.number);
            const auto awakePluginViews = morphglass::testing::all<PluginView>(status.icon(awakeMenu));
            require(awakePluginViews.size() == 1, "awake PluginView missing");
            const auto idleImages = morphglass::testing::all<morphglass::ImageView>(awakePluginViews[0]);
            require(idleImages.size() == 1 && idleImages[0]->image() != nullptr, "awake icon image missing");
            const auto idleImage = idleImages[0]->image();

            desktop.hover(desktop.scene.centerOf(status.icon(awakeMenu)));
            desktop.tap(status.icon(awakeMenu));
            desktop.requireMenu(awakeMenu, "after awake icon is pressed");

            // Its switch starts a session, and the menu stays.
            const auto nameCell = status.menu()->cell("toggle-session");
            require(nameCell != nullptr, "awake name missing");
            const auto nameSwitches = morphglass::testing::all<morphglass::Switch>(nameCell);
            require(nameSwitches.size() == 1 && !nameSwitches[0]->isOn(), "awake switch missing");
            desktop.pluginEvents.clear();
            desktop.tap(nameSwitches[0]);
            desktop.scene.advance(0.2);
            require(
                desktop.pluginEvents == std::vector<std::string>{"plugin-invoke awake toggle-session on"},
                "Expected the switch to invoke toggle-session, got " +
                    (desktop.pluginEvents.empty() ? "nothing" : desktop.pluginEvents.front())
            );
            desktop.requireMenu(awakeMenu, "popover should stay open after its switch");

            // Verify SegmentedControl has 7 duration segments.
            const auto segCell = status.menu()->cell("duration");
            require(segCell != nullptr, "awake duration cell missing");
            const auto segControls = morphglass::testing::all<morphglass::SegmentedControl>(segCell);
            require(
                segControls.size() == 1 && segControls[0]->numberOfSegments() == 7,
                "awake duration SegmentedControl should have 7 segments"
            );

            // End-to-end PluginService stream test with synthetic AC root (no D-Bus needed in sandbox).
            const fs::path fakeRoot = temp / "awake-root";
            fs::create_directories(fakeRoot / "sys/class/power_supply/AC");
            writeFile(fakeRoot / "sys/class/power_supply/AC/type", "Mains\n");
            writeFile(fakeRoot / "sys/class/power_supply/AC/online", "1\n");
            const fs::path awakePluginDir = temp / "awake-plugin-root";
            fs::create_directories(awakePluginDir / "awake");
            writeExec(
                awakePluginDir / "awake" / "run.sh",
                "#!/bin/sh\nexport XDG_STATE_HOME='" + (temp / "state").string() + "'\nexec '" +
                    awakeBin.string() + "' --root '" + fakeRoot.string() + "'\n"
            );
            writeFile(
                awakePluginDir / "awake" / "plugin.json",
                R"({"apiVersion":1,"id":"awake","name":"Awake","exec":"run.sh","mode":"stream"})"
            );
            std::vector<PluginItem> published;
            PluginItem activeAwakeItem;
            bool gotIdle = false;
            bool gotActive = false;
            {
                PluginService service(
                    [&](const std::vector<PluginItem> &items) {
                        published = items;
                        for (const auto &it : items) {
                            if (it.manifest.id == "awake" && !it.segments.empty()) {
                                if (it.segments[0].value == "awake.laptop.idle") {
                                    gotIdle = true;
                                } else if (it.segments[0].value == "awake.laptop.active") {
                                    gotActive = true;
                                    activeAwakeItem = it;
                                }
                            }
                        }
                    },
                    {awakePluginDir}
                );
                service.setEnabledOverrides({});
                for (int tries = 0; !gotIdle && tries < 200; ++tries) {
                    SDL_PumpEvents();
                    g_usleep(10'000);
                }
                require(gotIdle, "PluginService did not publish awake.laptop.idle");
                service.sendAction("awake", "toggle-session", "");
                for (int tries = 0; !gotActive && tries < 200; ++tries) {
                    SDL_PumpEvents();
                    g_usleep(10'000);
                }
                require(gotActive, "PluginService did not publish awake.laptop.active after toggle-session");
                require(
                    !activeAwakeItem.menu.empty() && !activeAwakeItem.menu[0].rows.empty() &&
                        activeAwakeItem.menu[0].rows[0].isOn &&
                        activeAwakeItem.menu[0].rows[0].detail.ends_with("\nClosed-lid mode on"),
                    "Active awake state mismatch: " + activeAwakeItem.menu[0].rows[0].detail
                );
            }

            // Feed active state into StatusBar while popover is open and verify icon rasterizes filled!
            activeAwakeItem.number = awakeItem.number;
            status.setPlugins({parsed, activeAwakeItem});
            desktop.scene.advance(0.2);
            const auto activeImages = morphglass::testing::all<morphglass::ImageView>(awakePluginViews[0]);
            require(activeImages.size() == 1 && activeImages[0]->image() != nullptr, "active icon image missing");
            const auto activeImage = activeImages[0]->image();
            require(activeImage != idleImage, "awake icon ImageView did not swap to awake.laptop.active");

            const auto countFilled = [](const std::shared_ptr<const morphglass::Image> &img) {
                const auto src = img->source();
                const auto sz = src->pixelSize();
                const size_t w = static_cast<size_t>(std::ceil(sz.width));
                const size_t h = static_cast<size_t>(std::ceil(sz.height));
                std::vector<uint8_t> pixels;
                require(src->rasterize(w, h, sz, pixels), "Failed to rasterize awake symbol");
                size_t filled = 0;
                for (size_t i = 3; i < pixels.size(); i += 4) {
                    if (pixels[i] > 128) {
                        ++filled;
                    }
                }
                return filled;
            };
            const size_t idleFilled = countFilled(idleImage);
            const size_t activeFilled = countFilled(activeImage);
            require(
                idleFilled > 0 && activeFilled > idleFilled * 1.25,
                "awake.laptop.active must be significantly more filled than idle (idle=" +
                    std::to_string(idleFilled) + " active=" + std::to_string(activeFilled) + ")"
            );

            // The open menu changed in place.
            const auto onSwitches =
                morphglass::testing::all<morphglass::Switch>(status.menu()->cell("toggle-session"));
            require(onSwitches.size() == 1 && onSwitches[0]->isOn(), "Open awake switch did not turn on");
            const auto stateCell = status.menu()->cell("title 2");
            require(stateCell != nullptr, "Open awake menu does not say that the lid may be closed");

            // Its height follows its rows, with what Awake really says,
            // on a full-height desktop surface (matching LayerWindow::setTall(true) on Wayland).
            {
                Desktop tall(1512, 900);
                tall.show();
                StatusBar &tallStatus = tall.status();
                tallStatus.setPlugins({parsed, awakeItem});
                tall.scene.advance();
                tall.hover(tall.scene.centerOf(tallStatus.icon(awakeMenu)));
                tall.tap(tallStatus.icon(awakeMenu));
                tall.requireMenu(awakeMenu, "after awake icon is pressed on tall desktop");

                std::vector<PluginItem> history;
                PluginItem latest;
                bool hasLatest = false;
                auto waitFor = [&](const auto &pred, const char *label) {
                    for (int tries = 0; tries < 200; ++tries) {
                        SDL_PumpEvents();
                        if (hasLatest && pred(latest)) {
                            return latest;
                        }
                        g_usleep(10'000);
                    }
                    require(false, std::string("Timed out waiting for awake state: ") + label);
                    return PluginItem{};
                };
                auto applyState = [&](PluginItem state) {
                    state.number = awakeItem.number;
                    tallStatus.setPlugins({parsed, state});
                    tall.scene.advance(0.5);
                    tall.scene.advance(0.1);
                };
                auto menuList = [&] {
                    const auto lists = morphglass::testing::all<morphglass::CollectionView>(tallStatus.menu()->view());
                    require(!lists.empty(), "awake menu CollectionView missing");
                    return lists.front();
                };
                auto hasRow = [](const PluginItem &it, const std::string &id) {
                    for (const auto &s : it.menu) {
                        for (const auto &r : s.rows) {
                            if (r.id == id) {
                                return true;
                            }
                        }
                    }
                    return false;
                };

                PluginService service(
                    [&](const std::vector<PluginItem> &items) {
                        for (const auto &it : items) {
                            if (it.manifest.id == "awake") {
                                latest = it;
                                hasLatest = true;
                                history.push_back(it);
                            }
                        }
                    },
                    {awakePluginDir}
                );
                service.setEnabledOverrides({});
                const auto whole = waitFor([&](const PluginItem &it) { return hasRow(it, "display-note"); }, "whole");
                applyState(whole);
                const double tallest = tallStatus.menu()->preferredContentSize().height;
                const auto last = tallStatus.menu()->cell("settings");
                require(
                    last && last->frame().origin.y + last->frame().size.height <=
                                tallStatus.menu()->view()->bounds().size.height + 1.0,
                    "its settings are not in the menu"
                );
                // What is only for a closed lid goes with it.
                service.sendAction("awake", "closed-mode", "");
                const auto less = waitFor([&](const PluginItem &it) { return !hasRow(it, "display-note"); }, "less");
                applyState(less);
                const double shortest = tallStatus.menu()->preferredContentSize().height;
                require(
                    shortest < tallest - 40 &&
                        near(shortest, menuList()->collectionViewLayout()->collectionViewContentSize().height, 1.0),
                    "the menu is not as tall as its rows: " + std::to_string(shortest) + " of " + std::to_string(tallest)
                );
                service.sendAction("awake", "closed-mode", "");
                applyState(waitFor([&](const PluginItem &it) { return hasRow(it, "display-note"); }, "whole again"));
                require(
                    near(tallStatus.menu()->preferredContentSize().height, tallest, 1.0) &&
                        near(menuList()->contentOffset().y, 0.0, 0.5),
                    "the menu did not get its height again"
                );
                tallStatus.open({});
                tall.scene.advance(0.6);
            }

            status.open({});
            desktop.scene.advance(0.6);
        }
    }

    fs::remove_all(temp, ec);
}

int main(int count, char **words) {
    // Not the settings of who runs this.
    setenv("GSETTINGS_BACKEND", "memory", true);
    try {
        // `DewmorphTests files` is for the file manager alone, and the same with the others.
        if (count == 1 || std::string(words[1]) == "files") {
            fileStore();
            archives();
            filesWindow();
            fileChooser();
            filesSheet();
            filesWays();
            turnedPictures();
            fileInfo();
        }
        if (count > 1 && std::string(words[1]) == "viewer") {
            documents();
            viewer();
            playerWindow();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "usage") {
            usage();
            usageDetails();
            usageWindow();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "files") {
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "header") {
            hidingHeader();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "language") {
            language();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "welcome") {
            welcome();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "packages") {
            packages();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "shelf") {
            shelf();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "storage") {
            storage();
            storageWindow();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "wallpapers") {
            wallpapers();
            livingWallpaper();
            wallpaperPicker();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "updates") {
            updates();
            releaseNotes();
            keyboards();
            loginPrograms();
            tunnels();
            addresses();
            addressesPages();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "pinentry") {
            authorization();
            pinentry();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "editor") {
            texts();
            editorWindow();
            return 0;
        }
        // The rest of them, in parts that take about the same.
        if (count > 1 && std::string(words[1]) == "island") {
            rest();
            volume();
            soundLevels();
            soundsOfPlayers();
            keysWithSymbols();
            capitals();
            notices();
            connectedDevices();
            soundsOfCalls();
            wordsOfCalls();
            calls();
            timer();
            searchInIsland();
            timerWithKeys();
            drives();
            activities();
            movement();
            media();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "menus") {
            turns();
            icons();
            menuMotion();
            glass();
            networks();
            pages();
            clocks();
            lockScreen();
            faces();
            passwords();
            logins();
            screenRequests();
            windows();
            niri();
            hyprland();
            screenNames();
            commands();
            controls();
            controlGrid();
            keyboard();
            latePicture();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "settings") {
            settings();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "captures") {
            editing();
            bluetoothMemory();
            movingAnywhere();
            captures();
            cameras();
            screenshots();
            choosing();
            drawing();
            keepingTools();
            drawingInAnyWindow();
            sketches();
            captureOptions();
            finding();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "plugins") {
            plugins();
            return 0;
        }
        if (count > 1 && std::string(words[1]) == "desktop") {
            dock();
            dockMenu();
            desktopWidgets();
            clippings();
            clipboard();
            keybinds();
            launcher();
            launchpad();
            soundOfVideos();
            windowsOfScreen();
            windowsOfColumns();
            windowPictures();
            screens();
            notifications();
            notificationHistory();
            center();
            widgets();
            quiet();
            iconThemes();
            appearance();
            edges();
            contents();
            messages();
            pictures();
            tray();
            traySent();
            return 0;
        }
        calculations();
        calculatorWindow();
        if (count > 1 && std::string(words[1]) == "calculator") {
            return 0;
        }
        rest();
        volume();
        soundLevels();
        soundsOfPlayers();
        keysWithSymbols();
        capitals();
        notices();
        connectedDevices();
        soundsOfCalls();
        wordsOfCalls();
        calls();
        timer();
        searchInIsland();
        hidingHeader();
        timerWithKeys();
        drives();
        shelf();
        activities();
        movement();
        media();
        turns();
        icons();
        menuMotion();
        glass();
        networks();
        pages();
        clocks();
        lockScreen();
        faces();
        passwords();
        logins();
        screenRequests();
        windows();
        niri();
        hyprland();
        screenNames();
        commands();
        controls();
        controlGrid();
        keyboard();
        latePicture();
        settings();
        usage();
        usageDetails();
        usageWindow();
        updates();
        releaseNotes();
        keyboards();
        loginPrograms();
        tunnels();
        addresses();
        addressesPages();
        packages();
        language();
        welcome();
        storage();
        storageWindow();
        texts();
        editorWindow();
        documents();
        viewer();
        playerWindow();
        editing();
        bluetoothMemory();
        movingAnywhere();
        captures();
        cameras();
        screenshots();
        choosing();
        drawing();
        keepingTools();
        drawingInAnyWindow();
        sketches();
        captureOptions();
        finding();
        authorization();
        pinentry();
        clippings();
        clipboard();
        keybinds();
        launcher();
        launchpad();
        soundOfVideos();
        windowsOfScreen();
        windowsOfColumns();
        windowPictures();
        screens();
        notifications();
        notificationHistory();
        center();
        widgets();
        quiet();
        iconThemes();
        appearance();
        edges();
        contents();
        messages();
        pictures();
        wallpapers();
        livingWallpaper();
        wallpaperPicker();
        tray();
        traySent();
        plugins();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
