//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include <string>

namespace dewmorph {

// How the region of the user writes dates, with the names in the language of the shell.
morphglass::CalendarLocale regionalDates();

// As in the menu bar of a Mac: "Mon Dec 28  9:41 AM", or "Mon 28 Dec  21:41".
std::string clockText(std::chrono::local_seconds date, const morphglass::CalendarLocale &locale);

// The time of something that was today, and the day of what was before.
std::string momentText(
    std::chrono::local_seconds date, std::chrono::local_seconds now, const morphglass::CalendarLocale &locale
);

} // namespace dewmorph
