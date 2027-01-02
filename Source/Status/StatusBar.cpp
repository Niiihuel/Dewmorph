//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/StatusBar.h"
#include "ControlCenter/MixerView.h"
#include "ControlCenter/PanelContent.h"
#include "ControlCenter/SliderRow.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/CollectionView/CollectionViewCell.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TimelineView/TimelineView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include "Plugins/PluginView.h"
#include "Plugins/PluginWidgets.h"
#include "Notifications/NotificationCard.h"
#include "Status/Clock.h"
#include "Status/HeaderButton.h"
#include "Status/StatusIcons.h"
#include "Status/WorkspacesView.h"
#include <algorithm>
#include <cmath>
#include <glib.h>
#include <iterator>
#include <map>
#include <ranges>
#include <utility>

namespace dewmorph {
namespace {
using namespace morphglass;

// As in the menu bar of a Mac.
constexpr double symbolSize = 15;
// The name of the screen in its menu, which is a little lower than in the others.
constexpr double displayTitle = 37;
constexpr double bluetoothSize = 14;
constexpr double searchSize = 11.5;
constexpr double switchesSize = 13.5;
constexpr double stopSize = 15;
constexpr double logoHeight = 17;
constexpr double applicationHeight = 19;
constexpr double itemHeight = 26;
constexpr double itemPadding = 9;
// Of those at the right.
constexpr double trailingPadding = 11.5;
// Between those that can be dragged, whose capsules are seen then.
constexpr double editingGap = 6;
constexpr double controlSize = 13;
constexpr double titleSize = 13;
// A longer name of an application ends in an ellipsis.
constexpr double widestTitle = 240;
constexpr double widestPlugin = 380;
constexpr double pluginPadding = 8;
constexpr const char *desktopGroup = "Desktop";
constexpr double tallestScreen = 10000;
constexpr double widestScreen = 10000;
constexpr double detailsFade = 0.2;
constexpr double workspaceDuration = 0.35;
// Of a menu that comes out of its icon and goes back into it.
constexpr double smallScale = 0.3;
constexpr double openingDuration = 0.3;
constexpr double openingBounce = 0.15;
// The kit's, which fades it meanwhile.
constexpr double closingDuration = 0.21;
// Of a menu that goes to its place from another's.
constexpr double slidingDuration = 0.3;
// Short, for its glass not to be seen empty.
constexpr double slidingFade = 0.12;
// Of the icon of what is off.
constexpr double offAlpha = 0.4;

class MenuPages final : public NavigationController {
    public:
    std::function<std::vector<KeyCommand>()> keys;

    std::vector<KeyCommand> keyCommands() const override {
        auto commands = NavigationController::keyCommands();
        std::ranges::move(keys(), std::back_inserter(commands));
        return commands;
    }
};

std::shared_ptr<ImageView> makeSymbol(const char *name, double size) {
    const auto symbol = std::make_shared<ImageView>();
    symbol->setImage(
        Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Semibold))
    );
    return symbol;
}

// One that is drawn in points of the header, with faint parts.
std::shared_ptr<ImageView> makeHeaderSymbol(const char *name) {
    const auto symbol = std::make_shared<ImageView>();
    symbol->setImage(
        Image::systemNamed(
            name,
            ImageSymbolConfiguration::withPointSize(15, ImageSymbolWeight::Regular)
                .applying(ImageSymbolConfiguration::withRenderingMode(ImageSymbolRenderingMode::Hierarchical))
        )
    );
    return symbol;
}

// The compositor's, or a drop where it has none.
std::shared_ptr<View> makeLogo() {
    if (currentCompositor() == Compositor::Hyprland) {
        return makeHyprlandLogo(logoHeight);
    }
    return makeSymbol("drop.halffull", symbolSize);
}

// Moves a menu by its transform alone: with its center elsewhere its content would make room for the edges of
// the screen.
lightmorph::Transform3D atIcon(const PopoverPresentationController &popover) {
    const auto panel = popover.presentedView();
    const auto icon = popover.sourceView();
    if (!icon || !panel->superview() || panel->traitCollection().accessibilityReduceMotion) {
        return {};
    }
    const auto size = icon->bounds().size;
    const auto from = icon->convertPointToView({size.width / 2, size.height}, panel->superview());
    if (!from) {
        return {};
    }
    const auto center = panel->center();
    return lightmorph::concat(
        lightmorph::Transform3D::scale(smallScale, smallScale),
        lightmorph::Transform3D::translation(
            (from->x - center.x) * (1 - smallScale), (from->y - center.y) * (1 - smallScale)
        )
    );
}

// In its superview, also while it moves.
std::optional<lightmorph::Rect> shownFrame(const View &view) {
    const auto size = view.bounds().size;
    const auto start = view.convertPointToView({}, view.superview());
    const auto end = view.convertPointToView({size.width, size.height}, view.superview());
    if (!start || !end) {
        return {};
    }
    return lightmorph::Rect{start->x, start->y, end->x - start->x, end->y - start->y};
}

std::shared_ptr<Label> makeTitle(std::string text, FontWeight weight) {
    const auto title = std::make_shared<Label>();
    title->setFont(Font::systemFont(titleSize, weight));
    title->setTextColor(inkColor());
    title->setText(std::move(text));
    return title;
}

} // namespace

