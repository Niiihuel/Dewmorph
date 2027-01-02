//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Notifications/NotificationCard.h"
#include "Status/StatusBar.h"
#include <algorithm>
#include <ranges>

// The part of the header that lets its icons, and the panels that the controls are in, be changed.
namespace dewmorph {
namespace {
using namespace morphglass;
using Menu = StatusBar::Menu;

// Under the header, for an icon to be taken away.
constexpr double farOut = 16;

constexpr std::array<Menu, ControlLayout::mostPanels> panelMenus{
    Menu::ControlCenter, Menu::SecondPanel, Menu::ThirdPanel, Menu::FourthPanel
};

} // namespace

std::optional<size_t> StatusBar::panelOf(std::optional<Menu> menu) {
    const auto panel = std::ranges::find(panelMenus, menu);
    return panel == panelMenus.end() ? std::nullopt : std::optional<size_t>(panel - panelMenus.begin());
}

StatusBar::Menu StatusBar::menuOfPanel(size_t panel) {
    return panelMenus.at(panel);
}

std::optional<StatusBar::Menu> StatusBar::menuOf(Control control) {
    switch (control) {
        case Control::WiFi:
            return Menu::WiFi;
        case Control::Media:
            return Menu::Media;
        case Control::Bluetooth:
            return Menu::Bluetooth;
        case Control::Focus:
            return Menu::Focus;
        case Control::Dark:
            return Menu::Dark;
        case Control::NightShift:
            return Menu::NightShift;
        case Control::Display:
            return Menu::Display;
        case Control::Sound:
            return Menu::Sound;
        case Control::Screenshot:
            return Menu::Screenshot;
        default:
            return std::nullopt;
    }
}

std::optional<Control> StatusBar::controlOf(Menu menu) {
    const auto control = std::ranges::find(allControls, menu, menuOf);
    return control == allControls.end() ? std::nullopt : std::optional(*control);
}

bool StatusBar::isLeading(Menu menu) {
    return menu <= Menu::Application;
}

void StatusBar::setEditing(bool isEditing) {
    if (isEditing_ == isEditing) {
        return;
    }
    endDrag(false);
    isEditing_ = isEditing;
    pan_->setEnabled(isEditing);
    updatePanels();
    for (const Item &each : icons_) {
        each.button->setNeedsUpdateConfiguration();
    }
    moveIcons();
    // One that is on its way out stays as it is.
    if (!controls_ || wanted_ != shown_) {
        return;
    }
    controls_->setEditing(isEditing);
    const auto from = icon(*shown_);
    anchor_->setFrame(anchorOf(from->frame()));
    const auto popover = navigation_->popoverPresentationController();
    setSource(isEditing ? anchor_ : from);
    popover->setCornerRadius(controls_->cornerRadius());
    updateBackground();
    if (const size_t panel = *panelOf(shown_); !isEditing && panel && isEmptyPanel(layout_.panels[panel])) {
        open({});
    }
}

void StatusBar::editControls() {
    setEditing(true);
    open(Menu::ControlCenter);
}

void StatusBar::pressWhileEditing(Menu menu) {
    if (menu == Menu::AddPanel) {
        for (size_t panel = 1; panel < layout_.panels.size(); ++panel) {
            if (isEmptyPanel(layout_.panels[panel]) && wanted_ != menuOfPanel(panel)) {
                layout_.panels[panel] = emptyPanel();
                open(menuOfPanel(panel));
                return;
            }
        }
    } else if (panelOf(menu)) {
        open(menu);
    }
}

void StatusBar::updatePanels() {
    bool hasRoom = false;
    for (size_t panel = 1; panel < layout_.panels.size(); ++panel) {
        const auto menu = menuOfPanel(panel);
        const bool isThere = !isEmptyPanel(layout_.panels[panel]) || wanted_ == menu;
        setItem(menu, isThere, "");
        hasRoom = hasRoom || !isThere;
    }
    setItem(Menu::AddPanel, isEditing_ && hasRoom, "");
}

void StatusBar::setControlLayout(ControlLayout layout) {
    layout_ = std::move(layout);
    applyHeader(layout_.header);
    updatePanels();
    if (controls_) {
        controls_->setPlaces(layout_.panels[*panelOf(shown_)]);
    }
}

void StatusBar::place(size_t panel, const ControlPlaces &places) {
    layout_.panels[panel] = places;
    actions_.placeControls(layout_);
    updatePanels();
    if (panel && !isEditing_ && isEmptyPanel(places)) {
        open({});
    }
}

void StatusBar::resetLayout() {
    layout_ = {};
    actions_.placeControls(layout_);
    applyHeader({});
    moveIcons();
    if (panelOf(wanted_) == 0) {
        updatePanels();
        animateCards(*this, [this] { controls_->setPlaces({}); });
    } else {
        // The one that is open is gone.
        open({});
    }
}

std::vector<HeaderPlace> StatusBar::headerNow() const {
    std::vector<HeaderPlace> header;
    for (const Item &each : icons_) {
        if (!isLeading(each.menu)) {
            header.push_back({each.name, each.isIn});
        }
    }
    return header;
}

void StatusBar::applyHeader(const std::vector<HeaderPlace> &header) {
    const auto placeOf = [&](const Item &item) {
        auto place = std::ranges::find(header, item.name, &HeaderPlace::name);
        if (place == header.end() && item.menu == Menu::Search) {
            // A place kept before there was one is beside the Control Center.
            place = std::ranges::find(header, "controls", &HeaderPlace::name);
        }
        const auto number = static_cast<int64_t>(item.menu);
        // The newest of the programs is the first, and what has no place goes before what has one.
        return std::tuple(
            !isLeading(item.menu),
            place == header.end() ? -1 : place - header.begin(),
            (item.menu >= Menu::Program || isPlugin(item.menu)) ? -number : number
        );
    };
    std::ranges::stable_sort(icons_, {}, placeOf);
    for (Item &each : icons_) {
        if (controlOf(each.menu)) {
            const auto place = std::ranges::find(header, each.name, &HeaderPlace::name);
            each.isIn = place == header.end() ? each.menu >= Menu::Bluetooth : place->isIn;
            each.button->setHidden(!each.isShown());
        }
    }
    setNeedsLayout();
}

void StatusBar::moveIcons() {
    setNeedsLayout();
    animateCards(*this, [this] { layoutIfNeeded(); });
}

void StatusBar::drag(PanGestureRecognizer &gesture) {
    const auto self = shared_from_this();
    const auto point = gesture.locationInView(self);
    const auto state = gesture.state();
    if (state == GestureState::Began && point) {
        const lightmorph::Point start{point->x - gesture.translation().x, point->y - gesture.translation().y};
        const auto from = std::ranges::find_if(icons_, [&](const Item &each) {
            const auto frame = each.button->frame();
            return !isLeading(each.menu) && each.menu != Menu::AddPanel && !each.button->isHidden() &&
                   start.x >= frame.origin.x && start.x < frame.origin.x + frame.size.width;
        });
        if (from != icons_.end()) {
            beginDrag(from->menu, false);
            moveDrag(*point);
        }
    } else if (state == GestureState::Changed && point && drag_) {
        moveDrag(*point);
    } else if (
        state == GestureState::Ended || state == GestureState::Cancelled || state == GestureState::Failed
    ) {
        endDrag(state == GestureState::Ended);
    }
}

bool StatusBar::dragControl(Control control, lightmorph::Point point) {
    const double start = bounds().size.width / 2 + islandRoom;
    const bool isOver = point.y >= 0 && point.y < bounds().size.height && point.x >= start;
    const auto menu = menuOf(control);
    if (!menu) {
        return false;
    }
    if (!drag_) {
        const Item &own = item(*menu);
        // The icons of the programs leave their room to the others.
        double used = own.isShown() ? 0 : takenBy(own);
        for (const Item &each : icons_) {
            used += each.isShown() && !isLeading(each.menu) && !isPlugin(each.menu) &&
                            each.menu < Menu::Program
                        ? takenBy(each)
                        : 0;
        }
        if (!isOver || !own.isPresent || used > bounds().size.width - edge - start) {
            return false;
        }
        beginDrag(own.menu, true);
    } else if (!isOver) {
        endDrag(false);
        return false;
    }
    moveDrag(point);
    return true;
}

void StatusBar::beginDrag(Menu menu, bool isFromPanel) {
    drag_ = Drag{.menu = menu, .isFromPanel = isFromPanel, .before = headerNow()};
    Item &own = item(menu);
    own.isIn = true;
    own.button->setHidden(false);
}

void StatusBar::moveDrag(lightmorph::Point point) {
    drag_->point = point;
    const bool isOut = !drag_->isFromPanel && point.y > bounds().size.height + farOut;
    // Its place among the others, which are seen as if it were not there.
    double right = bounds().size.width - edge;
    auto place = std::ranges::find_if_not(icons_, isLeading, &Item::menu);
    for (const Item &each : icons_ | std::views::reverse) {
        if (isLeading(each.menu) || each.menu == drag_->menu || !each.isShown()) {
            continue;
        }
        const double width = widthOf(each);
        if (point.x > nextIcon(right, width) + width / 2) {
            place = std::next(std::ranges::find(icons_, each.menu, &Item::menu));
            break;
        }
        right -= takenBy(each);
    }
    const auto from = std::ranges::find(icons_, drag_->menu, &Item::menu);
    const bool isMoved = isOut != drag_->isOut || (place != from && place != std::next(from));
    drag_->isOut = isOut;
    if (from < place) {
        std::rotate(from, std::next(from), place);
    } else {
        std::rotate(place, from, std::next(from));
    }
    if (isMoved) {
        moveIcons();
    } else {
        setNeedsLayout();
        layoutIfNeeded();
    }
}

void StatusBar::endDrag(bool stays) {
    if (!drag_) {
        return;
    }
    const Drag drag = *std::exchange(drag_, {});
    // What is not a control or a plugin cannot be brought back, so it does not leave.
    if (!stays || (drag.isOut && !controlOf(drag.menu) && !isPlugin(drag.menu))) {
        applyHeader(drag.before);
        moveIcons();
        return;
    }
    if (drag.isOut) {
        if (isPlugin(drag.menu)) {
            if (const PluginItem *p = plugin(drag.menu); p && actions_.plugins.setEnabled) {
                actions_.plugins.setEnabled(p->manifest.id, false);
            }
            Item &own = item(drag.menu);
            own.isIn = false;
            own.button->setHidden(true);
            moveIcons();
            return;
        }
        Item &own = item(drag.menu);
        own.isIn = false;
        own.button->setHidden(true);
        // It may be brought to the panel.
        const auto there = controls_ ? convertPointToView(drag.point, controls_->view())
                                     : std::optional<lightmorph::Point>();
        if (there) {
            controls_->put(*controlOf(drag.menu), *there);
        }
    }
    if (const auto now = headerNow(); now != drag.before) {
        layout_.header = mergedHeader(layout_.header, now);
        actions_.placeControls(layout_);
    }
    moveIcons();
}

} // namespace dewmorph
