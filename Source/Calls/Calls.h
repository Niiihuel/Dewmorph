//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Notifications/NotificationService.h"

namespace dewmorph {

// One that goes on, known by its sound: a program to talk with, or a browser, that hears the microphone and
// sounds at once.
struct Call {
    std::string program;
    // What the program may be called, for its icon and its window.
    std::vector<std::string> names{};
    // Its own, and then those that it is of.
    std::vector<uint32_t> processes{};
    // Of what the others say.
    uint32_t node = 0;

    bool operator==(const Call &) const = default;
};

// The same one as before while it lasts, also when a program to talk with leaves the microphone as it is
// muted there.
std::optional<Call> callOf(const AudioState &audio, const std::optional<Call> &before);

// One that waits for an answer.
struct IncomingCall {
    uint32_t notification = 0;
    // Another one may come in the same notification.
    uint64_t arrival = 0;
    std::string caller;
    std::string program{};
    // What its window is known by.
    std::string entry{};
    std::vector<uint32_t> processes{};
    std::shared_ptr<const morphglass::Image> picture{};
    // The actions of its program. Without the first one a press on the notification is the answer, and
    // without the second one it can only be silenced here.
    std::string accept{};
    std::string decline{};

    bool operator==(const IncomingCall &) const = default;
};

// Longer than any program rings.
inline constexpr std::chrono::seconds longestCalling{45};

// What a notification tells of, if it is a call: it says so in its category, as the specification has it, or
// it is of a program to talk with and its words are those of one.
std::optional<IncomingCall> incomingCallOf(const Notification &notification);

} // namespace dewmorph
