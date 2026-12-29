//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Media/MediaSound.h"
#include <algorithm>
#include <array>
#include <gio/gio.h>
#include <string_view>
#include <tuple>

namespace dewmorph {
namespace {

bool isSame(std::string_view one, std::string_view other) {
    return std::ranges::equal(one, other, [](char a, char b) {
        return g_ascii_tolower(a) == g_ascii_tolower(b);
    });
}

// As PipeWire and PulseAudio call what is not music nor a video.
bool isOther(const std::string &role) {
    constexpr std::array<std::string_view, 6> roles{
        "Communication", "phone", "Notification", "event", "Accessibility", "a11y"
    };
    return std::ranges::any_of(roles, [&](std::string_view each) { return isSame(role, each); });
}

// Such as `firefox` in `org.mozilla.firefox`.
std::string_view lastPart(std::string_view name) {
    return name.substr(name.rfind('.') + 1);
}

bool isNamed(const AudioPlayback &playback, const std::vector<std::string> &names) {
    return std::ranges::any_of(playback.names, [&](const std::string &own) {
        return std::ranges::any_of(names, [&](const std::string &name) {
            return isSame(own, name) || isSame(lastPart(own), lastPart(name));
        });
    });
}

} // namespace

std::optional<uint32_t> soundOf(const MediaItem &item, const std::vector<AudioPlayback> &playbacks) {
    std::vector<const AudioPlayback *> known;
    const auto find = [&](const auto &isIts) {
        for (const AudioPlayback &each : playbacks) {
            if (each.isRunning && !isOther(each.role) && isIts(each)) {
                known.push_back(&each);
            }
        }
    };
    if (item.process) {
        // A browser may play it in a process that it starts.
        find([&](const AudioPlayback &each) {
            return std::ranges::find(each.processes, item.process) != each.processes.end();
        });
    }
    if (known.empty()) {
        // One in a sandbox speaks through another process.
        find([&](const AudioPlayback &each) { return isNamed(each, item.iconNames); });
    }
    if (known.empty()) {
        return std::nullopt;
    }
    // A tab names its sound as itself, and otherwise it is the last one that began.
    return (
               *std::ranges::max_element(known, {}, [&](const AudioPlayback *each) {
                   const bool isTitled =
                       !item.title.empty() && each->title.find(item.title) != std::string::npos;
                   return std::tuple(isTitled, each->order);
               })
    )->node;
}

} // namespace dewmorph
