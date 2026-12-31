//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/Clock.h"
#include "Appearance/AppearanceService.h"
#include <format>
#include <langinfo.h>
#include <locale.h>

namespace dewmorph {

morphglass::CalendarLocale regionalDates() {
    // The words are of the language of the shell, and the rest of the region.
    auto dates = morphglass::CalendarLocale::current();
    const auto chosen = chosenClock();
    const locale_t region = newlocale(LC_TIME_MASK, "", nullptr);
    if (!region) {
        dates.uses24HourClock = chosen.value_or(dates.uses24HourClock);
        return dates;
    }
    const std::string time = nl_langinfo_l(T_FMT, region);
    dates.uses24HourClock = chosen.value_or(
        time.find("%r") == std::string::npos && time.find("%I") == std::string::npos &&
        time.find("%l") == std::string::npos
    );
    // The one that comes first.
    const std::string date = nl_langinfo_l(D_FMT, region);
    const auto first = date.find_first_of("mbBdeyYFD", date.find('%'));
    if (first != std::string::npos) {
        using Order = morphglass::CalendarLocale::DateOrder;
        const char part = date[first];
        dates.dateOrder = part == 'd' || part == 'e'                  ? Order::DayMonthYear
                          : part == 'y' || part == 'Y' || part == 'F' ? Order::YearMonthDay
                                                                      : Order::MonthDayYear;
    }
#ifdef __GLIBC__
    // It counts from 1, which is the day of a week that the region names: a Sunday or a Monday.
    const auto start = reinterpret_cast<uintptr_t>(nl_langinfo_l(_NL_TIME_WEEK_1STDAY, region));
    const unsigned day = static_cast<unsigned char>(*nl_langinfo_l(_NL_TIME_FIRST_WEEKDAY, region));
    dates.firstWeekday = std::chrono::weekday((day - 1 + (static_cast<unsigned>(start) == 19971201)) % 7);
#endif
    freelocale(region);
    return dates;
}

namespace {

std::string dayText(std::chrono::local_seconds date, const morphglass::CalendarLocale &locale) {
    const std::chrono::year_month_day day(std::chrono::floor<std::chrono::days>(date));
    const std::string month = locale.shortMonths[static_cast<unsigned>(day.month()) - 1];
    const std::string number = std::to_string(static_cast<unsigned>(day.day()));
    const bool isDayFirst = locale.dateOrder == morphglass::CalendarLocale::DateOrder::DayMonthYear;
    return isDayFirst ? number + " " + month : month + " " + number;
}

std::string timeText(std::chrono::local_seconds date, const morphglass::CalendarLocale &locale) {
    const std::chrono::hh_mm_ss time(date - std::chrono::floor<std::chrono::days>(date));
    return locale.time(static_cast<int>(time.hours().count()), static_cast<int>(time.minutes().count()));
}

} // namespace

std::string dateText(std::chrono::local_seconds date, const morphglass::CalendarLocale &locale) {
    const std::chrono::weekday day(std::chrono::floor<std::chrono::days>(date));
    return locale.shortWeekdays[day.c_encoding()] + " " + dayText(date, locale);
}

std::string faceText(std::chrono::local_seconds date, const morphglass::CalendarLocale &locale) {
    const std::string time = timeText(date, locale);
    // What follows the numbers is whether it is the morning.
    return time.substr(0, time.find_first_not_of("0123456789:"));
}

std::string clockText(
    std::chrono::local_seconds date,
    const morphglass::CalendarLocale &locale,
    bool showsDate,
    bool showsSeconds
) {
    std::string time = timeText(date, locale);
    if (showsSeconds) {
        const auto seconds = date - std::chrono::floor<std::chrono::minutes>(date);
        // Before whether it is the morning.
        time.insert(faceText(date, locale).size(), std::format(":{:02}", seconds.count()));
    }
    return showsDate ? dateText(date, locale) + "  " + time : time;
}

std::string momentText(
    std::chrono::local_seconds date, std::chrono::local_seconds now, const morphglass::CalendarLocale &locale
) {
    using std::chrono::days;
    return std::chrono::floor<days>(date) == std::chrono::floor<days>(now) ? timeText(date, locale)
                                                                           : dayText(date, locale);
}

} // namespace dewmorph