std::shared_ptr<StatusBar>
StatusBar::create(StatusActions actions, Room room, const std::shared_ptr<ViewController> &presenter) {
    std::shared_ptr<StatusBar> bar(new StatusBar());
    // Commands close their menu, and first: the windows have the keyboard again then.
    const auto closing = [self = bar.get()](auto ask) {
        return [self, ask = std::move(ask)](auto... action) {
            self->open({});
            ask(action...);
        };
    };
    actions.session = closing(std::move(actions.session));
    actions.openSettings = closing(std::move(actions.openSettings));
    actions.openActivity = closing(std::move(actions.openActivity));
    actions.window = closing(std::move(actions.window));
    actions.goToWorkspace = closing(std::move(actions.goToWorkspace));
    actions.notifications.open = closing(std::move(actions.notifications.open));
    actions.notifications.invoke = closing(std::move(actions.notifications.invoke));
    actions.tray.open = closing(std::move(actions.tray.open));
    actions.tray.choose = closing(std::move(actions.tray.choose));
    bar->actions_ = std::move(actions);
    bar->room_ = std::move(room);
    bar->presenter_ = presenter;
    bar->setTintColor(inkColor());
    bar->setOverLight(false);
    bar->bluetoothIcon_ = makeSymbol("bluetooth", bluetoothSize);
    bar->batteryIcon_ = BatteryIcon::create();
    bar->wifiIcon_ = WiFiIcon::create(symbolSize);
    bar->applicationIcon_ = std::make_shared<ImageView>();
    bar->workspaces_ = WorkspacesView::create(bar->actions_.goToWorkspace);
    bar->addSubview(bar->workspaces_);
    const auto time = makeTitle("", FontWeight::Medium);
    bar->dates_ = regionalDates();
    bar->clock_ = TimelineView::create(
        TimelineSchedule::everyMinute(), time, [self = bar.get(), time = time.get()](TimelineView::Date) {
            const auto now = currentCalendarDate();
            const auto &looks = self->appearance_;
            time->setText(clockText(now, self->dates_, looks.showsDate, looks.showsSeconds));
            if (self->quiet_ && now >= *self->quiet_) {
                self->actions_.setDoNotDisturb({});
            }
            self->setNeedsLayout();
        }
    );
    bar->soundIcon_ = makeHeaderSymbol("header.speaker.3");
    bar->controlsIcon_ = ControlsIcon::create(switchesSize);
    bar->pan_ = std::make_shared<PanGestureRecognizer>();
    bar->pan_->addTarget(bar, &StatusBar::drag);
    bar->pan_->setEnabled(false);
    bar->addGestureRecognizer(bar->pan_);
    bar->anchor_ = std::make_shared<View>();
    bar->anchor_->setUserInteractionEnabled(false);
    bar->addSubview(bar->anchor_);
    const auto add = [&](Menu menu, const char *name, const char *title, const auto &icon) {
        bar->addItem(menu, name, title, icon);
    };
    const auto addControl = [&](Menu menu, const char *name, const char *title, const char *symbol) {
        add(menu, name, title, makeSymbol(symbol, controlSize));
    };
    add(Menu::System, "system", tr("System"), makeLogo());
    add(Menu::Application, "application", tr("Application"), bar->applicationIcon_);
    add(Menu::Recording, "recording", tr("Stop Recording"), makeStopIcon(stopSize));
    addControl(Menu::Screenshot, "screenshot", tr("Screenshot"), "camera.fill");
    addControl(Menu::NightShift, "night-shift", tr("Night Shift"), "sun.horizon.fill");
    addControl(Menu::Dark, "dark-mode", tr("Dark Mode"), "circle.righthalf.filled");
    addControl(Menu::Focus, "focus", tr("Focus"), "moon.fill");
    add(Menu::Display, "display", tr("Display"), makeHeaderSymbol("header.display"));
    add(Menu::Media, "media", tr("Now Playing"), makeHeaderSymbol("header.play"));
    add(Menu::Sound, "sound", tr("Sound"), bar->soundIcon_);
    add(Menu::Bluetooth, "bluetooth", tr("Bluetooth"), bar->bluetoothIcon_);
    add(Menu::Battery, "battery", tr("Battery"), bar->batteryIcon_);
    add(Menu::WiFi, "wifi", tr("Wi-Fi"), bar->wifiIcon_);
    addControl(Menu::AddPanel, "add", tr("Add a Control Center"), "plus.circle");
    addControl(Menu::FourthPanel, "controls-4", tr("Control Center 4"), "house.fill");
    addControl(Menu::ThirdPanel, "controls-3", tr("Control Center 3"), "heart.fill");
    addControl(Menu::SecondPanel, "controls-2", tr("Control Center 2"), "star.fill");
    add(Menu::Search, "search", tr("Search"), makeSymbol("magnifyingglass", searchSize));
    add(Menu::ControlCenter, "controls", tr("Control Center"), bar->controlsIcon_);
    add(Menu::Clock, "clock", tr("Clock"), bar->clock_);
    bar->applyHeader({});
    for (const auto menu :
         {Menu::System, Menu::Media, Menu::Screenshot, Menu::Search, Menu::ControlCenter, Menu::Clock}) {
        bar->setItem(menu, true, "");
    }
    bar->setDoNotDisturb({});
    return bar;
}

// shortcut: the icons are views over an empty button; make them its image once the kit has a battery and
// symbols that show a value.
void StatusBar::addItem(Menu menu, std::string name, const char *title, std::shared_ptr<View> icon) {
    const auto button = std::make_shared<HeaderButton>();
    ButtonConfiguration configuration;
    configuration.cornerRadius = ButtonConfiguration::capsule;
    button->setConfiguration(configuration);
    button->setConfigurationUpdateHandler([this, menu](const std::shared_ptr<Button> &button) {
        auto configuration = *button->configuration();
        // Those that can be dragged are seen to be so.
        configuration.backgroundColor = button->isSelected()             ? inkColor().withAlphaComponent(0.22)
                                        : isEditing_ && !isLeading(menu) ? inkColor().withAlphaComponent(0.12)
                                                                         : Color::clear();
        button->setConfiguration(configuration);
    });
    icon->setUserInteractionEnabled(false);
    button->addSubview(icon);
    button->setHidden(true);
    button->setAccessibilityLabel(title);
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(std::static_pointer_cast<StatusBar>(shared_from_this()), &StatusBar::hover);
    button->addGestureRecognizer(hover);
    // With the press, as a Mac does.
    button->addAction(
        [this, menu](const auto &) {
            if (!isEditing_) {
                press(menu);
            }
        },
        ControlEvent::TouchDown
    );
    button->addAction(
        [this, menu](const auto &) {
            if (isEditing_) {
                pressWhileEditing(menu);
            }
        },
        ControlEvent::TouchUpInside
    );
    addSubview(button);
    icons_.push_back({menu, std::move(name), button, std::move(icon)});
}

void StatusBar::press(Menu menu) {
    if (const TrayItem *item = program(menu); item && item->rows.empty()) {
        actions_.tray.open(item->number);
        return;
    }
    if (const PluginItem *item = plugin(menu); item && item->menu.empty()) {
        if (actions_.plugins.click) {
            actions_.plugins.click(item->manifest.id);
        }
        return;
    }
    switch (menu) {
        case Menu::Recording:
            actions_.capture.stop();
            break;
        case Menu::Screenshot:
            actions_.takeScreenshot();
            break;
        case Menu::Search:
            actions_.hear("search");
            break;
        case Menu::Dark:
            actions_.setDark(!isDark_.value_or(false));
            break;
        case Menu::NightShift:
            actions_.setNightShift(!isNightShift_.value_or(false));
            break;
        default:
            open(wanted_ == menu ? std::nullopt : std::optional(menu));
    }
}

bool StatusBar::hasMenu(Menu menu) const {
    switch (menu) {
        case Menu::Recording:
        case Menu::Screenshot:
        case Menu::Dark:
        case Menu::NightShift:
        case Menu::AddPanel:
        case Menu::Search:
        // It waits for a press.
        case Menu::Clock:
            return false;
        default:
            if (const PluginItem *item = plugin(menu)) {
                return !item->menu.empty();
            }
            const TrayItem *item = program(menu);
            return !item || !item->rows.empty();
    }
}

void StatusBar::hover(HoverGestureRecognizer &gesture) {
    const auto over = std::ranges::find(icons_, gesture.view(), &Item::button);
    if (over == icons_.end()) {
        return;
    }
    if (gesture.state() == GestureState::Began) {
        hovered_ = over->menu;
    } else if (gesture.state() != GestureState::Changed && hovered_ == over->menu) {
        // The next one may have it already.
        hovered_.reset();
    }
    // From menu to menu.
    if (gesture.state() == GestureState::Began && !isEditing_ && wanted_ && wanted_ != Menu::Clock &&
        hasMenu(over->menu)) {
        open(over->menu, true);
    }
}

StatusBar::Item &StatusBar::item(Menu menu) {
    return *std::ranges::find(icons_, menu, &Item::menu);
}

