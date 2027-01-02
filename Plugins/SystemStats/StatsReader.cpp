//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "StatsReader.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <fstream>
#include <map>
#include <sstream>

namespace dewmorph::stats {
namespace {
namespace fs = std::filesystem;

std::string readText(const fs::path &path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return {};
    }
    std::ostringstream out;
    out << input.rdbuf();
    return out.str();
}

std::string trim(std::string text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

uint64_t diff(uint64_t before, uint64_t now) {
    return now > before ? now - before : 0;
}

bool readUintFile(const fs::path &path, uint64_t &value) {
    const std::string raw = trim(readText(path));
    if (raw.empty()) {
        return false;
    }
    char *end = nullptr;
    const unsigned long long parsed = std::strtoull(raw.c_str(), &end, 10);
    if (end == raw.c_str()) {
        return false;
    }
    value = static_cast<uint64_t>(parsed);
    return true;
}

bool readTempMillideg(const fs::path &path, double &outC) {
    const std::string raw = trim(readText(path));
    if (raw.empty()) {
        return false;
    }
    char *end = nullptr;
    const double milli = std::strtod(raw.c_str(), &end);
    if (end == raw.c_str()) {
        return false;
    }
    const double c = milli / 1000.0;
    if (c <= 0.0 || c > 150.0) {
        return false;
    }
    outC = c;
    return true;
}

std::string jsonEscape(const std::string &raw) {
    std::string out;
    out.reserve(raw.size() + 4);
    for (unsigned char ch : raw) {
        switch (ch) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (ch < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", ch);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(ch));
                }
        }
    }
    return out;
}

std::string jsonString(const std::string &raw) {
    return "\"" + jsonEscape(raw) + "\"";
}

const char *cpuTone(double pct) {
    return pct >= 90.0 ? "red" : pct >= 75.0 ? "orange" : "default";
}

const char *memTone(double pct) {
    return pct >= 92.0 ? "red" : pct >= 80.0 ? "orange" : "default";
}

const char *tempTone(double tempC) {
    return tempC >= 90.0 ? "red" : tempC >= 80.0 ? "orange" : "default";
}

int cpuSensorPriority(const std::string &name) {
    if (name == "coretemp") return 100;
    if (name == "k10temp") return 95;
    if (name == "zenpower") return 90;
    if (name == "cpu_thermal") return 85;
    if (name == "thinkpad") return 70;
    if (name == "acpitz") return 50;
    return 0;
}

std::string roundedPercent(double value) {
    return std::to_string(static_cast<int>(std::lround(std::clamp(value, 0.0, 100.0)))) + "%";
}

} // namespace

// Loads libnvidia-ml dynamically and never wakes a suspended NVIDIA dGPU.
class StatsReader::Nvidia {
    public:
    Nvidia() : lib_(dlopen("libnvidia-ml.so.1", RTLD_LAZY | RTLD_LOCAL)) {
        find(init_, "nvmlInit_v2");
        find(shutdown_, "nvmlShutdown");
        find(device_, "nvmlDeviceGetHandleByIndex_v2");
        find(rates_, "nvmlDeviceGetUtilizationRates");
        find(temp_, "nvmlDeviceGetTemperature");
        find(memory_, "nvmlDeviceGetMemoryInfo");
    }

    ~Nvidia() {
        close();
        if (lib_) {
            dlclose(lib_);
        }
    }

    bool read(double now, Snapshot &out) {
        if (!init_ || !shutdown_ || !device_ || !rates_ || now < restsUntil_ || !isAwake()) {
            close();
            return false;
        }
        if (!card_) {
            if (init_() != 0) {
                restsUntil_ = now + restSeconds;
                return false;
            }
            open_ = true;
            if (device_(0, &card_) != 0) {
                close();
                restsUntil_ = now + restSeconds;
                return false;
            }
            activeAt_ = now;
        }
        Rates rates{};
        if (rates_(card_, &rates) != 0) {
            close();
            return false;
        }
        const double pct = std::clamp(static_cast<double>(rates.gpu), 0.0, 100.0);
        if (!out.hasGpu || pct > out.gpuPct) {
            out.hasGpu = true;
            out.gpuPct = pct;
            unsigned tempC = 0;
            if (temp_ && temp_(card_, 0 /* NVML_TEMPERATURE_GPU */, &tempC) == 0 && tempC > 0 && tempC < 150) {
                out.hasGpuTemp = true;
                out.gpuTempC = static_cast<double>(tempC);
            }
            Memory mem{};
            if (memory_ && memory_(card_, &mem) == 0 && mem.total > 0) {
                out.vramUsedBytes = static_cast<uint64_t>(mem.used);
                out.vramTotalBytes = static_cast<uint64_t>(mem.total);
            }
        }
        if (rates.gpu > 0) {
            activeAt_ = now;
        } else if (now - activeAt_ > patienceSeconds) {
            close();
            restsUntil_ = now + restSeconds;
        }
        return true;
    }

