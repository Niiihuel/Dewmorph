//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/StatusBar.h"
#include "ControlCenter/SliderRow.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TimelineView/TimelineView.h"
#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include "Status/Clock.h"
#include "Status/StatusIcons.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <ranges>

namespace dewmorph {
namespace {
using namespace morphglass;

// As in the menu bar of a Mac.
constexpr double symbolSize = 15;
constexpr double bluetoothSize = 14;
constexpr double bellSize = 13;
constexpr double logoHeight = 17;
constexpr double itemHeight = 26;
constexpr double itemPadding = 9;
constexpr double titleSize = 13;
// A longer name of an application ends in an ellipsis.
constexpr double widestTitle = 240;
// Between the first and the last one and the edges of the screen.
constexpr double edge = 8;

// At each side of the middle, for the island at rest and with what plays.
constexpr double islandRoom = 100;

constexpr const char *desktopGroup = "Desktop";
constexpr double tallestScreen = 10000;
constexpr double detailsFade = 0.2;

bool isLeading(StatusBar::Menu menu) {
    return menu <= StatusBar::Menu::Window;
}

// The compositor's, or a drop where it has none.
std::shared_ptr<View> makeLogo() {
    if (currentCompositor() == Compositor::Hyprland) {
        return makeHyprlandLogo(logoHeight);
    }
    const auto drop = std::make_shared<ImageView>();
    drop->setImage(
        Image::systemNamed(
            "drop.halffull", ImageSymbolConfiguration::withPointSize(symbolSize, ImageSymbolWeight::Semibold)
        )
    );
    return drop;
}

std::shared_ptr<Label> makeTitle(std::string text, FontWeight weight) {
    const auto title = std::make_shared<Label>();
    title->setFont(Font::systemFont(titleSize, weight));
    title->setTextColor(Color::white());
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
    actions.window = closing(std::move(actions.window));
    actions.notifications.open = closing(std::move(actions.notifications.open));
    actions.notifications.invoke = closing(std::move(actions.notifications.invoke));
    actions.tray.open = closing(std::move(actions.tray.open));
    actions.tray.choose = closing(std::move(actions.tray.choose));
    bar->actions_ = std::move(actions);
    bar->room_ = std::move(room);
    bar->presenter_ = presenter;
    // shortcut: white over any wallpaper, as the island; choose by what is behind when the shell draws the
    // wallpaper too.
    const auto bluetooth = std::make_shared<ImageView>();
    bluetooth->setImage(
        Image::systemNamed(
            "bluetooth", ImageSymbolConfiguration::withPointSize(bluetoothSize, ImageSymbolWeight::Semibold)
        )
    );
    bar->setTintColor(Color::white());
    bar->bluetoothIcon_ = bluetooth;
    bar->batteryIcon_ = BatteryIcon::create();
    bar->wifiIcon_ = WiFiIcon::create(symbolSize);
    bar->applicationTitle_ = makeTitle("", FontWeight::Bold);
    const auto time = makeTitle("", FontWeight::Medium);
    const auto clock = TimelineView::create(
        TimelineSchedule::everyMinute(),
        time,
        [self = bar.get(), time = time.get(), dates = regionalDates()](TimelineView::Date) {
            const auto now = currentCalendarDate();
            time->setText(clockText(now, dates));
            if (self->quiet_ && now >= *self->quiet_) {
                self->actions_.setDoNotDisturb({});
            }
            self->setNeedsLayout();
        }
    );
    bar->addItem(Menu::System, "System", makeLogo());
    bar->addItem(Menu::Application, "Application", bar->applicationTitle_);
    bar->addItem(Menu::Window, "Window", makeTitle("Window", FontWeight::Medium));
    bar->addItem(Menu::Bluetooth, "Bluetooth", bar->bluetoothIcon_);
    bar->addItem(Menu::Battery, "Battery", bar->batteryIcon_);
    bar->addItem(Menu::WiFi, "Wi-Fi", bar->wifiIcon_);
    bar->controlsIcon_ = ControlsIcon::create(symbolSize);
    bar->addItem(Menu::ControlCenter, "Control Center", bar->controlsIcon_);
    bar->bell_ = BellIcon::create(bellSize);
    bar->addItem(Menu::Notifications, "Notifications", bar->bell_);
    bar->addItem(Menu::Clock, "Clock", clock);
    bar->setItem(Menu::System, true, "");
    bar->setItem(Menu::ControlCenter, true, "");
    bar->setItem(Menu::Notifications, true, "");
    bar->setItem(Menu::Clock, true, "");
    return bar;
}

// shortcut: the icons are views over an empty button; make them its image once the kit has a battery and
// symbols that show a value.
void StatusBar::addItem(Menu menu, const char *name, std::shared_ptr<View> icon) {
    const auto button = std::make_shared<Button>();
    ButtonConfiguration configuration;
    configuration.cornerRadius = ButtonConfiguration::capsule;
    button->setConfiguration(configuration);
    button->setConfigurationUpdateHandler([](const std::shared_ptr<Button> &button) {
        auto configuration = *button->configuration();
        configuration.backgroundColor =
            button->isSelected() ? Color::white().withAlphaComponent(0.22) : Color::clear();
        button->setConfiguration(configuration);
    });
    icon->setUserInteractionEnabled(false);
    button->addSubview(icon);
    button->setHidden(true);
    button->setAccessibilityLabel(name);
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(std::static_pointer_cast<StatusBar>(shared_from_this()), &StatusBar::hover);
    button->addGestureRecognizer(hover);
    // With the press, as a Mac does.
    button->addAction(
        [this, menu](const auto &) {
            if (const TrayItem *item = program(menu); item && item->rows.empty()) {
                actions_.tray.open(item->number);
                return;
            }
            open(wanted_ == menu ? std::nullopt : std::optional(menu));
        },
        ControlEvent::TouchDown
    );
    addSubview(button);
    const auto place =
        menu < Menu::Program ? icons_.end() : std::ranges::find_if_not(icons_, isLeading, &Item::menu);
    icons_.insert(place, {menu, button, std::move(icon)});
}

void StatusBar::hover(HoverGestureRecognizer &gesture) {
    const auto over = std::ranges::find(icons_, gesture.view(), &Item::button);
    // From menu to menu. The notifications are not one, and wait for a press.
    if (gesture.state() == GestureState::Began && wanted_ && over != icons_.end() &&
        wanted_ != Menu::Notifications && over->menu != Menu::Notifications) {
        const TrayItem *item = program(over->menu);
        if (!item || !item->rows.empty()) {
            open(over->menu);
        }
    }
}

const StatusBar::Item &StatusBar::item(Menu menu) const {
    return *std::ranges::find(icons_, menu, &Item::menu);
}

void StatusBar::setItem(Menu menu, bool isPresent, std::string value) {
    const auto &button = item(menu).button;
    button->setAccessibilityValue(std::move(value));
    if (button->isHidden() == isPresent) {
        button->setHidden(!isPresent);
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
    application_ = std::move(state);
    applicationTitle_->setText(application_.name);
    setNeedsLayout();
    setItem(Menu::Application, !application_.name.empty(), application_.name);
    setItem(Menu::Window, !application_.name.empty(), "");
}

void StatusBar::setBattery(BatteryState state) {
    battery_ = std::move(state);
    batteryIcon_->setLevel(battery_.level, battery_.isPluggedIn, battery_.mode == "power-saver");
    setItem(Menu::Battery, battery_.isPresent, std::to_string(std::lround(battery_.level * 100)) + "%");
}

void StatusBar::setNetwork(NetworkState state) {
    network_ = std::move(state);
    const auto joined = std::ranges::find(network_.networks, true, &WiFiNetwork::isJoined);
    const bool isJoined = joined != network_.networks.end();
    wifiIcon_->setOn(network_.isOn);
    wifiIcon_->setStrength(isJoined ? joined->strength : 0);
    setItem(Menu::WiFi, network_.isPresent, !network_.isOn ? "Off" : isJoined ? joined->name : "On");
    if (controls_) {
        controls_->setNetwork(network_);
    }
}

void StatusBar::setBluetooth(BluetoothState state) {
    bluetooth_ = std::move(state);
    bluetoothIcon_->setAlpha(bluetooth_.isOn ? 1 : 0.4);
    setItem(Menu::Bluetooth, bluetooth_.isPresent, bluetooth_.isOn ? "On" : "Off");
    if (controls_) {
        controls_->setBluetooth(bluetooth_);
    }
}

void StatusBar::setBrightness(std::optional<double> level) {
    brightness_ = level;
    if (controls_) {
        controls_->setBrightness(brightness_);
    }
}

void StatusBar::setAudio(const AudioState &audio) {
    audio_ = audio;
    if (controls_) {
        controls_->setOutput(audio_.output);
    }
    if (listed_ == Menu::Sound) {
        volume_->setValue(heardVolume(audio_.output));
        update();
    }
    updateCaptures();
}

void StatusBar::setCameraPrograms(std::vector<std::string> programs) {
    cameraPrograms_ = std::move(programs);
    updateCaptures();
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
    if (controls_) {
        controls_->setCaptures(captures_);
    }
}

void StatusBar::setMedia(const std::vector<MediaItem> &items) {
    media_ = items.empty() ? std::nullopt : std::optional(items.front());
    if (controls_) {
        controls_->setMedia(media_);
    }
}

void StatusBar::setNotifications(std::vector<Notification> notifications) {
    std::erase_if(notifications, [](const Notification &each) { return each.isTransient; });
    notifications_ = std::move(notifications);
    bell_->setMarked(!notifications_.empty());
    item(Menu::Notifications).button->setAccessibilityValue(std::to_string(notifications_.size()));
    if (center_) {
        center_->setNotifications(notifications_);
    }
}

void StatusBar::setDoNotDisturb(const Quiet &quiet) {
    quiet_ = quiet;
    bell_->setQuiet(quiet.has_value());
    item(Menu::Notifications)
        .button->setAccessibilityLabel(quiet ? "Notifications, Do Not Disturb" : "Notifications");
    // The moon is not as wide.
    setNeedsLayout();
    if (controls_) {
        controls_->setDoNotDisturb(quiet_);
    }
    if (listed_ == Menu::Focus) {
        update();
    }
}

void StatusBar::setDark(std::optional<bool> isDark) {
    isDark_ = isDark;
    if (controls_) {
        controls_->setDark(isDark_);
    }
}

void StatusBar::setNightShift(std::optional<bool> isOn) {
    isNightShift_ = isOn;
    if (controls_) {
        controls_->setNightShift(isNightShift_);
    }
}

void StatusBar::setControlPlaces(ControlPlaces places) {
    controlPlaces_ = std::move(places);
    if (controls_) {
        controls_->setPlaces(controlPlaces_);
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
            addItem(menu, "", std::make_shared<ImageView>());
        }
        const Item &shown = item(menu);
        shown.button->setAccessibilityLabel(each.name);
        std::static_pointer_cast<ImageView>(shown.icon)
            ->setImage(
                each.icon
                    ? each.icon
                    : Image::systemNamed(
                          "square.grid.2x2.fill",
                          ImageSymbolConfiguration::withPointSize(symbolSize, ImageSymbolWeight::Semibold)
                      )
            );
    }
    setNeedsLayout();
    if (program(listed_)) {
        update();
    }
}

const TrayItem *StatusBar::program(std::optional<Menu> menu) const {
    const auto item = std::ranges::find_if(tray_, [&](const TrayItem &each) {
        return menu == static_cast<Menu>(static_cast<uint32_t>(Menu::Program) + each.number);
    });
    return item == tray_.end() ? nullptr : &*item;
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
    const auto back = [this] { closePage(0); };
    switch (menu) {
        case Menu::System:
            return systemMenu(
                actions_,
                [this, back] { openPage([back] { return computerPage(thisComputer(), back); }); },
                [this, back](SessionAction action) {
                    openPage([this, back, action] { return confirmationPage(action, actions_, back); });
                }
            );
        case Menu::Application:
            return applicationMenu(application_, actions_);
        case Menu::Window:
            return windowMenu(application_, actions_);
        case Menu::Bluetooth:
            return bluetoothMenu(bluetooth_, actions_, [this](const std::string &device) {
                openPage([this, device] { return deviceSections(device); });
            });
        case Menu::Battery:
            return batteryMenu(battery_, actions_, [this, back] {
                openPage([this, back] { return batteryPage(battery_, back); });
            });
        case Menu::WiFi:
            return networkMenu(network_, actions_, [this](const std::string &network) {
                openPage([this, network] { return networkSections(network, false); });
            });
        case Menu::ControlCenter:
        case Menu::Notifications:
            break;
        case Menu::Clock:
            return clockMenu();
        case Menu::Sound:
            return soundMenu(audio_.outputs, actions_, volume_);
        case Menu::Focus:
            return focusMenu(quiet_, currentCalendarDate(), actions_);
        case Menu::Program:
            break;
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
        [this, name] { openPage([this, name] { return networkSections(name, true); }); }
    );
}

std::vector<MenuSection> StatusBar::deviceSections(const std::string &path) {
    const auto device = std::ranges::find(bluetooth_.devices, path, &BluetoothDevice::path);
    if (!bluetooth_.isOn || device == bluetooth_.devices.end()) {
        return {};
    }
    return devicePage(*device, actions_, [this] { closePage(0); });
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

void StatusBar::openDetails(Menu menu) {
    if (menu == Menu::Sound) {
        volume_ = SliderRow::volume([this](double volume) {
            if (audio_.output) {
                actions_.setVolume(audio_.output->nodes, volume);
            }
        });
        volume_->setValue(heardVolume(audio_.output));
    }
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
    const auto view = details->view();
    View::performWithoutAnimation([&] { view->setAlpha(0); });
    View::animate(detailsFade, [&] { view->setAlpha(1); });
    refresh();
}

void StatusBar::refresh() {
    if (listed_ == Menu::WiFi && network_.isOn) {
        actions_.scan();
    } else if (const TrayItem *item = program(listed_)) {
        actions_.tray.show(item->number, 0);
    }
}

void StatusBar::open(std::optional<Menu> menu) {
    if (wanted_ == menu) {
        return;
    }
    if (wanted_.has_value() != menu.has_value()) {
        room_.capture(menu.has_value());
    }
    if (menu) {
        room_.grow(true);
    }
    wanted_ = menu;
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
            // Another one takes its place at once.
            navigation_->dismiss(!wanted_, [self](bool completed) {
                if (const auto bar = self(); bar && completed) {
                    bar->navigation_.reset();
                    bar->menu_.reset();
                    bar->controls_.reset();
                    bar->pages_.clear();
                    bar->volume_.reset();
                    bar->listed_.reset();
                    bar->shown_.reset();
                    bar->follow();
                }
            });
        }
        return;
    }
    if (center_) {
        if (wanted_ != Menu::Notifications) {
            center_->leave(!wanted_, [self] {
                if (const auto bar = self()) {
                    bar->room_.seen();
                    bar->center_->removeFromSuperview();
                    bar->center_.reset();
                    bar->follow();
                }
            });
        }
        return;
    }
    if (!wanted_) {
        if (desktop_) {
            desktop_->removeFromSuperview();
            desktop_.reset();
        }
        room_.grow(false);
        return;
    }
    // The picture is taken without them.
    const bool hasNotifications = room_.showsNotifications();
    // A menu that takes another's place has that one's: the screen shows the menus too.
    if (!desktop_) {
        takeDesktop();
    }
    if (wanted_ == Menu::Notifications) {
        showCenter(presenter->view(), hasNotifications);
        return;
    }
    shown_ = wanted_;
    if (shown_ == Menu::ControlCenter) {
        controls_ = makeControls();
    } else {
        menu_ = std::make_shared<MenuController>();
        listed_ = shown_;
        update();
    }
    navigation_ = std::make_shared<NavigationController>();
    navigation_->setNavigationBarHidden(true);
    navigation_->setViewControllers({controls_ ? std::shared_ptr<ViewController>(controls_) : menu_});
    navigation_->setModalPresentationStyle(PresentationStyle::Popover);
    const auto popover = navigation_->popoverPresentationController();
    popover->setSourceView(icon(*shown_));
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
    // As near to the edges of the screen as the first icon and the last.
    popover->setPopoverLayoutMargins({0, edge, edge, edge});
    popover->setCornerRadius(
        controls_ ? ControlCenterController::cornerRadius : MenuController::cornerRadius
    );
    popover->setDelegate(std::static_pointer_cast<StatusBar>(shared_from_this()));
    presenter->present(navigation_, true, [self](bool) {
        if (const auto bar = self()) {
            bar->follow();
        }
    });
    refresh();
}

void StatusBar::showCenter(const std::shared_ptr<View> &root, bool isInPlace) {
    center_ = NotificationCenter::create(
        actions_.notifications,
        desktop_ ? std::optional<std::string>(desktopGroup) : std::nullopt,
        bounds().size.height,
        [this] { open({}); }
    );
    center_->setFrame(root->bounds());
    // Under the header, whose icons open the others, and the island, but over the notifications that leave:
    // the picture behind their glass would hide it.
    root->insertSubview(center_, desktop_ ? 2 : 1);
    center_->setNotifications(notifications_);
    center_->enter(isInPlace);
}

std::shared_ptr<ControlCenterController> StatusBar::makeControls() {
    const auto controls = std::make_shared<ControlCenterController>(
        actions_,
        [this] { openDetails(Menu::WiFi); },
        [this] { openDetails(Menu::Bluetooth); },
        [this] { openDetails(Menu::Sound); },
        [this] { openDetails(Menu::Focus); },
        desktop_ != nullptr,
        [this](const ControlPlaces &places) {
            controlPlaces_ = places;
            actions_.placeControls(places);
        }
    );
    controls->setPlaces(controlPlaces_);
    controls->setNetwork(network_);
    controls->setBluetooth(bluetooth_);
    controls->setBrightness(brightness_);
    controls->setOutput(audio_.output);
    controls->setMedia(media_);
    controls->setDoNotDisturb(quiet_);
    controls->setDark(isDark_);
    controls->setNightShift(isNightShift_);
    controls->setCaptures(captures_);
    return controls;
}

// shortcut: it stays as it was when the menu opened, since a picture of the screen has the menus in it too;
// give `BackdropSourceView` something live when the compositor can say what is behind a window.
void StatusBar::takeDesktop() {
    // From one end to the other, since the pointer can take a menu there, and all of its height, which the
    // notifications have.
    const lightmorph::Rect part{0, 0, bounds().size.width, tallestScreen};
    const auto picture = room_.picture(part);
    const auto presenter = presenter_.lock();
    if (!picture) {
        return;
    }
    const auto image = std::make_shared<ImageView>();
    image->setImage(picture);
    const auto source = BackdropSourceView::create(desktopGroup);
    const auto size = picture->size();
    source->setFrame({part.origin.x, part.origin.y, size.width, size.height});
    image->setFrame({0, 0, size.width, size.height});
    source->contentView()->addSubview(image);
    presenter->view()->insertSubview(source, 0);
    desktop_ = source;
}

std::shared_ptr<View> StatusBar::icon(Menu menu) const {
    return item(menu).button;
}

std::shared_ptr<View> StatusBar::hitTest(lightmorph::Point point) {
    const auto hit = View::hitTest(point);
    return hit.get() == this ? nullptr : hit;
}

void StatusBar::layoutSubviews() {
    View::layoutSubviews();
    double left = edge;
    double right = bounds().size.width - edge;
    const auto place = [&](const Item &item) {
        const bool isProgram = item.menu >= Menu::Program;
        if (item.button->isHidden() && !isProgram) {
            return;
        }
        const auto fitting = item.icon->sizeThatFits({widestTitle, itemHeight});
        const double content = std::min(std::ceil(fitting.width), widestTitle);
        const double width = content + 2 * itemPadding;
        const double x = isLeading(item.menu) ? left : right - width;
        if (isProgram) {
            const bool fits = x >= bounds().size.width / 2 + islandRoom;
            item.button->setHidden(!fits);
            if (!fits) {
                return;
            }
        }
        (isLeading(item.menu) ? left : right) += isLeading(item.menu) ? width : -width;
        item.button->setFrame({x, (bounds().size.height - itemHeight) / 2, width, itemHeight});
        item.icon->setFrame({itemPadding, (itemHeight - fitting.height) / 2, content, fitting.height});
    };
    for (const Item &item : icons_) {
        if (isLeading(item.menu)) {
            place(item);
        }
    }
    for (const Item &item : icons_ | std::views::reverse) {
        if (!isLeading(item.menu)) {
            place(item);
        }
    }
}

} // namespace dewmorph