void StatusBar::setItem(Menu menu, bool isPresent, std::string value) {
    Item &own = item(menu);
    own.button->setAccessibilityValue(std::move(value));
    if (own.isPresent != isPresent) {
        own.isPresent = isPresent;
        own.button->setHidden(!own.isShown());
        setNeedsLayout();
    }
    if (!isPresent && (wanted_ == menu || listed_ == menu)) {
        open({});
    }
    if (listed_ == menu) {
        update();
    }
}

void StatusBar::setApplication(ApplicationState state) {
    const TrayItem *before = programInUse();
    application_ = std::move(state);
    const TrayItem *now = programInUse();
    const auto &icon = application_.icon;
    applicationIcon_->setImage(
        icon ? Image::fromSource(icon->source(), icon->pixelSize().height / applicationHeight)
             : makeSymbol("square.grid.2x2.fill", symbolSize)->image()
    );
    setItem(Menu::Application, !application_.name.empty(), application_.name);
    setNeedsLayout();
    if (now == before) {
        return;
    }
    if (now && program(wanted_) == now) {
        open({});
    }
    // The others make room for the one that comes back, or take that of the one that goes.
    View::animateSpring(window() ? workspaceDuration : 0, 0, 0, 0, {}, [&] { layoutIfNeeded(); });
}

void StatusBar::setWorkspaces(const std::vector<Workspace> &workspaces) {
    View::animateSpring(window() ? workspaceDuration : 0, 0, 0, 0, {}, [&] {
        workspaces_->setWorkspaces(workspaces);
        setNeedsLayout();
        layoutIfNeeded();
    });
}

void StatusBar::setBattery(BatteryState state) {
    battery_ = std::move(state);
    batteryIcon_->setState(battery_);
    if (controls_) {
        controls_->setBattery(battery_);
    }
    if (center_) {
        center_->reloadBatteries();
    }
    setItem(Menu::Battery, battery_.isPresent, std::to_string(std::lround(battery_.level * 100)) + "%");
}

void StatusBar::setNetwork(NetworkState state) {
    network_ = std::move(state);
    const auto joined = std::ranges::find(network_.networks, true, &WiFiNetwork::isJoined);
    const bool isJoined = joined != network_.networks.end();
    wifiIcon_->setOn(network_.isOn);
    wifiIcon_->setSearching(
        network_.isOn && (network_.isScanning || std::ranges::any_of(network_.networks, &WiFiNetwork::isJoining))
    );
    wifiIcon_->setStrength(isJoined ? joined->strength : 0);
    setItem(Menu::WiFi, network_.isPresent, !network_.isOn ? tr("Off") : isJoined ? joined->name : tr("On"));
    if (controls_) {
        controls_->setNetwork(network_);
    }
}

void StatusBar::setOverLight(bool isLight) {
    setOverrideUserInterfaceStyle(isLight ? UserInterfaceStyle::Light : UserInterfaceStyle::Dark);
}

void StatusBar::setControlsBackground(bool isShown) {
    hasControlsBackground_ = isShown;
    updateBackground();
}

void StatusBar::updateBackground() {
    if (navigation_) {
        // The tiles have glass only over a picture of the desktop, and what they are chosen from while they
        // are edited is written on the panel.
        navigation_->popoverPresentationController()->setShowsBackground(
            !controls_ || !desktop_ || isEditing_ || hasControlsBackground_
        );
    }
}

void StatusBar::setAppearance(const Appearance &appearance) {
    setDark(appearance.isDark);
    appearance_ = appearance;
    dates_ = regionalDates();
    batteryIcon_->setShowsLevel(appearance.showsBatteryLevel);
    // It shows it at once.
    clock_->setSchedule(
        appearance.showsSeconds
            ? TimelineSchedule::periodic(
                  std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()), 1
              )
            : TimelineSchedule::everyMinute()
    );
    setNeedsLayout();
}

void StatusBar::setBluetooth(BluetoothState state) {
    bluetooth_ = std::move(state);
    bluetoothIcon_->setAlpha(bluetooth_.isOn ? 1 : offAlpha);
    const bool isBusy = bluetooth_.isOn && (bluetooth_.isSearching ||
                                            std::ranges::any_of(bluetooth_.devices, &BluetoothDevice::isConnecting));
    if (std::exchange(isBluetoothBusy_, isBusy) != isBusy) {
        if (isBusy) {
            bluetoothIcon_->addSymbolEffect(SymbolEffect::breathe());
        } else {
            bluetoothIcon_->removeSymbolEffect(SymbolEffect::Kind::Breathe);
        }
    }
    setItem(Menu::Bluetooth, bluetooth_.isPresent, bluetooth_.isOn ? tr("On") : tr("Off"));
    if (controls_) {
        controls_->setBluetooth(bluetooth_);
    }
    if (center_) {
        center_->reloadBatteries();
    }
    const auto awaited = std::ranges::find(bluetooth_.devices, awaited_, &BluetoothDevice::address);
    if (awaited != bluetooth_.devices.end() && awaited->hasFailed) {
        awaited_.clear();
    }
    if (listed_ == Menu::Sound) {
        update();
    }
}

void StatusBar::setReceivers(std::vector<Receiver> receivers) {
    receivers_ = std::move(receivers);
    if (listed_ == Menu::Sound) {
        update();
    }
}

void StatusBar::setBrightness(std::optional<double> level) {
    brightness_ = level;
    if (slider_ && listed_ == Menu::Display) {
        slider_->setValue(level.value_or(0));
    }
    setItem(Menu::Display, level.has_value(), "");
    if (controls_) {
        controls_->setBrightness(brightness_);
    }
}

void StatusBar::setAudio(const AudioState &audio) {
    audio_ = audio;
    if (const auto output = std::ranges::find(audio_.outputs, awaited_, &AudioOutput::address);
        !awaited_.empty() && output != audio_.outputs.end()) {
        awaited_.clear();
        actions_.setOutput(output->node);
    }
    if (controls_) {
        controls_->setOutput(audio_.output);
        controls_->setInput(audio_.input);
    }
    const double volume = heardVolume(audio_.output);
    if (mixer_) {
        mixer_->setAudio(audio_);
    }
    soundIcon_->setImage(
        (volume > 0
             ? makeHeaderSymbol(
                   ("header.speaker." + std::to_string(std::clamp<int>(std::ceil(volume * 3), 1, 3))).c_str()
               )
             : makeSymbol("speaker.slash.fill", controlSize))
            ->image()
    );
    setItem(Menu::Sound, audio_.output.has_value(), std::to_string(std::lround(volume * 100)) + "%");
    updateCaptures();
}

void StatusBar::setCameraPrograms(std::vector<std::string> programs) {
    cameraPrograms_ = std::move(programs);
    updateCaptures();
}

void StatusBar::setRecording(bool isRecording) {
    setItem(Menu::Recording, isRecording, "");
}