    private:
    struct Rates {
        unsigned gpu;
        unsigned memory;
    };

    struct Memory {
        unsigned long long total;
        unsigned long long free;
        unsigned long long used;
    };

    static constexpr double patienceSeconds = 20.0;
    static constexpr double restSeconds = 40.0;

    template <typename Fn> void find(Fn &fn, const char *name) {
        fn = lib_ ? reinterpret_cast<Fn>(dlsym(lib_, name)) : nullptr;
    }

    static bool isAwake() {
        std::error_code ec;
        for (const auto &entry : fs::directory_iterator("/sys/bus/pci/drivers/nvidia", ec)) {
            if (readText(entry.path() / "power" / "runtime_status").starts_with("active")) {
                return true;
            }
        }
        return false;
    }

    void close() {
        if (open_) {
            shutdown_();
        }
        open_ = false;
        card_ = nullptr;
    }

    void *const lib_;
    int (*init_)() = nullptr;
    int (*shutdown_)() = nullptr;
    int (*device_)(unsigned, void **) = nullptr;
    int (*rates_)(void *, Rates *) = nullptr;
    int (*temp_)(void *, int, unsigned *) = nullptr;
    int (*memory_)(void *, Memory *) = nullptr;
    bool open_ = false;
    void *card_ = nullptr;
    double activeAt_ = 0;
    double restsUntil_ = 0;
};

StatsReader::StatsReader(fs::path root) : root_(std::move(root)) {
    if (root_ == "/") {
        nvidia_ = std::make_unique<Nvidia>();
    }
}

StatsReader::~StatsReader() = default;

constexpr size_t mostPast = 60;

Snapshot StatsReader::read(double nowSeconds) {
    const double passed = hasPrevious_ ? std::max(0.0, nowSeconds - lastTime_) : 0.0;
    Snapshot out;
    readCpu(out);
    readMemory(out);
    readGpu(out, nowSeconds);
    readNetwork(out, passed);
    readTemperature(out);
    readSystemInfo(out);
    hasPrevious_ = true;
    lastTime_ = nowSeconds;
    cpuPast_.push_back(out.cpuPct);
    if (cpuPast_.size() > mostPast) {
        cpuPast_.erase(cpuPast_.begin());
    }
    out.cpuPast = cpuPast_;
    return out;
}

void StatsReader::readCpu(Snapshot &out) {
    std::istringstream lines(readText(root_ / "proc/stat"));
    uint64_t total = 0;
    uint64_t busy = 0;
    uint64_t user = 0;
    uint64_t system = 0;
    unsigned cores = 0;
    for (std::string line; std::getline(lines, line) && line.starts_with("cpu");) {
        std::istringstream fields(line);
        std::string name;
        fields >> name;
        if (name != "cpu") {
            ++cores;
            continue;
        }
        uint64_t value = 0;
        for (int i = 0; i < 8 && fields >> value; ++i) {
            total += value;
            if (i != 3 && i != 4) {
                busy += value;
            }
            if (i == 0 || i == 1) {
                user += value;
            } else if (i == 2 || i == 5 || i == 6 || i == 7) {
                system += value;
            }
        }
    }
    out.cores = std::max(1u, cores);
    if (hasPrevious_) {
        const uint64_t deltaTotal = diff(prevTotalTicks_, total);
        if (deltaTotal > 0) {
            const double d = static_cast<double>(deltaTotal);
            out.cpuPct = std::clamp(static_cast<double>(diff(prevBusyTicks_, busy)) / d * 100.0, 0.0, 100.0);
            out.userPct = std::clamp(static_cast<double>(diff(prevUserTicks_, user)) / d * 100.0, 0.0, 100.0);
            out.systemPct =
                std::clamp(static_cast<double>(diff(prevSystemTicks_, system)) / d * 100.0, 0.0, 100.0);
        }
    }
    prevTotalTicks_ = total;
    prevBusyTicks_ = busy;
    prevUserTicks_ = user;
    prevSystemTicks_ = system;
}

