//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <sys/types.h>

namespace dewmorph {

// What went through a connection since it was open, in bytes.
struct Traffic {
    uint64_t received = 0;
    uint64_t sent = 0;
};

// In bytes each second.
struct Flow {
    double received = 0;
    double sent = 0;

    bool operator==(const Flow &) const = default;
};

// The connections of TCP by the number of their socket, which the kernel tells to anyone. Those from the
// computer to itself are only for the tests.
std::map<uint64_t, Traffic> readConnections(bool hasLocal = false);

// All that each program sends and receives, in bytes each second, as `nethogs` tells: also what is not of
// TCP. It has to be there with the permission to look at what goes through the network, which only an
// administrator gives (see the README).
class PacketWatcher final {
    public:
    PacketWatcher();

    ~PacketWatcher();

    PacketWatcher(const PacketWatcher &) = delete;

    PacketWatcher &operator=(const PacketWatcher &) = delete;

    bool isWorking() const {
        return output_ >= 0;
    }

    // By the number of the program, as it was the last time that it told.
    const std::map<int, Flow> &read();

    // Takes the whole reports out of a text, and leaves the one that is still being written. The programs of
    // the last one replace the others.
    static void take(std::string &text, std::map<int, Flow> &programs);

    private:
    void stop();

    pid_t process_ = -1;
    int output_ = -1;
    std::string text_;
    std::map<int, Flow> programs_;
};

} // namespace dewmorph