void StatusBar::updateCaptures() {
    std::map<std::string, Capture> programs;
    for (const auto &name : audio_.listeners) {
        programs[name].hasMicrophone = true;
    }
    for (const auto &names : {cameraPrograms_, audio_.watchers}) {
        for (const auto &name : names) {
            programs[name].hasCamera = true;
        }
    }
    std::vector<Capture> captures;
    std::string told;
    for (auto &[name, capture] : programs) {
        capture.program = name;
        captures.push_back(capture);
        told += (told.empty() ? "" : ", ") + captureText(capture);
    }
    if (captures == captures_) {
        return;
    }
    captures_ = std::move(captures);
    // As on a Mac, that of the camera stands for both.
    controlsIcon_->setDot(
        captures_.empty()                                     ? std::nullopt
        : std::ranges::any_of(captures_, &Capture::hasCamera) ? std::optional(Color::systemGreen())
                                                              : std::optional(Color::systemOrange())
    );
    item(Menu::ControlCenter).button->setAccessibilityValue(told);
    setNeedsLayout();
    if (controls_ && panelOf(shown_) == 0) {
        controls_->setCaptures(captures_);
    }
}

void StatusBar::setMedia(const std::vector<MediaItem> &items) {
    media_ = items.empty() ? std::nullopt : std::optional(items.front());
    if (controls_) {
        controls_->setMedia(media_);
    }
    if (playing_) {
        playing_->setItem(media_);
    }
}

void StatusBar::setNotifications(std::vector<Notification> notifications) {
    std::erase_if(notifications, [](const Notification &each) { return each.isTransient; });
    notifications_ = std::move(notifications);
    item(Menu::Clock)
        .button->setAccessibilityValue(tr("Notifications: %1", {std::to_string(notifications_.size())}));
    if (center_) {
        center_->setNotifications(notifications_);
    }
}

void StatusBar::setDoNotDisturb(const Quiet &quiet) {
    quiet_ = quiet;
    if (controls_) {
        controls_->setDoNotDisturb(quiet_);
    }
    Item &focus = item(Menu::Focus);
    focus.icon->setAlpha(quiet ? 1 : offAlpha);
    focus.isActive = quiet.has_value();
    setItem(Menu::Focus, true, quiet ? tr("On") : tr("Off"));
    focus.button->setHidden(!focus.isShown());
    setNeedsLayout();
}

void StatusBar::setDark(std::optional<bool> isDark) {
    isDark_ = isDark;
    if (display_) {
        display_->setDark(isDark_);
    }
    setItem(Menu::Dark, isDark.has_value(), isDark.value_or(false) ? tr("On") : tr("Off"));
    if (controls_) {
        controls_->setDark(isDark_);
    }
}

void StatusBar::setUpdates(size_t updates) {
    updates_ = updates;
    if (listed_ == Menu::System) {
        update();
    }
}

void StatusBar::setNightShift(std::optional<bool> isOn) {
    isNightShift_ = isOn;
    if (display_) {
        display_->setNightShift(isNightShift_);
    }
    item(Menu::NightShift).icon->setAlpha(isOn.value_or(false) ? 1 : offAlpha);
    setItem(Menu::NightShift, isOn.has_value(), isOn.value_or(false) ? tr("On") : tr("Off"));
    if (controls_) {
        controls_->setNightShift(isNightShift_);
    }
}

void StatusBar::setTray(std::vector<TrayItem> items) {
    tray_ = std::move(items);
    for (const auto menu : {wanted_, listed_}) {
        const TrayItem *item = program(menu);
        if (menu >= Menu::Program && (!item || item->rows.empty())) {
            open({});
        }
    }
    if (drag_ && drag_->menu >= Menu::Program && !program(drag_->menu)) {
        drag_.reset();
    }
    std::erase_if(icons_, [this](const Item &each) {
        const bool isGone = each.menu >= Menu::Program && !program(each.menu);
        if (isGone) {
            each.button->removeFromSuperview();
        }
        return isGone;
    });
    for (const TrayItem &each : tray_) {
        const auto menu = static_cast<Menu>(static_cast<uint32_t>(Menu::Program) + each.number);
        if (std::ranges::find(icons_, menu, &Item::menu) == icons_.end()) {
            const auto header = drag_ ? headerNow() : layout_.header;
            addItem(menu, "program " + each.id, "", std::make_shared<ImageView>());
            item(menu).isPresent = true;
            applyHeader(header);
        }
        const Item &shown = item(menu);
        shown.button->setAccessibilityLabel(each.name);
        std::static_pointer_cast<ImageView>(shown.icon)
            ->setImage(each.icon ? each.icon : makeSymbol("square.grid.2x2.fill", symbolSize)->image());
    }
    setNeedsLayout();
    if (program(listed_) || listed_ == Menu::Application) {
        update();
    }
}

const PluginItem *StatusBar::plugin(std::optional<Menu> menu) const {
    if (!isPlugin(menu)) {
        return nullptr;
    }
    const auto item = std::ranges::find_if(plugins_, [&](const PluginItem &each) {
        return menu == static_cast<Menu>(static_cast<uint32_t>(Menu::Plugin) + each.number);
    });
    return item == plugins_.end() ? nullptr : &*item;
}

void StatusBar::setPlugins(std::vector<PluginItem> items) {
    plugins_ = std::move(items);
    for (const auto menu : {wanted_, listed_}) {
        if (isPlugin(menu)) {
            const PluginItem *item = plugin(menu);
            if (!item || !item->visible || item->segments.empty() || item->menu.empty()) {
                open({});
            }
        }
    }
    if (drag_ && isPlugin(drag_->menu) && !plugin(drag_->menu)) {
        drag_.reset();
    }
    std::erase_if(icons_, [this](const Item &each) {
        const bool isGone = isPlugin(each.menu) && !plugin(each.menu);
        if (isGone) {
            each.button->removeFromSuperview();
        }
        return isGone;
    });
    for (const PluginItem &each : plugins_) {
        const auto menu = static_cast<Menu>(static_cast<uint32_t>(Menu::Plugin) + each.number);
        if (std::ranges::find(icons_, menu, &Item::menu) == icons_.end()) {
            const auto header = drag_ ? headerNow() : layout_.header;
            addItem(menu, "plugin " + each.manifest.id, each.manifest.name.c_str(), PluginView::create());
            applyHeader(header);
        }
        Item &shown = item(menu);
        shown.button->setAccessibilityLabel(each.manifest.name);
        shown.button->setAccessibilityValue(each.accessibility);
        std::static_pointer_cast<PluginView>(shown.icon)->setSegments(each.segments);
        const bool present = each.visible && !each.segments.empty();
        if (shown.isPresent != present) {
            shown.isPresent = present;
            shown.button->setHidden(!shown.isShown());
        }
    }
    setNeedsLayout();
    if (plugin(listed_)) {
        update();
    }
}

void StatusBar::updatePluginPopover(std::optional<Menu> shown) {
    const PluginItem *item = plugin(shown);
    const std::string next = item ? item->manifest.id : "";
    if (next == openPluginPopover_) {
        return;
    }
    if (!openPluginPopover_.empty() && actions_.plugins.setPopoverOpen) {
        actions_.plugins.setPopoverOpen(openPluginPopover_, false);
    }
    openPluginPopover_ = next;
    if (!openPluginPopover_.empty() && actions_.plugins.setPopoverOpen) {
        actions_.plugins.setPopoverOpen(openPluginPopover_, true);
    }
}

const TrayItem *StatusBar::program(std::optional<Menu> menu) const {
    const auto item = std::ranges::find_if(tray_, [&](const TrayItem &each) {
        return menu == static_cast<Menu>(static_cast<uint32_t>(Menu::Program) + each.number);
    });
    return item == tray_.end() ? nullptr : &*item;
}