void StatsReader::readMemory(Snapshot &out) const {
    std::istringstream lines(readText(root_ / "proc/meminfo"));
    std::map<std::string, uint64_t> values;
    for (std::string line; std::getline(lines, line);) {
        std::istringstream fields(line);
        std::string key;
        uint64_t kb = 0;
        if (fields >> key >> kb) {
            values[key] = kb * 1024;
        }
    }
    out.memTotalBytes = values["MemTotal:"];
    out.memUsedBytes = diff(values["MemAvailable:"], out.memTotalBytes);
    if (out.memTotalBytes > 0) {
        out.memPct = std::clamp(
            static_cast<double>(out.memUsedBytes) / static_cast<double>(out.memTotalBytes) * 100.0, 0.0, 100.0
        );
    }
    out.swapTotalBytes = values["SwapTotal:"];
    out.swapUsedBytes = diff(values["SwapFree:"], out.swapTotalBytes);
}

void StatsReader::readGpu(Snapshot &out, double nowSeconds) {
    std::error_code ec;
    const fs::path drmDir = root_ / "sys/class/drm";
    for (const auto &entry : fs::directory_iterator(drmDir, ec)) {
        const std::string name = entry.path().filename().string();
        if (!name.starts_with("card") || name.find('-') != std::string::npos) {
            continue;
        }
        const fs::path device = entry.path() / "device";
        uint64_t busy = 0;
        if (!readUintFile(device / "gpu_busy_percent", busy)) {
            continue;
        }
        const double pct = std::clamp(static_cast<double>(busy), 0.0, 100.0);
        if (!out.hasGpu || pct > out.gpuPct) {
            out.hasGpu = true;
            out.gpuPct = pct;
            uint64_t vramUsed = 0;
            uint64_t vramTotal = 0;
            if (readUintFile(device / "mem_info_vram_used", vramUsed) &&
                readUintFile(device / "mem_info_vram_total", vramTotal) && vramTotal > 0) {
                out.vramUsedBytes = vramUsed;
                out.vramTotalBytes = vramTotal;
            }
            for (const auto &hw : fs::directory_iterator(device / "hwmon", ec)) {
                double t = 0;
                if (readTempMillideg(hw.path() / "temp1_input", t)) {
                    out.hasGpuTemp = true;
                    out.gpuTempC = t;
                    break;
                }
            }
        }
    }
    if (nvidia_) {
        nvidia_->read(nowSeconds, out);
    }
}

void StatsReader::readNetwork(Snapshot &out, double passed) {
    std::istringstream lines(readText(root_ / "proc/net/dev"));
    uint64_t rx = 0;
    uint64_t tx = 0;
    std::error_code ec;
    for (std::string line; std::getline(lines, line);) {
        const size_t colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        const size_t first = line.find_first_not_of(' ');
        if (first == std::string::npos || first >= colon) {
            continue;
        }
        const std::string iface = line.substr(first, colon - first);
        if (!fs::exists(root_ / "sys/class/net" / iface / "device", ec)) {
            continue;
        }
        std::istringstream fields(line.substr(colon + 1));
        std::array<uint64_t, 10> vals{};
        for (uint64_t &v : vals) {
            fields >> v;
        }
        rx += vals[0];
        tx += vals[8];
    }
    out.rxTotalBytes = rx;
    out.txTotalBytes = tx;
    if (hasPrevious_ && passed > 0.0) {
        out.rxBytesPerSec = static_cast<double>(diff(prevRxBytes_, rx)) / passed;
        out.txBytesPerSec = static_cast<double>(diff(prevTxBytes_, tx)) / passed;
    }
    prevRxBytes_ = rx;
    prevTxBytes_ = tx;
}

