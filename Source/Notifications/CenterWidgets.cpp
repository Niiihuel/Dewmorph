//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Notifications/CenterWidgets.h"
#include "Applications/ApplicationIcon.h"
#include "Language/Language.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Morphglass/Views/CalendarView/CalendarView.h"
#include "Morphglass/Views/Gauge/Gauge.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Status/Clock.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <format>
#include <numbers>
#include <sstream>

namespace dewmorph {

using namespace morphglass;
using namespace std::chrono_literals;

namespace {

constexpr const char *widgetsName = "center-widgets";
constexpr const char *desktopName = "desktop-widgets-";
// What no name has.
constexpr char chargeEnd = '\x1e';
constexpr char partEnd = '\x1f';
constexpr size_t mostCharges = 4;
constexpr double lowLevel = 0.2;

// That of the theme, or a symbol in a theme that has none.
std::shared_ptr<const Image> iconOf(const std::vector<std::string> &names, const char *symbol) {
    const auto icon = applicationIcon(names);
    return icon ? icon
                : Image::systemNamed(symbol, ImageSymbolConfiguration::withPointSize(16))
                      ->withTintColor(Color::label());
}

std::shared_ptr<Label> makeText(const std::string &text, double size, FontWeight weight, const Color &color) {
    const auto label = std::make_shared<Label>();
    label->setText(text);
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    label->setTextAlignment(TextAlignment::Center);
    return label;
}

// The month of today, with the days in the order of the region.
std::shared_ptr<View> makeMonth(lightmorph::Size size) {
    const auto view = std::make_shared<View>();
    const auto dates = regionalDates();
    const auto today = currentCalendarDay();
    const double column = size.width / 7;
    const double row = size.height / 7;
    const auto place = [&](const std::shared_ptr<View> &child, unsigned cell, double line) {
        child->setFrame({(cell % 7) * column, line * row, column, row});
        view->addSubview(child);
    };
    const auto title =
        makeText(dates.months[unsigned(today.month()) - 1], 11, FontWeight::Semibold, Color::systemRed());
    title->setTextAlignment(TextAlignment::Left);
    title->setFrame({3, 0, size.width - 3, row});
    view->addSubview(title);
    const std::chrono::sys_days first{today.year() / today.month() / 1};
    const unsigned start = (std::chrono::weekday(first) - dates.firstWeekday).count();
    const unsigned last = unsigned((today.year() / today.month() / std::chrono::last).day());
    // A month may take six rows, and then it is without the letters of the days.
    const unsigned rows = (start + last + 6) / 7;
    const double top = rows > 5 ? 1 : 2;
    for (unsigned day = 0; day < 7 && rows <= 5; ++day) {
        const auto &name = dates.shortWeekdays[(dates.firstWeekday.c_encoding() + day) % 7];
        // The first letter, which may take more than a byte.
        size_t end = 1;
        while (end < name.size() && (static_cast<unsigned char>(name[end]) & 0xC0) == 0x80) {
            ++end;
        }
        place(makeText(name.substr(0, end), 9, FontWeight::Semibold, Color::secondaryLabel()), day, 1);
    }
    for (unsigned day = 1; day <= last; ++day) {
        const unsigned cell = start + day - 1;
        const double line = top + cell / 7;
        const bool isToday = day == unsigned(today.day());
        const unsigned weekday = (dates.firstWeekday.c_encoding() + cell) % 7;
        if (isToday) {
            const double side = std::min(column, row);
            const auto circle = ShapeView::create(Shape::circle(), Color::systemRed());
            circle->setFrame(
                {(cell % 7 + 0.5) * column - side / 2, (line + 0.5) * row - side / 2, side, side}
            );
            view->addSubview(circle);
        }
        place(
            makeText(
                std::to_string(day),
                10,
                FontWeight::Medium,
                isToday                        ? Color::white()
                : weekday == 0 || weekday == 6 ? Color::secondaryLabel()
                                               : Color::label()
            ),
            cell,
            line
        );
    }
    return view;
}

Widget calendarWidget() {
    static const auto icon =
        iconOf({"org.gnome.Calendar", "office-calendar", "x-office-calendar"}, "calendar");
    Widget result;
    result.kind = "calendar";
    result.application = tr("Calendar");
    result.applicationImage = icon;
    result.name = tr("Month");
    result.description = tr("The days of this month.");
    result.families = {WidgetFamily::Small, WidgetFamily::Large};
    result.timeline = [](const WidgetContext &, const auto &answer) {
        const auto now = std::chrono::system_clock::now();
        const auto tomorrow = std::chrono::floor<std::chrono::days>(currentCalendarDate()) + 24h;
        answer(
            {.entries =
                 {{now,
                   [](const WidgetContext &context) -> std::shared_ptr<View> {
                       if (context.family == WidgetFamily::Small) {
                           return makeMonth(context.size);
                       }
                       // Its months can be gone through.
                       const auto calendar = std::make_shared<CalendarView>();
                       calendar->setLocale(regionalDates());
                       calendar->setWantsDecorations(false);
                       return calendar;
                   }}},
             .reloadDate = now + (tomorrow - currentCalendarDate())}
        );
    };
    return result;
}

// The face of a clock, as the widget of a Mac.
std::shared_ptr<View> makeFace(lightmorph::Size size, std::chrono::system_clock::time_point date) {
    const auto view = std::make_shared<View>();
    const double side = std::min(size.width, size.height);
    const lightmorph::Point middle{size.width / 2, size.height / 2};
    const auto face = ShapeView::create(Shape::circle(), Color::white());
    face->setFrame({middle.x - side / 2, middle.y - side / 2, side, side});
    view->addSubview(face);
    const auto ink = Color(lightmorph::Color{0.1F, 0.1F, 0.11F, 1});
    for (int hour = 1; hour <= 12; ++hour) {
        const double angle = hour * std::numbers::pi / 6;
        const double away = side * 0.39;
        const auto number = makeText(std::to_string(hour), side * 0.11, FontWeight::Semibold, ink);
        number->setFrame(
            {middle.x + std::sin(angle) * away - 12, middle.y - std::cos(angle) * away - 9, 24, 18}
        );
        view->addSubview(number);
    }
    const auto local = std::chrono::current_zone()->to_local(date);
    const double minutes =
        std::chrono::duration<double, std::ratio<60>>(local - std::chrono::floor<std::chrono::days>(local))
            .count();
    // From the middle to where it tells, and a little to the other side.
    const auto add = [&](double angle, double length, double thickness) {
        const auto hand = ShapeView::create(Shape::capsule(), ink);
        hand->setBounds({0, 0, thickness, length});
        const double out = length / 2 - thickness;
        hand->setCenter({middle.x + std::sin(angle) * out, middle.y - std::cos(angle) * out});
        hand->setTransform(lightmorph::Transform3D::rotation(angle, 0, 0, 1));
        view->addSubview(hand);
    };
    add(minutes / 720 * 2 * std::numbers::pi, side * 0.28, side * 0.045);
    add(std::fmod(minutes, 60) / 60 * 2 * std::numbers::pi, side * 0.42, side * 0.035);
    const auto pin = ShapeView::create(Shape::circle(), Color::systemOrange());
    const double dot = side * 0.06;
    pin->setFrame({middle.x - dot / 2, middle.y - dot / 2, dot, dot});
    view->addSubview(pin);
    view->setIsAccessibilityElement(true);
    view->setAccessibilityLabel(clockText(std::chrono::floor<std::chrono::seconds>(local), regionalDates()));
    return view;
}

Widget clockWidget() {
    static const auto icon = iconOf({"org.gnome.clocks", "preferences-system-time", "clock"}, "clock.fill");
    Widget result;
    result.kind = "clock";
    result.application = tr("Clock");
    result.applicationImage = icon;
    result.name = tr("Clock");
    result.description = tr("The time on a face.");
    result.families = {WidgetFamily::Small};
    result.makeBackground = [](const WidgetContext &) {
        const auto view = std::make_shared<View>();
        view->setBackgroundColor(Color(lightmorph::Color{0.11F, 0.11F, 0.12F, 1}));
        return view;
    };
    result.timeline = [](const WidgetContext &, const auto &answer) {
        WidgetTimeline timeline;
        const auto first = std::chrono::floor<std::chrono::minutes>(std::chrono::system_clock::now());
        for (int minute = 0; minute < 60; ++minute) {
            const WidgetEntry::Date date = first + minute * 1min;
            timeline.entries.push_back({date, [date](const WidgetContext &context) {
                                            return makeFace(context.size, date);
                                        }});
        }
        answer(std::move(timeline));
    };
    return result;
}

// Rings in two rows, or in one when it is wide, as the widget of a Mac.
std::shared_ptr<View> makeCharges(const WidgetContext &context, const std::vector<Charge> &charges) {
    const auto view = std::make_shared<View>();
    const auto size = context.size;
    if (charges.empty()) {
        const auto text = makeText(tr("No Batteries"), 13, FontWeight::Medium, Color::secondaryLabel());
        text->setFrame({0, 0, size.width, size.height});
        view->addSubview(text);
        return view;
    }
    const bool isWide = context.family == WidgetFamily::Medium;
    const double side = 56;
    for (size_t index = 0; index < mostCharges; ++index) {
        const double left =
            isWide ? double(index) * (size.width - side) / 3 : double(index % 2) * (size.width - side);
        const double top = isWide ? 14 : double(index / 2) * (size.height - side);
        const bool isThere = index < charges.size();
        const auto ring = std::make_shared<Gauge>();
        ring->setGaugeStyle(GaugeStyle::AccessoryCircularCapacity);
        ring->setFrame({left, top, side, side});
        view->addSubview(ring);
        if (!isThere) {
            ring->setAlpha(0.5F);
            ring->setIsAccessibilityElement(false);
            continue;
        }
        const Charge &charge = charges[index];
        const std::string level = std::to_string(std::lround(charge.level * 100)) + "%";
        ring->setTitle(charge.name);
        ring->setValue(charge.level);
        ring->setTintColors(
            {charge.level <= lowLevel && !charge.isCharging ? Color::systemRed() : Color::systemGreen()}
        );
        ring->setAccessibilityLabel(charge.name);
        ring->setAccessibilityValue(level);
        const auto icon = std::make_shared<ImageView>(Image::systemNamed(
            charge.symbol, ImageSymbolConfiguration::withPointSize(17, ImageSymbolWeight::Medium)
        ));
        icon->setTintColor(Color::label());
        icon->setContentGravity(lightmorph::ContentGravity::Center);
        icon->setFrame(ring->frame());
        view->addSubview(icon);
        if (charge.isCharging) {
            const auto bolt = std::make_shared<ImageView>(Image::systemNamed(
                "bolt.fill", ImageSymbolConfiguration::withPointSize(9, ImageSymbolWeight::Bold)
            ));
            bolt->setTintColor(Color::systemGreen());
            bolt->setContentGravity(lightmorph::ContentGravity::Center);
            bolt->setFrame({left + side / 2 - 7, top - 5, 14, 14});
            view->addSubview(bolt);
        }
        if (isWide) {
            const auto text = makeText(level, 20, FontWeight::Regular, Color::label());
            text->setFrame({left - 8, top + side + 12, side + 16, 26});
            view->addSubview(text);
        }
    }
    return view;
}

Widget batteriesWidget(std::function<std::vector<Charge>()> charges) {
    static const auto icon =
        iconOf({"org.gnome.PowerStats", "preferences-system-power", "battery"}, "battery.100percent");
    Widget result;
    result.kind = "batteries";
    result.application = tr("Batteries");
    result.applicationImage = icon;
    result.name = tr("Batteries");
    result.description = tr("The charge of this computer and of its devices.");
    result.families = {WidgetFamily::Small, WidgetFamily::Medium};
    result.timeline = [charges = std::move(charges)](const WidgetContext &, const auto &answer) {
        answer(
            {.entries =
                 {{std::chrono::system_clock::now(),
                   [charges](const WidgetContext &context) { return makeCharges(context, charges()); }}},
             .reloads = false}
        );
    };
    return result;
}

} // namespace

CenterLayout keptCenterLayout(const std::filesystem::path &folder) {
    CenterLayout layout;
    const std::string text = keptText(widgetsName, folder);
    if (text.empty()) {
        return layout;
    }
    layout.widgets.clear();
    std::istringstream words(text);
    for (std::string word; std::getline(words, word, ';');) {
        std::istringstream parts(word);
        CenterWidget widget;
        int family = 0;
        if (parts >> widget.kind >> family && family >= 0 && family <= int(WidgetFamily::Large)) {
            widget.family = WidgetFamily(family);
            layout.widgets.push_back(widget);
        }
    }
    return layout;
}

void keep(const CenterLayout &layout, const std::filesystem::path &folder) {
    // Without any, it is not that of who never chose.
    std::string text = ";";
    for (const CenterWidget &widget : layout.widgets) {
        text += widget.kind + " " + std::to_string(int(widget.family)) + ";";
    }
    keep({}, folder, {{widgetsName, text}});
}

std::string lineOf(const std::vector<Charge> &charges) {
    std::string line;
    for (const Charge &each : charges) {
        line += each.symbol + partEnd + each.name + partEnd + std::to_string(each.level) + partEnd +
                (each.isCharging ? "1" : "0") + chargeEnd;
    }
    std::ranges::replace(line, '\n', ' ');
    return line;
}

std::vector<Charge> chargesOf(const std::string &line) {
    std::vector<Charge> result;
    std::istringstream all(line);
    for (std::string one; std::getline(all, one, chargeEnd);) {
        std::istringstream parts(one);
        Charge charge;
        std::string level;
        std::string isCharging;
        if (std::getline(parts, charge.symbol, partEnd) && std::getline(parts, charge.name, partEnd) &&
            std::getline(parts, level, partEnd) && std::getline(parts, isCharging)) {
            charge.level = std::strtod(level.c_str(), nullptr);
            charge.isCharging = isCharging == "1";
            result.push_back(std::move(charge));
        }
    }
    return result;
}

std::vector<WidgetPlacement>
keptDesktopWidgets(const std::string &screen, const std::filesystem::path &folder) {
    std::vector<WidgetPlacement> result;
    std::istringstream words(keptText((desktopName + screen).c_str(), folder));
    for (std::string word; std::getline(words, word, ';');) {
        std::istringstream parts(word);
        WidgetPlacement widget{.identifier = std::to_string(result.size() + 1)};
        int family = 0;
        if (parts >> widget.kind >> family >> widget.origin.x >> widget.origin.y && family >= 0 &&
            family <= int(WidgetFamily::ExtraLarge)) {
            widget.family = WidgetFamily(family);
            result.push_back(std::move(widget));
        }
    }
    return result;
}

void keepDesktopWidgets(
    const std::vector<WidgetPlacement> &widgets,
    const std::string &screen,
    const std::filesystem::path &folder
) {
    std::string text;
    for (const WidgetPlacement &each : widgets) {
        text += std::format(
            "{} {} {} {};", each.kind, int(each.family), std::lround(each.origin.x), std::lround(each.origin.y)
        );
    }
    keep({}, folder, {{desktopName + screen, text}});
}

std::vector<Widget> centerWidgets(std::function<std::vector<Charge>()> charges) {
    return {calendarWidget(), clockWidget(), batteriesWidget(std::move(charges))};
}

} // namespace dewmorph