const TrayItem *StatusBar::programInUse() const {
    if (application_.name.empty()) {
        return nullptr;
    }
    const auto isName = [this](const std::string &name) {
        return g_ascii_strcasecmp(name.c_str(), application_.name.c_str()) == 0;
    };
    // One in a sandbox speaks through another process.
    const auto item = std::ranges::find_if(tray_, [&](const TrayItem &each) {
        return (each.process && each.process == application_.process) || isName(each.name) || isName(each.id);
    });
    return item == tray_.end() ? nullptr : &*item;
}

double StatusBar::nextIcon(double &right, double width) const {
    const double middle = bounds().size.width / 2;
    if (right > middle && right - width < middle + islandRoom) {
        right = middle - islandRoom;
    }
    return right - width;
}

void StatusBar::setIsland(double half) {
    if (std::exchange(island_, half) != half) {
        updateCovered();
    }
}

void StatusBar::updateCovered() {
    const double middle = bounds().size.width / 2;
    for (const Item &item : icons_) {
        const auto frame = item.button->frame();
        const bool isCovered =
            frame.origin.x < middle + island_ && frame.origin.x + frame.size.width > middle - island_;
        item.button->setAlpha(isCovered ? 0 : 1);
    }
}

void StatusBar::openProgramPage(uint32_t number, int row) {
    actions_.tray.show(number, row);
    openPage([this, number, row, index = pages_.size()]() -> std::optional<std::vector<MenuSection>> {
        const auto item = std::ranges::find(tray_, number, &TrayItem::number);
        if (item == tray_.end()) {
            return std::vector<MenuSection>{};
        }
        return trayPage(
            *item,
            row,
            actions_.tray,
            [this, index] { closePage(index); },
            [this, number](int inner) { openProgramPage(number, inner); }
        );
    });
}

std::vector<MenuSection> StatusBar::sectionsOf(Menu menu) {
    auto sections = ownSectionsOf(menu);
    const auto rowOf = [&](const char *id, const char *title, const char *part) {
        return MenuRow{
            .id = id, .title = title, .isPlain = true, .action = [open = actions_.openSettings, part] {
                open(part);
            }
        };
    };
    const auto add = [&](const char *title, const char *part) {
        sections.push_back({.title = "", .rows = {rowOf("settings", title, part)}});
    };
    switch (menu) {
        case Menu::Bluetooth:
            add(tr("Bluetooth Settings…"), "bluetooth");
            break;
        case Menu::Battery:
            add(tr("Battery Settings…"), "battery");
            break;
        case Menu::WiFi:
            add(tr("Wi-Fi Settings…"), "wifi");
            if (std::ranges::any_of(network_.wired, &WiredLink::isConnected)) {
                auto &rows = sections.back().rows;
                rows.insert(rows.begin(), rowOf("network settings", tr("Network Settings…"), "network"));
            }
            break;
        case Menu::Sound:
            add(tr("Sound Settings…"), "sound");
            break;
        case Menu::Display:
            add(tr("Display Settings…"), "display");
            break;
        case Menu::Focus:
            add(tr("Focus Settings…"), "focus");
            break;
        default:
            break;
    }
    return sections;
}

std::vector<MenuSection> StatusBar::ownSectionsOf(Menu menu) {
    const auto back = [this] { closePage(0); };
    switch (menu) {
        case Menu::System:
            return systemMenu(actions_, updates_, [this, back] {
                openPage([back] { return computerPage(thisComputer(), back); });
            });
        case Menu::Application: {
            auto sections = applicationMenu(application_, actions_);
            if (const TrayItem *known = programInUse()) {
                TrayItem item = *known;
                // It is there already.
                item.canOpen = false;
                std::ranges::move(
                    trayMenu(
                        item,
                        actions_.tray,
                        [this, number = item.number](int row) { openProgramPage(number, row); }
                    ),
                    std::back_inserter(sections)
                );
            }
            return sections;
        }
        case Menu::Bluetooth:
            return bluetoothPanel(bluetooth_, actions_, [this](const std::string &device) {
                openPage([this, device] { return deviceSections(device, false); });
            });
        case Menu::Battery:
            return batteryPanel(battery_, hungry_, actions_);
        case Menu::WiFi: {
            const bool showsOthers =
                showsMore_.value_or(std::ranges::none_of(network_.networks, &WiFiNetwork::isKnown));
            return networkPanel(
                network_,
                actions_,
                showsOthers,
                [this, showsOthers] {
                    showsMore_ = !showsOthers;
                    update();
                },
                [this](const std::string &network) {
                    openPage([this, network] { return networkSections(network, false); });
                }
            );
        }
        case Menu::Sound:
            return soundMenu(
                audio_.outputs,
                bluetooth_,
                receivers_,
                [this](uint32_t node) {
                    awaited_.clear();
                    actions_.setOutput(node);
                },
                [this](const BluetoothDevice &device) {
                    awaited_ = device.address;
                    actions_.setConnected(device.path, true);
                },
                mixer_
            );
        case Menu::Display:
            return {
                {.title = "",
                 .rows = {// shortcut: the light is that of the screen of a laptop, the only one that is
                          // changed here;
                          // tell each name once those of others are.
                          {.kind = MenuRow::Kind::Title,
                           .id = "title",
                           .title = tr("Built-in Display"),
                           .height = displayTitle},
                          {.kind = MenuRow::Kind::View, .id = "content", .view = display_}
                 }}
            };
        case Menu::Media:
            return {
                {.title = "", .rows = {{.kind = MenuRow::Kind::View, .id = "content", .view = playing_}}}
            };
        case Menu::Focus:
            return focusPanel(quiet_, currentCalendarDate(), actions_, showsMore_.value_or(false), [this] {
                showsMore_ = !showsMore_.value_or(false);
                update();
            });
        default:
            break;
    }
    if (const PluginItem *item = plugin(menu)) {
        return pluginMenu(
            *item,
            actions_.plugins,
            [this](const std::string &word) {
                open({});
                if (actions_.hear) {
                    actions_.hear(word);
                }
            },
            &pluginMenuCache_,
            [this] { open({}); }
        );
    }
    if (const TrayItem *item = program(menu)) {
        return trayMenu(*item, actions_.tray, [this, number = item->number](int row) {
            openProgramPage(number, row);
        });
    }
    return {};
}

std::optional<std::vector<MenuSection>>
StatusBar::networkSections(const std::string &name, bool isForgetting) {
    if (!network_.isOn) {
        return std::vector<MenuSection>{};
    }
    // One that is out of reach for a moment keeps its page, and what is written there.
    const auto network = std::ranges::find(network_.networks, name, &WiFiNetwork::name);
    if (network == network_.networks.end()) {
        return std::nullopt;
    }
    if (isForgetting) {
        return forgettingPage(*network, actions_, [this] { closePage(1); });
    }
    return networkPage(
        *network,
        actions_,
        [this] { closePage(0); },
        [this, name] { openPage([this, name] { return networkSections(name, true); }); },
        [this](const std::string &settings) { openAddresses(settings); }
    );
}

