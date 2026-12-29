//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Notifications/NotificationService.h"
#include "Services/Kept.h"

namespace dewmorph {

// Those of the notification center from the last time, the newest first, in a file that only the user can
// read, since it has what others wrote to them. They have no buttons: who sent them is gone. Empty when
// there is none, or it is not what this writes.
std::vector<Notification> keptNotifications(const std::filesystem::path &folder = keptFolder());

// Without those that do not stay.
void keep(const std::vector<Notification> &notifications, const std::filesystem::path &folder = keptFolder());

} // namespace dewmorph
