//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/NetworkReader.h"
#include "Activity/PowerReader.h"
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace dewmorph {

// What a program uses, since it was read before.
struct ProcessUse {
    int id = 0;
    int parent = 0;
    // When it began, in ticks of the kernel: another one may have its number later.
    uint64_t start = 0;
    std::string name{};
    // The entry of the menus that it was opened from, "firefox", if a program told.
    std::string entry{};
    // Of the user, and not of the system.
    bool isOwn = false;
    std::string user{};
    // 1 is the whole of a core, and it can have more than one.
    double processor = 0;
    // Since it began, in seconds.
    double processorTime = 0;
    int threads = 0;
    // In bytes, without what it shares with others.
    uint64_t memory = 0;
    double graphics = 0;
    double graphicsTime = 0;
    // What it took of them in the last twelve hours, or since it began: 1 is a core all that time.
    double power = 0;
    bool isKeepingAwake = false;
    // In bytes each second, and since it began. The kernel only tells of those of the user.
    double disk = 0;
    uint64_t diskRead = 0;
    uint64_t diskWritten = 0;
    // Received and sent, in bytes each second, and since this looks.
    double network = 0;
    double received = 0;
    double sent = 0;
};

// What the computer does not tell is 0 or empty.
// What the work of a graphics card takes, by that of a core.
constexpr double graphicsWeight = 3;

struct ComputerUse {
    double processor = 0;
    // The part of it that is of the kernel.
    double system = 0;
    size_t cores = 0;
    int threads = 0;
    uint64_t memory = 0;
    uint64_t memoryTotal = 0;
    // What the system keeps at hand, and gives when it is needed.
    uint64_t memoryCached = 0;
    // That of the programs, and what the kernel cannot give back.
    uint64_t memoryOfPrograms = 0;
    uint64_t memoryWired = 0;
    uint64_t swap = 0;
    uint64_t swapTotal = 0;
    // What the swap takes of the memory, when it is kept there compressed.
    uint64_t compressed = 0;

    // What goes through something in both ways: since the computer started, and each second.
    struct Passing {
        uint64_t in = 0;
        uint64_t out = 0;
        double inEach = 0;
        double outEach = 0;
    };

    // In bytes, and in times or packets.
    Passing disk{};
    Passing diskTimes{};
    Passing network{};
    Passing packets{};
    std::vector<ProcessUse> processes{};
    // None in a computer without a battery.
    std::optional<PowerUse> power{};
};

// Reads what the kernel tells of the computer and its programs. The first time there is nothing to compare
// with, and only the memory is known.
class ActivityReader final {
    public:
    // Another root is for the tests, which has no card of NVIDIA.
    // Without what goes through the network it starts no other program.
    explicit ActivityReader(std::filesystem::path root = "/", bool tellsNetwork = true);

    ~ActivityReader();

    // At this moment, in seconds.
    ComputerUse read(double now);

    private:
    class Nvidia;

    struct Ticks {
        uint64_t busy = 0;
        uint64_t system = 0;
        uint64_t all = 0;
    };

    // What there was of each the last time.
    struct Known {
        uint64_t start = 0;
        // By which the kernel knows it, and changes when it becomes another program.
        std::string command{};
        std::string name{};
        std::string entry{};
        bool isOwn = false;
        std::string user{};
        uint64_t ticks = 0;
        uint64_t graphics = 0;
        uint64_t disk = 0;
        double received = 0;
        double sent = 0;
    };

    // What the open files of a program tell.
    struct Files {
        // The time that its work took in the graphics cards that tell through the kernel, in nanoseconds.
        uint64_t graphics = 0;
        // Since the last time.
        Traffic network{};
    };

    void readProcessor(ComputerUse &use);

    void readMemory(ComputerUse &use) const;

    void readDisks(ComputerUse &use, double passed);

    void readNetwork(ComputerUse &use, double passed);

    void readThreads(ComputerUse &use) const;

    void readEnergy(ComputerUse &use, double now);

    void readProcesses(ComputerUse &use, double passed);

    void nameProcess(int id, Known &process) const;

    // A connection that several programs have is of the first one, and is taken out of `connections`.
    Files filesOf(int id, std::map<uint64_t, Traffic> &connections) const;

    const std::filesystem::path root_;
    std::optional<double> last_;
    Ticks ticks_;
    // Of each core.
    double passedTicks_ = 0;
    // As it was the last time.
    ComputerUse::Passing disk_;
    ComputerUse::Passing diskTimes_;
    ComputerUse::Passing network_;
    ComputerUse::Passing packets_;
    std::map<int, Known> known_;
    std::unique_ptr<Nvidia> nvidia_;
    // What had gone through each one.
    std::map<uint64_t, Traffic> connections_;
    std::unique_ptr<PacketWatcher> watcher_;
    std::optional<PowerUse> power_;
    std::set<int> keepingAwake_;
    double powerRead_ = 0;
};

// What there is to know of a program that does not change: who started it, when, and from which file. Nothing
// if it is gone, and without what only its user may see.
std::vector<std::pair<std::string, std::string>> describeProcess(int id, int64_t now);

// Asks a program to end, or ends it at once. What went wrong, or nothing: another program that has its number
// by now is left alone.
std::string endProcess(int id, uint64_t start, bool isForced);

} // namespace dewmorph