void StatusBar::openAddresses(const std::string &settings) {
    openPage(
        [this, settings, index = pages_.size(), wanted = std::make_shared<std::optional<IPSettings>>()]()
            -> std::optional<std::vector<MenuSection>> {
            const IPSettings *now = network_.addresses(settings);
            if (!network_.isOn) {
                return std::vector<MenuSection>{};
            }
            // One that is out of reach for a moment keeps its page, and what is written there.
            return now ? std::optional(addressesPage(
                             *now, wanted, actions_, [this] { update(); }, [this, index] { closePage(index); }
                         ))
                       : std::nullopt;
        }
    );
}

std::vector<MenuSection> StatusBar::deviceSections(const std::string &path, bool isForgetting) {
    const auto device = std::ranges::find(bluetooth_.devices, path, &BluetoothDevice::path);
    // One that was forgotten may still be near.
    if (!bluetooth_.isOn || device == bluetooth_.devices.end() || !device->isPaired) {
        return {};
    }
    if (isForgetting) {
        return forgettingPage(*device, actions_, [this] { closePage(1); });
    }
    return devicePage(
        *device,
        actions_,
        [this, path] { openPage([this, path] { return deviceSections(path, true); }); },
        [this] { closePage(0); }
    );
}

void StatusBar::update() {
    if (!menu_) {
        return;
    }
    menu_->setSections(sectionsOf(*listed_));
    for (size_t index = 0; index < pages_.size(); ++index) {
        const auto sections = pages_[index].sections();
        if (sections && sections->empty()) {
            closePage(index);
            return;
        }
        if (sections) {
            pages_[index].controller->setSections(*sections);
        }
    }
}

void StatusBar::openPage(Sections sections) {
    const auto first = sections();
    if (!first || first->empty()) {
        return;
    }
    const auto page = std::make_shared<MenuController>();
    page->setSections(*first);
    navigation_->pushViewController(page);
    // It does not while another page is still moving.
    if (navigation_->topViewController() == page) {
        pages_.push_back({page, std::move(sections)});
    }
}

void StatusBar::closePage(size_t index) {
    // It does not while the pages move.
    if (index < pages_.size() &&
        !navigation_->popToViewController(index ? pages_[index - 1].controller : menu_).empty()) {
        pages_.resize(index);
    }
}

void StatusBar::makeContent(Menu menu) {
    showsMore_.reset();
    if (menu == Menu::Sound) {
        mixer_ = MixerView::create(actions_.setVolume, actions_.setMuted);
        mixer_->setAudio(audio_);
    } else if (menu == Menu::Display) {
        slider_ = SliderRow::brightness(actions_.setBrightness);
        display_ = DisplayContent::create(slider_, actions_.setDark, actions_.setNightShift);
        display_->setDark(isDark_);
        display_->setNightShift(isNightShift_);
        slider_->setValue(brightness_.value_or(0));
    } else if (menu == Menu::Media) {
        playing_ = MediaContent::create(std::make_shared<MediaActions>(actions_.media));
        playing_->setItem(media_);
    }
}

void StatusBar::openDetails(Menu menu) {
    makeContent(menu);
    const auto details = std::make_shared<MenuController>();
    details->setSections(sectionsOf(menu));
    navigation_->setViewControllers({details});
    if (navigation_->topViewController() != details) {
        // The controls were still on their way in.
        return;
    }
    navigation_->popoverPresentationController()->setCornerRadius(MenuController::cornerRadius);
    menu_ = details;
    listed_ = menu;
    controls_.reset();
    updateBackground();
    const auto view = details->view();
    View::performWithoutAnimation([&] { view->setAlpha(0); });
    View::animate(detailsFade, [&] { view->setAlpha(1); });
    refresh();
}

void StatusBar::setHungry(std::vector<HungryApplication> applications) {
    hungry_ = std::move(applications);
    update();
}

void StatusBar::searchNear() {
    if (listed_ != Menu::Battery) {
        hungry_.reset();
    }
    if (actions_.watchEnergy) {
        actions_.watchEnergy(listed_ == Menu::Battery);
    }
    // To look for others cuts the sound of the one that is heard.
    const bool isHearing = std::ranges::any_of(bluetooth_.devices, [](const BluetoothDevice &device) {
        return device.isConnected && isHeard(device);
    });
    actions_.search(listed_ == Menu::Sound && !isHearing);
}

void StatusBar::refresh() {
    searchNear();
    if (listed_ == Menu::WiFi && network_.isOn) {
        actions_.scan();
    } else if (const TrayItem *item = listed_ == Menu::Application ? programInUse() : program(listed_)) {
        actions_.tray.show(item->number, 0);
    }
}

void StatusBar::open(std::optional<Menu> menu, bool atOnce) {
    if (wanted_ == menu) {
        return;
    }
    if (wanted_.has_value() != menu.has_value()) {
        room_.capture(menu.has_value());
    }
    if (menu) {
        room_.grow(true);
    }
    grows_ = menu && !(wanted_ && atOnce);
    wanted_ = menu;
    if (!panelOf(menu)) {
        setEditing(false);
    }
    updatePanels();
    for (const auto &item : icons_) {
        item.button->setSelected(item.menu == menu);
    }
    follow();
}

