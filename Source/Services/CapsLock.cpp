//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Services/CapsLock.h"
#include <fstream>

namespace dewmorph {
namespace {
constexpr unsigned pauseInMilliseconds = 250;

} // namespace

std::optional<bool> isCapsLocked(const std::filesystem::path &folder) {
    // The compositor lights them all, so any is good.
    std::error_code error;
    for (const auto &each : std::filesystem::directory_iterator(folder, error)) {
        int value = 0;
        if (each.path().filename().string().ends_with("::capslock") &&
            std::ifstream(each.path() / "brightness") >> value) {
            return value > 0;
        }
    }
    return {};
}

void CapsLock::open(GDBusConnection *) {
    isOpen_ = true;
    look();
}

void CapsLock::close() {
    isOpen_ = false;
}

void CapsLock::setWatching(bool isWatching) {
    perform([this, isWatching] {
        isWatching_ = isWatching;
        look();
    });
}

void CapsLock::look() {
    if (!isOpen_ || !isWatching_ || isWaiting_) {
        return;
    }
    const auto isOn = isCapsLocked("/sys/class/leds");
    if (isOn && isOn_ && *isOn != *isOn_) {
        performOnMainThread([handler = handler_, isNow = *isOn] { (*handler)(isNow); });
    }
    isOn_ = isOn ? isOn : isOn_;
    isWaiting_ = true;
    perform(
        [this] {
            isWaiting_ = false;
            look();
        },
        pauseInMilliseconds
    );
}

} // namespace dewmorph
