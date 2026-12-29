//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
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
};

struct ComputerUse {
    double processor = 0;
    std::vector<double> cores{};
    uint64_t memory = 0;
    uint64_t memoryTotal = 0;
    uint64_t swap = 0;

    struct Graphics {
        std::string name;
        double use = 0;
    };

    // Those that are awake.
    std::vector<Graphics> graphics{};
    // In bytes each second.
    double diskRead = 0;
    double diskWritten = 0;
    double received = 0;
    double sent = 0;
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

    void readProcessor(ComputerUse &use);

    void readMemory(ComputerUse &use) const;

    void readDisks(ComputerUse &use, double passed);

    void readNetwork(ComputerUse &use, double passed);

    void readGraphics(ComputerUse &use) const;

    void readProcesses(ComputerUse &use, double passed);

    void nameProcess(int id, Known &process) const;

    // The time that its work took in the graphics cards that tell through the kernel, in nanoseconds.
    uint64_t graphicsTime(int id) const;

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
    std::unique_ptr<Nvidia> nvidia_;
};

// Asks a program to end, or ends it at once. What went wrong, or nothing: another program that has its number
// by now is left alone.
std::string endProcess(int id, uint64_t start, bool isForced);

} // namespace dewmorph