void StatusBar::follow() {
    const auto presenter = presenter_.lock();
    if (!presenter) {
        return;
    }
    const auto self = [weak = weak_from_this()] { return std::static_pointer_cast<StatusBar>(weak.lock()); };
    if (navigation_) {
        if (shown_ != wanted_) {
            const bool isSlow = !wanted_ || grows_;
            if (isSlow || wanted_ == Menu::Clock) {
                left_.reset();
            } else if (!left_ && !navigation_->isBeingDismissed()) {
                left_ = shownFrame(*navigation_->popoverPresentationController()->presentedView());
            }
            navigation_->dismiss(isSlow, [self](bool completed) {
                if (const auto bar = self(); bar && completed) {
                    bar->navigation_.reset();
                    bar->menu_.reset();
                    bar->controls_.reset();
                    bar->pages_.clear();
                    bar->slider_.reset();
                    bar->playing_.reset();
                    bar->mixer_.reset();
                    bar->display_.reset();
                    bar->listed_.reset();
                    bar->searchNear();
                    bar->shown_.reset();
                    bar->pluginMenuCache_.clear();
                    bar->updatePluginPopover({});
                    bar->follow();
                }
            });
            if (isSlow && navigation_) {
                const auto popover = navigation_->popoverPresentationController();
                View::animate(closingDuration, [&] {
                    popover->presentedView()->setTransform(atIcon(*popover));
                });
            }
        }
        return;
    }
    if (center_) {
        if (wanted_ == Menu::Clock) {
            return;
        }
        const auto leaving = center_;
        centerSeen_ = std::chrono::system_clock::now();
        // It may be on its way out already, and then the first of these is the one that is called.
        leaving->leave(!wanted_ || grows_, [self, weak = std::weak_ptr(leaving)] {
            const auto bar = self();
            const auto view = weak.lock();
            if (!bar || !view) {
                return;
            }
            bar->room_.seen();
            view->removeFromSuperview();
            if (!bar->center_ || bar->center_ == view) {
                bar->window()->setBackdropGroupName(std::nullopt);
            }
            if (bar->center_ == view) {
                bar->center_.reset();
                bar->follow();
            }
        });
        if (!wanted_ || !grows_ || center_ != leaving) {
            return;
        }
        // The next one does not wait for it.
        center_.reset();
    }
    if (!wanted_) {
        if (desktop_) {
            desktop_->removeFromSuperview();
            desktop_.reset();
        }
        hasAskedForDesktop_ = false;
        room_.grow(false);
        return;
    }
    // The picture is taken without them.
    // A menu that takes another's place has that one's, or none as it: the screen shows the menus too.
    if (!std::exchange(hasAskedForDesktop_, true)) {
        takeDesktop();
    }
    if (wanted_ == Menu::Clock) {
        showCenter(presenter->view());
        return;
    }
    shown_ = wanted_;
    updatePluginPopover(shown_);
    // One that has just come has no place yet.
    layoutIfNeeded();
    if (const auto panel = panelOf(shown_)) {
        controls_ = makeControls(*panel);
    } else {
        makeContent(*shown_);
        menu_ = std::make_shared<MenuController>();
        listed_ = shown_;
        update();
    }
    const auto pages = std::make_shared<MenuPages>();
    pages->keys = [this] { return menuKeys(); };
    navigation_ = pages;
    navigation_->setNavigationBarHidden(true);
    navigation_->setViewControllers({controls_ ? std::shared_ptr<ViewController>(controls_) : menu_});
    navigation_->setModalPresentationStyle(PresentationStyle::Popover);
    const auto popover = navigation_->popoverPresentationController();
    setSource(isEditing_ ? anchor_ : icon(*shown_));
    popover->setPanelAlignment(
        isLeading(*shown_) ? PopoverPanelAlignment::Leading : PopoverPanelAlignment::Trailing
    );
    popover->setAdaptsToSheet(false);
    if (desktop_) {
        popover->setBackdropGroupName(desktopGroup);
    } else {
        // Glass is nothing without what is behind it. This is the nearest to a Mac's menu, and it can be read
        // before the compositor blurs what is behind.
        popover->setBackgroundEffect(BlurEffect::effectWithStyle(BlurEffectStyle::SystemThickMaterial));
    }
    updateBackground();
    // As near to the edges of the screen as the first icon and the last.
    popover->setPopoverLayoutMargins({0, edge, edge, edge});
    popover->setCornerRadius(controls_ ? controls_->cornerRadius() : MenuController::cornerRadius);
    popover->setDelegate(std::static_pointer_cast<StatusBar>(shared_from_this()));
    presenter->present(navigation_, true, [self](bool) {
        if (const auto bar = self()) {
            bar->grow();
            bar->slide();
            bar->follow();
        }
    });
    refresh();
}

void StatusBar::setSource(const std::shared_ptr<View> &source) {
    const auto popover = navigation_->popoverPresentationController();
    popover->setSourceView(source);
    // The controls go to the edge of the screen, where the calendar is, and not under their icon.
    popover->setSourceRect(
        controls_ ? std::optional(lightmorph::Rect{0, 0, widestScreen, source->bounds().size.height})
                  : std::nullopt
    );
}

std::vector<KeyCommand> StatusBar::menuKeys() {
    const auto window = this->window();
    if (!wanted_ || isEditing_ || !window) {
        return {};
    }
    std::vector<KeyCommand> keys;
    const auto add = [&](Key key, std::function<void()> handler) {
        // Before the list, which has no use for those to the sides.
        keys.push_back(
            {.key = key,
             .modifiers = 0,
             .handler = std::move(handler),
             .wantsPriorityOverSystemBehavior = true}
        );
    };
    auto &focus = window->focusSystem();
    const auto focused = focus.focusedView();
    if (!focused || (!controls_ && std::dynamic_pointer_cast<CollectionViewCell>(focused))) {
        add(Key::Left, [this] { openBeside(-1); });
        add(Key::Right, [this] { openBeside(1); });
    }
    if (!focused) {
        add(Key::Down, [&focus] { focus.moveFocus(FocusHeading::Next); });
        add(Key::Up, [&focus] { focus.moveFocus(FocusHeading::Previous); });
    }
    return keys;
}

void StatusBar::openBeside(int way) {
    std::vector<const Item *> menus;
    for (const Item &each : icons_) {
        if (!each.button->isHidden() && (hasMenu(each.menu) || each.menu == Menu::Clock)) {
            menus.push_back(&each);
        }
    }
    std::ranges::sort(menus, {}, [](const Item *each) { return each->button->frame().origin.x; });
    const auto from = std::ranges::find(menus, *wanted_, &Item::menu);
    if (from != menus.end()) {
        const auto count = std::ssize(menus);
        open(menus[static_cast<size_t>((from - menus.begin() + way + count) % count)]->menu, true);
    }
}

void StatusBar::grow() {
    if (!std::exchange(grows_, false) || shown_ != wanted_) {
        return;
    }
    const auto popover = navigation_->popoverPresentationController();
    const auto panel = popover->presentedView();
    View::performWithoutAnimation([&] {
        panel->setTransform(atIcon(*popover));
        panel->setAlpha(0);
    });
    View::animateSpring(openingDuration, openingBounce, 0, 0, {}, [&] {
        panel->setTransform({});
        panel->setAlpha(1);
    });
}

void StatusBar::slide() {
    // One that is on its way out leaves it to the next.
    if (!left_ || shown_ != wanted_) {
        return;
    }
    const auto from = *std::exchange(left_, std::nullopt);
    const auto panel = navigation_->popoverPresentationController()->presentedView();
    const auto to = shownFrame(*panel);
    if (!to || panel->traitCollection().accessibilityReduceMotion) {
        return;
    }
    const auto content = navigation_->view();
    const auto place = [&](const lightmorph::Rect &frame) {
        panel->setFrame(frame);
        panel->layoutIfNeeded();
    };
    View::performWithoutAnimation([&] {
        place(from);
        // It has its own size all the way, and only the glass changes.
        content->setFrame({0, 0, to->size.width, to->size.height});
        content->layoutIfNeeded();
        content->setAlpha(0);
    });
    View::animateSpring(slidingDuration, 0, 0, 0, {}, [&] { place(*to); });
    View::animate(slidingFade, [&] { content->setAlpha(1); });
}

void StatusBar::showCenter(const std::shared_ptr<View> &root) {
    center_ = NotificationCenter::create(
        {.notifications = actions_.notifications,
         .charges = [this] { return charges(); },
         .plugins = pluginWidgets_,
         .hasGlassWidgets = hasGlassWidgets_,
         .arranged =
             [this](const CenterLayout &layout) {
                 centerLayout_ = layout;
                 actions_.arrangeCenter(layout);
             },
         .close = [this] { open({}); }},
        centerLayout_,
        bounds().size.height,
        centerSeen_
    );
    center_->setFrame(root->bounds());
    // All the glass that it has, its menus too, is over the picture.
    if (desktop_) {
        window()->setBackdropGroupName(desktopGroup);
    }
    // Under the header, whose icons open the others, and the island, but over the notifications that leave:
    // the picture behind their glass would hide it.
    root->insertSubview(center_, desktop_ ? 2 : 1);
    center_->setNotifications(notifications_);
    center_->enter();
}

