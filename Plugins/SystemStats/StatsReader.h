//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace dewmorph::stats {

struct Snapshot {
    // 0..100 percentages.
    double cpuPct = 0;
    double userPct = 0;
    double systemPct = 0;
    // Of the last readings, the newest at the end.
    std::vector<double> cpuPast{};
    unsigned cores = 1;

    uint64_t memUsedBytes = 0;
    uint64_t memTotalBytes = 0;
    double memPct = 0;
    uint64_t swapUsedBytes = 0;
    uint64_t swapTotalBytes = 0;

    bool hasGpu = false;
    double gpuPct = 0;
    uint64_t vramUsedBytes = 0;
    uint64_t vramTotalBytes = 0;
    bool hasGpuTemp = false;
    double gpuTempC = 0;

    double rxBytesPerSec = 0;
    double txBytesPerSec = 0;
    uint64_t rxTotalBytes = 0;
    uint64_t txTotalBytes = 0;

    bool hasTemp = false;
    double tempC = 0;

    std::string loadAvg{};
    double uptimeSeconds = 0;
};

class StatsReader final {
    public:
    explicit StatsReader(std::filesystem::path root = "/");
    ~StatsReader();

    StatsReader(const StatsReader &) = delete;
    StatsReader &operator=(const StatsReader &) = delete;

    // Reads a snapshot at monotonic time `nowSeconds`.
    Snapshot read(double nowSeconds);

    private:
    class Nvidia;

    void readCpu(Snapshot &out);
    void readMemory(Snapshot &out) const;
    void readGpu(Snapshot &out, double nowSeconds);
    void readNetwork(Snapshot &out, double passed);
    void readTemperature(Snapshot &out) const;
    void readSystemInfo(Snapshot &out) const;

    const std::filesystem::path root_;
    std::vector<double> cpuPast_;
    bool hasPrevious_ = false;
    double lastTime_ = 0;

    uint64_t prevTotalTicks_ = 0;
    uint64_t prevBusyTicks_ = 0;
    uint64_t prevUserTicks_ = 0;
    uint64_t prevSystemTicks_ = 0;

    uint64_t prevRxBytes_ = 0;
    uint64_t prevTxBytes_ = 0;

    std::unique_ptr<Nvidia> nvidia_;
};

// Formats SI byte rate like "0 B/s", "155 kB/s", "3.4 MB/s", "1.2 GB/s".
std::string formatRate(double bytesPerSec);

// Formats SI byte size like "10.4 GB".
std::string formatBytes(uint64_t bytes);

// Formats duration like "2h 14m".
std::string formatUptime(double seconds);

// What is in the bar, which is chosen in the settings. The popover has all of it.
struct Shown {
    bool cpu = true;
    bool memory = true;
    bool gpu = true;
    bool network = true;
    bool temperature = true;
};

// Formats a Snapshot as a single-line Dewmorph plugin NDJSON object.
std::string snapshotToJson(const Snapshot &snapshot, const Shown &shown = {});

} // namespace dewmorph::stats