void StatsReader::readTemperature(Snapshot &out) const {
    std::error_code ec;
    int bestPriority = -1;
    double bestTemp = 0;
    const fs::path hwmonDir = root_ / "sys/class/hwmon";
    for (const auto &entry : fs::directory_iterator(hwmonDir, ec)) {
        const std::string name = trim(readText(entry.path() / "name"));
        const int priority = cpuSensorPriority(name);
        if (priority <= bestPriority) {
            continue;
        }
        for (const char *file : {"temp1_input", "temp2_input", "temp3_input"}) {
            double c = 0;
            if (readTempMillideg(entry.path() / file, c)) {
                bestPriority = priority;
                bestTemp = c;
                break;
            }
        }
    }
    if (bestPriority >= 0) {
        out.hasTemp = true;
        out.tempC = bestTemp;
        return;
    }
    const fs::path thermalDir = root_ / "sys/class/thermal";
    int zonePriority = -1;
    for (const auto &entry : fs::directory_iterator(thermalDir, ec)) {
        if (!entry.path().filename().string().starts_with("thermal_zone")) {
            continue;
        }
        const std::string type = trim(readText(entry.path() / "type"));
        const int prio = type == "x86_pkg_temp" ? 10 : type.find("cpu") != std::string::npos ? 5 : 1;
        if (prio <= zonePriority) {
            continue;
        }
        double c = 0;
        if (readTempMillideg(entry.path() / "temp", c)) {
            zonePriority = prio;
            bestTemp = c;
        }
    }
    if (zonePriority >= 0) {
        out.hasTemp = true;
        out.tempC = bestTemp;
    }
}

void StatsReader::readSystemInfo(Snapshot &out) const {
    std::istringstream load(readText(root_ / "proc/loadavg"));
    std::string a, b, c;
    if (load >> a >> b >> c) {
        out.loadAvg = a + " " + b + " " + c;
    }
    std::istringstream up(readText(root_ / "proc/uptime"));
    up >> out.uptimeSeconds;
}

