//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <chrono>

namespace dewmorph {

// Whether the user left Bluetooth off. BlueZ turns it on each time that the computer starts, and when the
// radio comes back from a sleep, so somebody has to remember it.
class BluetoothMemory {
    public:
    using Time = std::chrono::steady_clock::time_point;

    explicit BluetoothMemory(bool isOff) : isOff_(isOff) {}

    bool isOff() const {
        return isOff_;
    }

    // By the user, here.
    void choose(bool isOn) {
        isOff_ = !isOn;
    }

    // After each change of the radio: whether it has to be turned off again. What changes later than a moment
    // after it comes is of the user too, with another program.
    bool mustTurnOff(bool isPresent, bool isOn, Time now) {
        if (!isPresent) {
            isPresent_ = false;
            return false;
        }
        if (!isPresent_) {
            isPresent_ = true;
            since_ = now;
        }
        if (now - since_ < settling) {
            return isOff_ && isOn;
        }
        isOff_ = !isOn;
        return false;
    }

    private:
    static constexpr std::chrono::seconds settling{8};

    bool isOff_;
    bool isPresent_ = false;
    Time since_{};
};

} // namespace dewmorph
