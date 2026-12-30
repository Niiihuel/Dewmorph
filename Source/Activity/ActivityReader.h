//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/NetworkReader.h"
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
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
    // Of all the cores, from 0 to 1, as those of the computer are.
    double processor = 0;
    // In bytes, without what it shares with others.
    uint64_t memory = 0;
    double graphics = 0;
    // In bytes each second. The kernel only tells of those of the user.
    double disk = 0;
    // Received and sent, in bytes each second.
    double network = 0;
};

// What the computer does not tell is 0 or empty.
struct ComputerUse {
    double processor = 0;
    std::vector<double> cores{};
    std::string processorName{};
    // In degrees Celsius.
    double temperature = 0;
    // The mean of the cores, in Hz.
    double frequency = 0;
    // How many programs wanted a core in the last minute.
    double load = 0;
    int threads = 0;
    // In seconds.
    double uptime = 0;
    uint64_t memory = 0;
    uint64_t memoryTotal = 0;
    // What the system keeps at hand, and gives when it is needed.
    uint64_t memoryCached = 0;
    uint64_t swap = 0;
    uint64_t swapTotal = 0;
    // What the swap takes of the memory, when it is kept there compressed.
    uint64_t compressed = 0;
    // The part of the last ten seconds in which something waited for memory.
    double memoryPressure = 0;

    struct Graphics {
        std::string name;
        double use = 0;
        // It is not asked for more, which would wake it.
        bool isAsleep = false;
        double temperature = 0;
        // In watts.
        double power = 0;
        double frequency = 0;
        uint64_t memory = 0;
        // None in a card that takes that of the computer.
        uint64_t memoryTotal = 0;
    };

    std::vector<Graphics> graphics{};
    // In bytes each second, and in bytes since the computer started.
    double diskRead = 0;
    double diskWritten = 0;
    uint64_t diskReadTotal = 0;
    uint64_t diskWrittenTotal = 0;
    std::string diskName{};
    double diskTemperature = 0;
    // Of the disk with the system.
    uint64_t space = 0;
    uint64_t spaceTotal = 0;
    double received = 0;
    double sent = 0;
    uint64_t receivedTotal = 0;
    uint64_t sentTotal = 0;
    // The one that most goes through, "wlan0".
    std::string interface{};
    // Those of TCP with others.
    int connections = 0;
    // The network of each program has all of it, and not only its connections of TCP.
    bool isNetworkWhole = false;
    std::vector<ProcessUse> processes{};
};

// Reads what the kernel tells of the computer and its programs. The first time there is nothing to compare
// with, and only the memory is known.
class ActivityReader final {
    public:
    // Another root is for the tests, which has no card of NVIDIA.
    explicit ActivityReader(std::filesystem::path root = "/");

    ~ActivityReader();

    // At this moment, in seconds.
    ComputerUse read(double now);

    private:
    class Nvidia;

    struct Ticks {
        uint64_t busy = 0;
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
        uint64_t ticks = 0;
        uint64_t graphics = 0;
        uint64_t disk = 0;
    };

    // What the open files of a program tell.
    struct Files {
        // The time that its work took in the graphics cards that tell through the kernel, in nanoseconds.
        uint64_t graphics = 0;
        // Received and sent since the last time.
        uint64_t network = 0;
    };

    void readProcessor(ComputerUse &use);

    void readMemory(ComputerUse &use) const;

    void readDisks(ComputerUse &use, double passed);

    void readNetwork(ComputerUse &use, double passed);

    void readGraphics(ComputerUse &use) const;

    void readSensors(ComputerUse &use);

    void readProcesses(ComputerUse &use, double passed);

    void nameProcess(int id, Known &process) const;

    // A connection that several programs have is of the first one, and is taken out of `connections`.
    Files filesOf(int id, std::map<uint64_t, uint64_t> &connections) const;

    const std::filesystem::path root_;
    std::optional<double> last_;
    // The computer first, and then each core.
    std::vector<Ticks> ticks_;
    uint64_t passedTicks_ = 0;
    uint64_t diskRead_ = 0;
    uint64_t diskWritten_ = 0;
    uint64_t received_ = 0;
    uint64_t sent_ = 0;
    std::map<int, Known> known_;
    std::string processorName_;
    std::unique_ptr<Nvidia> nvidia_;
    // What had gone through each one.
    std::map<uint64_t, uint64_t> connections_;
    std::unique_ptr<PacketWatcher> watcher_;
};

// What there is to know of a program that does not change: who started it, when, and from which file. Nothing if
// it is gone, and without what only its user may see.
std::vector<std::pair<std::string, std::string>> describeProcess(int id, int64_t now);

// Asks a program to end, or ends it at once. What went wrong, or nothing: another program that has its number
// by now is left alone.
std::string endProcess(int id, uint64_t start, bool isForced);

} // namespace dewmorph