std::string formatRate(double bytesPerSec) {
    const double v = std::max(0.0, bytesPerSec);
    char buf[48];
    if (v < 1000.0) {
        std::snprintf(buf, sizeof(buf), "%.0f B/s", v);
    } else if (v < 100'000.0) {
        std::snprintf(buf, sizeof(buf), "%.1f kB/s", v / 1000.0);
    } else if (v < 1'000'000.0) {
        std::snprintf(buf, sizeof(buf), "%.0f kB/s", v / 1000.0);
    } else if (v < 100'000'000.0) {
        std::snprintf(buf, sizeof(buf), "%.1f MB/s", v / 1'000'000.0);
    } else if (v < 1'000'000'000.0) {
        std::snprintf(buf, sizeof(buf), "%.0f MB/s", v / 1'000'000.0);
    } else {
        std::snprintf(buf, sizeof(buf), "%.1f GB/s", v / 1'000'000'000.0);
    }
    return buf;
}

std::string formatBytes(uint64_t bytes) {
    const double v = static_cast<double>(bytes);
    char buf[48];
    if (v < 1'000'000.0) {
        std::snprintf(buf, sizeof(buf), "%.0f kB", v / 1000.0);
    } else if (v < 1'000'000'000.0) {
        std::snprintf(buf, sizeof(buf), "%.0f MB", v / 1'000'000.0);
    } else {
        std::snprintf(buf, sizeof(buf), "%.1f GB", v / 1'000'000'000.0);
    }
    return buf;
}

std::string formatUptime(double seconds) {
    const auto total = static_cast<uint64_t>(std::max(0.0, seconds));
    const uint64_t days = total / 86400;
    const uint64_t hours = (total % 86400) / 3600;
    const uint64_t mins = (total % 3600) / 60;
    if (days > 0) {
        return std::to_string(days) + "d " + std::to_string(hours) + "h " + std::to_string(mins) + "m";
    }
    if (hours > 0) {
        return std::to_string(hours) + "h " + std::to_string(mins) + "m";
    }
    return std::to_string(mins) + "m";
}

namespace {

// Rings in a small one, and the last readings of the processor in a wider one.
std::string widgetJson(const Snapshot &s) {
    struct Meter {
        const char *label;
        const char *name;
        double percent;
        const char *unit;
        std::string tone;
    };
    std::vector<Meter> meters{
        {"CPU", "Processor", s.cpuPct, "%", cpuTone(s.cpuPct)}, {"MEM", "Memory", s.memPct, "%", memTone(s.memPct)}
    };
    if (s.hasGpu) {
        meters.push_back({"GPU", "Graphics", s.gpuPct, "%", cpuTone(s.gpuPct)});
    }
    if (s.hasTemp) {
        meters.push_back({"TEMP", "Temperature", s.tempC, "°", tempTone(s.tempC)});
    }
    const auto ring = [](const Meter &each) {
        const int value = static_cast<int>(std::lround(each.percent));
        const std::string shown = std::to_string(value) + each.unit;
        return R"({"kind":"column","align":"center","spacing":2,"children":[{"kind":"ring","width":46,"text":)" +
               jsonString(shown) + R"(,"value":)" + std::to_string(value / 100.0) + R"(,"tone":)" +
               jsonString(each.tone == "default" ? "green" : each.tone) + R"(,"accessibility":)" +
               jsonString(each.name + (" " + shown)) +
               R"(},{"kind":"text","size":10,"weight":"semibold","tone":"muted","align":"center","value":)" +
               jsonString(each.label) + "}]}";
    };
    std::string small = R"({"kind":"column","spacing":0,"distribution":"spread","children":[)";
    for (size_t index = 0; index < meters.size(); index += 2) {
        small += std::string(index ? "," : "") + R"({"kind":"row","distribution":"spread","children":[)" +
                 ring(meters[index]) + (index + 1 < meters.size() ? "," + ring(meters[index + 1]) : "") + "]}";
    }
    small += "]}";
    std::string past;
    for (const double each : s.cpuPast) {
        past += (past.empty() ? "" : ",") + std::to_string(static_cast<int>(std::lround(each)));
    }
    std::string medium =
        R"({"kind":"column","spacing":8,"children":[{"kind":"row","align":"baseline","children":[)"
        R"({"kind":"text","value":"CPU","weight":"semibold","tone":"muted"},{"kind":"spacer"},)"
        R"({"kind":"text","size":28,"weight":"medium","value":)" +
        jsonString(roundedPercent(s.cpuPct)) +
        R"(}]},{"kind":"chart","style":"area","min":0,"max":100,"tone":"blue","values":[)" + past +
        R"(]},{"kind":"row","distribution":"equal","children":[)";
    const auto figure = [&medium](const std::string &name, const std::string &value, bool isFirst = false) {
        medium += std::string(isFirst ? "" : ",") + R"({"kind":"column","spacing":1,"children":[)" +
                  R"({"kind":"text","size":10,"weight":"medium","tone":"muted","value":)" + jsonString(name) +
                  R"(},{"kind":"text","size":13,"weight":"semibold","value":)" + jsonString(value) + "}]}";
    };
    figure("MEM", roundedPercent(s.memPct), true);
    if (s.hasGpu) {
        figure("GPU", roundedPercent(s.gpuPct));
    }
    figure("↑", formatRate(s.txBytesPerSec));
    figure("↓", formatRate(s.rxBytesPerSec));
    medium += "]}]}";
    return R"({"small":)" + small + R"(,"medium":)" + medium + "}";
}

} // namespace

std::string snapshotToJson(const Snapshot &s, const Shown &shown) {
    const std::string cpuVal = roundedPercent(s.cpuPct);
    const std::string memVal = roundedPercent(s.memPct);
    const std::string txStr = "↑" + formatRate(s.txBytesPerSec);
    const std::string rxStr = "↓" + formatRate(s.rxBytesPerSec);

    std::string json;
    json.reserve(1024);
    json += R"({"accessibility":)";
    std::string a11y = "CPU " + cpuVal + ", Memory " + memVal;
    if (s.hasGpu) {
        a11y += ", GPU " + roundedPercent(s.gpuPct);
    }
    if (s.hasTemp) {
        a11y += ", Temperature " + std::to_string(static_cast<int>(std::lround(s.tempC))) + "°";
    }
    json += jsonString(a11y);

    // Segments matching the compact status bar layout.
    json += R"(,"segments":[)";
    const auto add = [&json](const std::string &segment) {
        json += (json.back() == '[' ? "" : ",") + segment;
    };
    if (shown.cpu) {
        add(R"({"kind":"stacked","label":"CPU","value":)" + jsonString(cpuVal) + R"(,"tone":)" +
            jsonString(cpuTone(s.cpuPct)) + R"(,"minWidth":24})");
    }
    if (shown.memory) {
        add(R"({"kind":"stacked","label":"MEM","value":)" + jsonString(memVal) + R"(,"tone":)" +
            jsonString(memTone(s.memPct)) + R"(,"minWidth":26})");
    }
    if (shown.gpu && s.hasGpu) {
        add(R"({"kind":"stacked","label":"GPU","value":)" + jsonString(roundedPercent(s.gpuPct)) +
            R"(,"tone":)" + jsonString(cpuTone(s.gpuPct)) + R"(,"minWidth":24})");
    }
    if (shown.network) {
        add(R"({"kind":"pair","top":)" + jsonString(txStr) + R"(,"bottom":)" + jsonString(rxStr) +
            R"(,"minWidth":52})");
    }
    if (shown.temperature && s.hasTemp) {
        const std::string tempVal = std::to_string(static_cast<int>(std::lround(s.tempC))) + "°";
        add(R"({"kind":"stacked","label":"TEMP","value":)" + jsonString(tempVal) + R"(,"tone":)" +
            jsonString(tempTone(s.tempC)) + R"(,"minWidth":24})");
    }
    const bool isVisible = json.back() != '[';
    json += R"(],"visible":)" + std::string(isVisible ? "true" : "false");

    // Detailed Liquid Glass popover menu.
    json += R"(,"menu":[{"title":"","rows":[)";
    json += R"({"kind":"title","id":"title","title":"System Monitor","value":)" +
            jsonString(s.uptimeSeconds > 0 ? formatUptime(s.uptimeSeconds) : "") + "}";
    json += R"(,{"kind":"property","id":"cpu","title":"Processor","value":)" +
            jsonString(cpuVal + " (" + std::to_string(s.cores) + " cores)") + "}";
    json += R"(,{"kind":"property","id":"mem","title":"Memory","value":)" +
            jsonString(formatBytes(s.memUsedBytes) + " / " + formatBytes(s.memTotalBytes)) + "}";
    if (s.swapTotalBytes > 0) {
        json += R"(,{"kind":"property","id":"swap","title":"Swap","value":)" +
                jsonString(formatBytes(s.swapUsedBytes) + " / " + formatBytes(s.swapTotalBytes)) + "}";
    }
    if (s.hasGpu) {
        std::string gpuInfo = roundedPercent(s.gpuPct);
        if (s.vramTotalBytes > 0) {
            gpuInfo += " · " + formatBytes(s.vramUsedBytes) + " / " + formatBytes(s.vramTotalBytes);
        }
        if (s.hasGpuTemp) {
            gpuInfo += " · " + std::to_string(static_cast<int>(std::lround(s.gpuTempC))) + "°";
        }
        json += R"(,{"kind":"property","id":"gpu","title":"Graphics","value":)" + jsonString(gpuInfo) + "}";
    }
    json += R"(,{"kind":"property","id":"tx","title":"Upload","value":)" +
            jsonString(formatRate(s.txBytesPerSec)) + "}";
    json += R"(,{"kind":"property","id":"rx","title":"Download","value":)" +
            jsonString(formatRate(s.rxBytesPerSec)) + "}";
    if (s.hasTemp) {
        json += R"(,{"kind":"property","id":"temp","title":"Temperature","value":)" +
                jsonString(std::to_string(static_cast<int>(std::lround(s.tempC))) + "°C") + "}";
    }
    if (!s.loadAvg.empty()) {
        json += R"(,{"kind":"property","id":"load","title":"Load Average","value":)" + jsonString(s.loadAvg) + "}";
    }
    json += R"(]},{"title":"","rows":[)";
    json += R"({"kind":"choice","id":"open-activity","title":"Open Activity Monitor","icon":"chart.bar.fill","shellAction":"activity"})";
    json += "]}]";
    json += R"(,"widgets":{"load":)" + widgetJson(s) + "}}";
    return json;
}

} // namespace dewmorph::stats
