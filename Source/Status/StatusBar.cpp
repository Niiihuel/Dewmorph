//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/StatusBar.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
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

constexpr const char *desktopGroup = "Desktop";
// Around the menus, for the glass to bend what is beside it.
constexpr double desktopMargin = 64;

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

void StatusBar::addItem(Menu menu, const char *name, std::shared_ptr<View> icon) {
    const auto item = std::make_shared<Item>(menu, std::move(icon));
    item->install();
    item->setHidden(true);
    item->setAccessibilityLabel(name);
    item->hovered = [this, menu] {
        if (wanted_ && *wanted_ != menu) {
            open(menu);
        }
    };
    // With the press, as a Mac does.
    item->addAction(
        [this, menu](const auto &) { open(wanted_ == menu ? std::nullopt : std::optional(menu)); },
        ControlEvent::TouchDown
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
    if (menu_) {
        menu_->setItems(itemsOf(*shown_));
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
        item->setSelected(item->menu == menu);
    }
    follow();
}

void StatusBar::follow() {
    const auto presenter = presenter_.lock();
    if (!presenter) {
        return;
    }
    const auto self = [weak = weak_from_this()] { return std::static_pointer_cast<StatusBar>(weak.lock()); };
    if (menu_) {
        if (shown_ != wanted_) {
            // Another one takes its place at once.
            menu_->dismiss(!wanted_, [self](bool completed) {
                if (const auto bar = self(); bar && completed) {
                    bar->menu_.reset();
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
    askingFor_.clear();
    menu_ = std::make_shared<MenuController>(desktop_ != nullptr);
    update();
    menu_->setModalPresentationStyle(PresentationStyle::Popover);
    const auto popover = menu_->popoverPresentationController();
    popover->setSourceView(icon(*shown_));
    popover->setPermittedArrowDirections(PopoverArrowDirection::Up);
    popover->setAdaptsToSheet(false);
    if (desktop_) {
        popover->setBackdropGroupName(desktopGroup);
    } else {
        // Glass is nothing without what is behind it.
        popover->setBackgroundEffect(MenuController::material());
    }
    // Nearer to the edge of the screen, for the arrow of the last icon to be clear of the corner.
    popover->setPopoverLayoutMargins({10, 10, 10, 6});
    popover->setDelegate(std::static_pointer_cast<StatusBar>(shared_from_this()));
    presenter->present(menu_, true, [self](bool) {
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
    const auto first = std::ranges::find(icons_, false, [](const auto &each) { return each->isHidden(); });
    const double left =
        std::max(0.0, std::floor((*first)->frame().origin.x - MenuController::width - desktopMargin));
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
    return *std::ranges::find(icons_, menu, [](const auto &each) { return each->menu; });
}

std::shared_ptr<View> StatusBar::hitTest(lightmorph::Point point) {
    const auto hit = View::hitTest(point);
    return hit.get() == this ? nullptr : hit;
}

void StatusBar::layoutSubviews() {
    View::layoutSubviews();
    double x = bounds().size.width - trailing;
    for (auto item = icons_.rbegin(); item != icons_.rend(); ++item) {
        if (!(*item)->isHidden()) {
            const double width = (*item)->width();
            x -= width;
            (*item)->setFrame({x, (bounds().size.height - itemHeight) / 2, width, itemHeight});
        }
    }
}

} // namespace dewmorph