void StatusBar::setWidgetPlugins(const std::vector<PluginItem> &items) {
    if (!pluginWidgets_) {
        pluginWidgets_ = PluginWidgets::create([this](const PluginPress &press) {
            if (!press.action.empty()) {
                actions_.plugins.invoke(press.plugin, press.action, press.value);
            }
            if (!press.shellAction.empty()) {
                open({});
                actions_.hear(press.shellAction);
            }
        });
    }
    std::vector<PluginManifest> plugins;
    for (const PluginItem &item : items) {
        plugins.push_back(item.manifest);
        for (const PluginWidget &each : item.manifest.widgets) {
            if (const auto content = item.widgets.find(each.id); content != item.widgets.end()) {
                pluginWidgets_->setContent(PluginWidgets::kindOf(item.manifest, each), content->second);
            }
        }
    }
    if (pluginWidgets_->setPlugins(std::move(plugins)) && center_) {
        center_->reloadWidgets(hasGlassWidgets_);
    }
}

void StatusBar::setGlassWidgets(bool isGlass) {
    if (std::exchange(hasGlassWidgets_, isGlass) != isGlass && center_) {
        center_->reloadWidgets(isGlass);
    }
}

void StatusBar::setCenterLayout(CenterLayout layout) {
    centerLayout_ = std::move(layout);
    if (center_) {
        center_->setLayout(centerLayout_);
    }
}

std::vector<Charge> StatusBar::charges() const {
    std::vector<Charge> result;
    if (battery_.isPresent) {
        result.push_back({"laptopcomputer", tr("This Computer"), battery_.level, battery_.isPluggedIn});
    }
    for (const BluetoothDevice &device : bluetooth_.devices) {
        if (device.isConnected && device.battery) {
            result.push_back({deviceSymbol(device.iconName), device.name, *device.battery / 100.0});
        }
    }
    return result;
}

std::shared_ptr<ControlCenterController> StatusBar::makeControls(size_t panel) {
    const auto controls = std::make_shared<ControlCenterController>(
        actions_,
        [this] { openDetails(Menu::WiFi); },
        [this] { openDetails(Menu::Bluetooth); },
        [this] { openDetails(Menu::Sound); },
        [this] { openDetails(Menu::Focus); },
        desktop_ != nullptr,
        ControlCenterController::Editing{
            .placed = [this, panel](const ControlPlaces &places) { place(panel, places); },
            .edit = [this](bool isEditing) { setEditing(isEditing); },
            .reset = [this] { resetLayout(); },
            .dragToHeader =
                [this](Control control, lightmorph::Point point) {
                    const auto here = controls_->view()->convertPointToView(point, shared_from_this());
                    return here && dragControl(control, *here);
                },
            .dropInHeader = [this](bool stays) { endDrag(stays); }
        }
    );
    controls->setPlaces(layout_.panels[panel]);
    controls->setNetwork(network_);
    controls->setBluetooth(bluetooth_);
    controls->setBrightness(brightness_);
    controls->setOutput(audio_.output);
    controls->setInput(audio_.input);
    controls->setBattery(battery_);
    controls->setMedia(media_);
    controls->setDoNotDisturb(quiet_);
    controls->setDark(isDark_);
    controls->setNightShift(isNightShift_);
    if (!panel) {
        controls->setCaptures(captures_);
    }
    if (isEditing_) {
        anchor_->setFrame(anchorOf(icon(menuOfPanel(panel))->frame()));
        // What it is edited with comes with its view.
        controls->view();
        View::performWithoutAnimation([&] { controls->setEditing(true); });
    }
    return controls;
}

// Where the compositor cannot tell what is behind the shell it stays as it was when the menu opened, since a
// picture of the screen has the menus in it too.
void StatusBar::takeDesktop() {
    // From one end to the other, since the pointer can take a menu there, and all of its height, which the
    // notifications have.
    const lightmorph::Rect part{0, 0, bounds().size.width, tallestScreen};
    const auto picture = room_.behind(part);
    const auto presenter = presenter_.lock();
    if (!picture) {
        return;
    }
    desktop_ = makeBackdrop(desktopGroup, picture);
    presenter->view()->insertSubview(desktop_, 0);
}

std::shared_ptr<View> StatusBar::icon(Menu menu) const {
    return std::ranges::find(icons_, menu, &Item::menu)->button;
}

std::shared_ptr<View> StatusBar::hitTest(lightmorph::Point point) {
    const auto hit = View::hitTest(point);
    return hit.get() == this ? nullptr : hit;
}

double StatusBar::paddingOf(Menu menu) {
    return isLeading(menu) ? itemPadding : isPlugin(menu) ? pluginPadding : trailingPadding;
}

double StatusBar::widthOf(const Item &item) const {
    const double maxWidth = isPlugin(item.menu) ? widestPlugin : widestTitle;
    const auto fitting = item.icon->sizeThatFits({maxWidth, itemHeight});
    return std::min(std::ceil(fitting.width), maxWidth) + 2 * paddingOf(item.menu);
}

double StatusBar::takenBy(const Item &item) const {
    return widthOf(item) + (isEditing_ && !isLeading(item.menu) ? editingGap : 0);
}

void StatusBar::layoutSubviews() {
    View::layoutSubviews();
    double left = edge;
    double right = bounds().size.width - edge;
    const TrayItem *inUse = programInUse();
    const auto place = [&](const Item &item) {
        if (!item.isShown()) {
            return;
        }
        const double width = widthOf(item);
        const bool isDragged = drag_ && drag_->menu == item.menu;
        if (!isDragged && inUse && program(item.menu) == inUse) {
            item.button->setHidden(true);
            return;
        }
        lightmorph::Point origin{
            isLeading(item.menu) ? left : nextIcon(right, width), (bounds().size.height - itemHeight) / 2
        };
        if (!isDragged && (isPlugin(item.menu) || item.menu >= Menu::Program || controlOf(item.menu))) {
            const bool fits = origin.x >= left;
            item.button->setHidden(!fits);
            if (!fits) {
                return;
            }
        }
        if (!isDragged || !drag_->isOut) {
            (isLeading(item.menu) ? left : right) += isLeading(item.menu) ? width : -takenBy(item);
        }
        const auto set = [&] {
            const double maxWidth = isPlugin(item.menu) ? widestPlugin : widestTitle;
            const double height = item.icon->sizeThatFits({maxWidth, itemHeight}).height;
            item.button->setFrame({origin.x, origin.y, width, itemHeight});
            const double padding = paddingOf(item.menu);
            item.icon->setFrame({padding, (itemHeight - height) / 2, width - 2 * padding, height});
        };
        if (isDragged) {
            origin.x = drag_->point.x - width / 2;
            origin.y = drag_->isOut ? drag_->point.y - itemHeight / 2 : origin.y;
            View::performWithoutAnimation(set);
        } else {
            set();
        }
    };
    for (const Item &item : icons_) {
        if (isLeading(item.menu)) {
            place(item);
        }
        if (item.menu == Menu::System) {
            const double width = workspaces_->sizeThatFits({widestScreen, itemHeight}).width;
            workspaces_->setFrame({left, (bounds().size.height - itemHeight) / 2, width, itemHeight});
            left += width;
        }
    }
    for (const Item &item : icons_ | std::views::reverse) {
        if (!isLeading(item.menu)) {
            place(item);
        }
    }
    updateCovered();
}

} // namespace dewmorph
