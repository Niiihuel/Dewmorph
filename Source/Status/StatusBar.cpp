//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/StatusBar.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Status/StatusIcons.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

// As in the menu bar of a Mac.
constexpr double symbolSize = 15;
constexpr double bluetoothSize = 14;
constexpr double itemHeight = 26;
constexpr double itemPadding = 9;
constexpr double trailing = 8;
constexpr double menuGap = 4;
constexpr double menuMargin = 8;

} // namespace

// An icon, with a capsule behind it while its menu is open.
class StatusBar::Item final : public Control {
    public:
    Item(Menu menu, std::shared_ptr<View> icon) : menu(menu), icon(std::move(icon)) {}

    const Menu menu;
    const std::shared_ptr<View> icon;
    std::function<void()> hovered;

    void install() {
        layer()->setCornerRadius(itemHeight / 2);
        icon->setUserInteractionEnabled(false);
        addSubview(icon);
        const auto hover = std::make_shared<HoverGestureRecognizer>();
        hover->addTarget(std::static_pointer_cast<Item>(shared_from_this()), &Item::hover);
        addGestureRecognizer(hover);
    }

    double width() const {
        return std::ceil(icon->sizeThatFits({100, itemHeight}).width) + 2 * itemPadding;
    }

    protected:
    void stateDidChange() override {
        Control::stateDidChange();
        setBackgroundColor(isSelected() ? Color::white().withAlphaComponent(0.22) : Color::clear());
    }

    void layoutSubviews() override {
        Control::layoutSubviews();
        const auto size = bounds().size;
        const auto fitting = icon->sizeThatFits(size);
        icon->setFrame(
            {(size.width - fitting.width) / 2,
             (size.height - fitting.height) / 2,
             fitting.width,
             fitting.height}
        );
    }

    private:
    void hover(HoverGestureRecognizer &recognizer) {
        if (recognizer.state() == GestureState::Began) {
            hovered();
        }
    }
};

std::shared_ptr<StatusBar> StatusBar::create(double barHeight, StatusActions actions, Room room) {
    std::shared_ptr<StatusBar> bar(new StatusBar());
    bar->barHeight_ = barHeight;
    bar->actions_ = std::move(actions);
    bar->room_ = std::move(room);
    // shortcut: white over any wallpaper, as the island; choose by what is behind when the shell draws the
    // wallpaper too.
    const auto bluetooth = std::make_shared<ImageView>();
    bluetooth->setImage(
        Image::systemNamed(
            "bluetooth", ImageSymbolConfiguration::withPointSize(bluetoothSize, ImageSymbolWeight::Semibold)
        )
    );
    bluetooth->setTintColor(Color::white());
    bar->bluetoothIcon_ = bluetooth;
    bar->batteryIcon_ = BatteryIcon::create();
    bar->wifiIcon_ = WiFiIcon::create(symbolSize);
    bar->addItem(Menu::Bluetooth, "Bluetooth", bar->bluetoothIcon_);
    bar->addItem(Menu::Battery, "Battery", bar->batteryIcon_);
    bar->addItem(Menu::WiFi, "Wi-Fi", bar->wifiIcon_);

    const auto press = std::make_shared<LongPressGestureRecognizer>(0.0);
    press->setCancelsTouchesInView(false);
    press->setSimultaneousRecognition([](const auto &) { return true; });
    press->addTarget(bar, &StatusBar::press);
    bar->addGestureRecognizer(press);
    return bar;
}

void StatusBar::addItem(Menu menu, const char *name, std::shared_ptr<View> icon) {
    const auto item = std::make_shared<Item>(menu, std::move(icon));
    item->install();
    item->setHidden(true);
    item->setAccessibilityLabel(name);
    item->hovered = [this, menu] {
        if (open_ && *open_ != menu) {
            open(menu);
        }
    };
    // With the press, as a Mac does.
    item->addAction(
        [this, menu](const auto &) { open_ == menu ? close() : open(menu); }, ControlEvent::TouchDown
    );
    addSubview(item);
    icons_.push_back(item);
}

