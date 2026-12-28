//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/StatusBar.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include "Status/StatusIcons.h"
#include <algorithm>
#include <cmath>
#include <ranges>

namespace dewmorph {
namespace {
using namespace morphglass;

// As in the menu bar of a Mac.
constexpr double symbolSize = 15;
constexpr double bluetoothSize = 14;
constexpr double itemHeight = 26;
constexpr double itemPadding = 9;
constexpr double trailing = 8;

constexpr const char *desktopGroup = "Desktop";
// Around the menus, for the glass to bend what is beside it.
constexpr double desktopMargin = 64;

} // namespace

std::shared_ptr<StatusBar>
StatusBar::create(StatusActions actions, Room room, const std::shared_ptr<ViewController> &presenter) {
    std::shared_ptr<StatusBar> bar(new StatusBar());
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
    bar->addItem(Menu::Bluetooth, "Bluetooth", bar->bluetoothIcon_);
    bar->addItem(Menu::Battery, "Battery", bar->batteryIcon_);
    bar->addItem(Menu::WiFi, "Wi-Fi", bar->wifiIcon_);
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
        [this, menu](const auto &) { open(wanted_ == menu ? std::nullopt : std::optional(menu)); },
        ControlEvent::TouchDown
    );
    addSubview(button);
    icons_.push_back({menu, button, std::move(icon)});
}

void StatusBar::hover(HoverGestureRecognizer &gesture) {
    const auto over = std::ranges::find(icons_, gesture.view(), &Item::button);
    if (gesture.state() == GestureState::Began && wanted_ && over != icons_.end()) {
        open(over->menu);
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
    if (!isPresent && wanted_ == menu) {
        open({});
    }
    if (shown_ == menu) {
        update();
    }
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
}

void StatusBar::setBluetooth(BluetoothState state) {
    bluetooth_ = std::move(state);
    bluetoothIcon_->setAlpha(bluetooth_.isOn ? 1 : 0.4);
    setItem(Menu::Bluetooth, bluetooth_.isPresent, bluetooth_.isOn ? "On" : "Off");
}

std::vector<MenuSection> StatusBar::sectionsOf(Menu menu) {
    switch (menu) {
        case Menu::Battery:
            return batteryMenu(battery_, actions_);
        case Menu::Bluetooth:
            return bluetoothMenu(bluetooth_, actions_);
        case Menu::WiFi:
            break;
    }
    return networkMenu(network_, actions_, [this](const std::string &network) { openNetwork(network); });
}

void StatusBar::update() {
    if (!menu_) {
        return;
    }
    menu_->setSections(sectionsOf(*shown_));
    if (!page_) {
        return;
    }
    if (!network_.isOn) {
        closeNetwork();
        return;
    }
    // One that is out of reach for a moment keeps its page, and what is written there.
    const auto network = std::ranges::find(network_.networks, pageNetwork_, &WiFiNetwork::name);
    if (network != network_.networks.end()) {
        page_->setSections(networkPage(*network, actions_, [this] { closeNetwork(); }));
    }
}

void StatusBar::openNetwork(const std::string &name) {
    if (page_) {
        return;
    }
    pageNetwork_ = name;
    page_ = std::make_shared<MenuController>();
    update();
    navigation_->pushViewController(page_);
    if (navigation_->topViewController() != page_) {
        // Another page was still moving.
        page_.reset();
    }
}

void StatusBar::closeNetwork() {
    // It does not while the pages move.
    if (!navigation_->popToRootViewController().empty()) {
        page_.reset();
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
                    bar->page_.reset();
                    bar->shown_.reset();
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
    // A menu that takes another's place has that one's: the screen shows the menus too.
    if (!desktop_) {
        takeDesktop();
    }
    shown_ = wanted_;
    menu_ = std::make_shared<MenuController>();
    update();
    navigation_ = std::make_shared<NavigationController>();
    navigation_->setNavigationBarHidden(true);
    navigation_->setViewControllers({menu_});
    navigation_->setModalPresentationStyle(PresentationStyle::Popover);
    const auto popover = navigation_->popoverPresentationController();
    popover->setSourceView(icon(*shown_));
    popover->setPermittedArrowDirections(PopoverArrowDirection::Up);
    popover->setAdaptsToSheet(false);
    if (desktop_) {
        popover->setBackdropGroupName(desktopGroup);
    } else {
        // Glass is nothing without what is behind it. This is the nearest to a Mac's menu, and it can be read
        // before the compositor blurs what is behind.
        popover->setBackgroundEffect(BlurEffect::effectWithStyle(BlurEffectStyle::SystemThickMaterial));
    }
    // Nearer to the edge of the screen, for the arrow of the last icon to be clear of the corner.
    popover->setPopoverLayoutMargins({10, 10, 10, 6});
    popover->setDelegate(std::static_pointer_cast<StatusBar>(shared_from_this()));
    presenter->present(navigation_, true, [self](bool) {
        if (const auto bar = self()) {
            bar->follow();
        }
    });
    if (shown_ == Menu::WiFi && network_.isOn) {
        actions_.scan();
    }
}

// shortcut: it stays as it was when the menu opened, since a picture of the screen has the menus in it too;
// give `BackdropSourceView` something live when the compositor can say what is behind a window.
void StatusBar::takeDesktop() {
    const auto first =
        std::ranges::find(icons_, false, [](const auto &each) { return each.button->isHidden(); });
    const double left =
        std::max(0.0, std::floor(first->button->frame().origin.x - MenuController::width - desktopMargin));
    const lightmorph::Rect part{
        left,
        0,
        std::floor(bounds().size.width - left),
        bounds().size.height + MenuController::maximumHeight + desktopMargin
    };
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
    double x = bounds().size.width - trailing;
    for (const Item &item : icons_ | std::views::reverse) {
        if (!item.button->isHidden()) {
            const auto fitting = item.icon->sizeThatFits({100, itemHeight});
            const double width = std::ceil(fitting.width) + 2 * itemPadding;
            x -= width;
            item.button->setFrame({x, (bounds().size.height - itemHeight) / 2, width, itemHeight});
            item.icon->setFrame(
                {(width - fitting.width) / 2,
                 (itemHeight - fitting.height) / 2,
                 fitting.width,
                 fitting.height}
            );
        }
    }
}

} // namespace dewmorph
