//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <string>
#include <vector>

namespace dewmorph {

struct BatteryState {
    // Whether the computer has one.
    bool isPresent = false;
    // From 0 to 1.
    double level = 0;
    bool isPluggedIn = false;
    bool isCharging = false;
    bool isFull = false;
    // Until it is full while it charges, and until it is empty otherwise. 0 when nobody knows.
    int minutesLeft = 0;
    // Of what it held when it was new, from 0 to 1. 0 when nobody knows.
    double health = 0;
    // In watt-hours: what it holds now and what it did.
    double fullCharge = 0;
    double designCharge = 0;
    // How many times it was charged. 0 when it does not say.
    int cycles = 0;
    // What it gives or takes, in watts.
    double power = 0;
    // Whether it can be left short of full, for it to last more years, and whether it is.
    bool canLimitCharge = false;
    bool isChargeLimited = false;
    // Where it stops then, from 0 to 1. 0 when nobody knows.
    double chargeLimit = 0;
    // Of power-profiles-daemon: the ones there are, from the quietest on, and the one in use.
    std::vector<std::string> modes{};
    std::string mode{};

    bool operator==(const BatteryState &) const = default;
};

// The battery of the computer through UPower, with asusd for where the charge ends in an Asus, and how much
// power it uses through power-profiles-daemon.
class BatteryService final : public SystemService {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const BatteryState &)>;

    explicit BatteryService(Handler changed);

    ~BatteryService() override;

    void setMode(std::string mode);

    void setChargeLimited(bool isLimited);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    struct Connection;

    void read();

    const std::shared_ptr<Handler> handler_;
    BatteryState state_;
    std::unique_ptr<Connection> connection_;
};

} // namespace dewmorph