void StatusBar::setItem(Menu menu, bool isPresent, std::string value) {
    const auto &item = *std::ranges::find(icons_, menu, [](const auto &each) { return each->menu; });
    item->setAccessibilityValue(std::move(value));
    if (item->isHidden() == isPresent) {
        item->setHidden(!isPresent);
        setNeedsLayout();
    }
    if (!isPresent && open_ == menu) {
        close();
    } else if (open_ == menu) {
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

std::vector<MenuItem> StatusBar::itemsOf(Menu menu) {
    switch (menu) {
        case Menu::Battery:
            return batteryMenu(battery_, actions_);
        case Menu::Bluetooth:
            return bluetoothMenu(bluetooth_, actions_);
        case Menu::WiFi:
            break;
    }
    return networkMenu(network_, actions_, askingFor_, [this](const std::string &network) {
        askingFor_ = network;
        update();
    });
}

void StatusBar::update() {
    if (open_) {
        menu_->setItems(itemsOf(*open_));
    }
}

void StatusBar::open(Menu menu) {
    if (open_ == menu) {
        return;
    }
    if (menu_) {
        hideMenu();
    } else {
        room_.capture(true);
        room_.grow(true);
    }
    open_ = menu;
    askingFor_.clear();
    for (const auto &item : icons_) {
        item->setSelected(item->menu == menu);
    }
    menu_ = MenuPanel::create();
    placeMenu();
    update();
    addSubview(menu_);
    menu_->setRevealed(true);
    if (menu == Menu::WiFi && network_.isOn) {
        actions_.scan();
    }
}

void StatusBar::close() {
    if (!menu_) {
        return;
    }
    hideMenu();
    open_.reset();
    for (const auto &item : icons_) {
        item->setSelected(false);
    }
    room_.capture(false);
}

void StatusBar::hideMenu() {
    const auto menu = std::exchange(menu_, nullptr);
    menu->setUserInteractionEnabled(false);
    menu->setRevealed(false, 0, [weak = weak_from_this(), menu = std::weak_ptr(menu)] {
        if (const auto hidden = menu.lock()) {
            hidden->removeFromSuperview();
        }
        const auto self = std::static_pointer_cast<StatusBar>(weak.lock());
        if (self && !self->menu_) {
            self->room_.grow(false);
        }
    });
}

void StatusBar::press(LongPressGestureRecognizer &recognizer) {
    if (recognizer.state() != GestureState::Began || !menu_) {
        return;
    }
    const auto point = recognizer.locationInView(shared_from_this()).value_or(lightmorph::Point{});
    if (hitTest(point).get() == this) {
        close();
    }
}

std::shared_ptr<View> StatusBar::icon(Menu menu) const {
    return *std::ranges::find(icons_, menu, [](const auto &each) { return each->menu; });
}

std::shared_ptr<View> StatusBar::hitTest(lightmorph::Point point) {
    const auto hit = View::hitTest(point);
    return hit.get() == this && !menu_ ? nullptr : hit;
}

void StatusBar::placeMenu() {
    if (!menu_) {
        return;
    }
    const auto size = bounds().size;
    // Under its icon, and within the screen.
    const auto frame = icon(*open_)->frame();
    const double middle = frame.origin.x + frame.size.width / 2;
    const double right = std::min(size.width - menuMargin, middle + MenuPanel::width / 2);
    const double top = barHeight_ + menuGap;
    menu_->setPlace({right, top}, std::max(0.0, size.height - top - menuMargin));
}

void StatusBar::layoutSubviews() {
    View::layoutSubviews();
    double x = bounds().size.width - trailing;
    for (auto item = icons_.rbegin(); item != icons_.rend(); ++item) {
        if (!(*item)->isHidden()) {
            const double width = (*item)->width();
            x -= width;
            (*item)->setFrame({x, (barHeight_ - itemHeight) / 2, width, itemHeight});
        }
    }
    placeMenu();
}

} // namespace dewmorph
