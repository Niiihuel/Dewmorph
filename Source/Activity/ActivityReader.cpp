//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityReader.h"
#include "Files/Folder.h"
#include "Language/Language.h"
#include <algorithm>
#include <cerrno>
#include <charconv>
#include <csignal>
#include <cstring>
#include <dlfcn.h>
#include <fstream>
#include <set>
#include <sstream>
#include <pwd.h>
#include <sys/pidfd.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace dewmorph {
namespace {
namespace fs = std::filesystem;

constexpr uint64_t sectorSize = 512;
// The kernel's own programs are children of this one.
constexpr int kernelProcess = 2;

std::string contents(const fs::path &file) {
    std::ifstream input(file, std::ios::binary);
    std::ostringstream text;
    if (input) {
        text << input.rdbuf();
    }
    return text.str();
}

std::optional<int> number(const std::string &text) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc() && end == text.data() + text.size() ? std::optional(value) : std::nullopt;
}

double numberIn(const fs::path &file) {
    return std::strtod(contents(file).c_str(), nullptr);
}

std::string lineIn(const fs::path &file) {
    std::string text = contents(file);
    text.erase(text.find_last_not_of(" \n") + 1);
    return text;
}

// Counters go back to zero when what they are of is there again.
uint64_t since(uint64_t before, uint64_t now) {
    return now > before ? now - before : 0;
}

struct Status {
    std::string command;
    int parent = 0;
    uint64_t ticks = 0;
    uint64_t start = 0;
};

std::optional<Status> statusOf(const fs::path &process) {
    const std::string text = contents(process / "stat");
    // A name can have spaces and parentheses.
    const size_t open = text.find('(');
    const size_t close = text.rfind(')');
    if (open == std::string::npos || close == std::string::npos || close < open) {
        return std::nullopt;
    }
    Status status{.command = text.substr(open + 1, close - open - 1)};
    std::istringstream rest(text.substr(close + 1));
    std::string skipped;
    uint64_t user = 0;
    uint64_t system = 0;
    rest >> skipped >> status.parent;
    for (int field = 5; field < 14; ++field) {
        rest >> skipped;
    }
    rest >> user >> system;
    for (int field = 16; field < 22; ++field) {
        rest >> skipped;
    }
    rest >> status.start;
    status.ticks = user + system;
    return rest ? std::optional(status) : std::nullopt;
}

std::vector<std::string> words(const std::string &text) {
    std::vector<std::string> all;
    std::istringstream parts(text);
    for (std::string word; std::getline(parts, word, '\0');) {
        all.push_back(word);
    }
    return all;
}

} // namespace

// The library of the driver, which is there with it. A card that sleeps is not asked, which would wake it,
// and one that does nothing is left alone for a while, for it to sleep.
class ActivityReader::Nvidia {
    public:
    Nvidia() : library_(dlopen("libnvidia-ml.so.1", RTLD_LAZY | RTLD_LOCAL)) {
        find(init_, "nvmlInit_v2");
        find(shutdown_, "nvmlShutdown");
        find(device_, "nvmlDeviceGetHandleByIndex_v2");
        find(rates_, "nvmlDeviceGetUtilizationRates");
        find(processes_, "nvmlDeviceGetProcessUtilization");
        find(memory_, "nvmlDeviceGetMemoryInfo");
        find(temperature_, "nvmlDeviceGetTemperature");
        find(power_, "nvmlDeviceGetPowerUsage");
        find(clock_, "nvmlDeviceGetClockInfo");
    }

    ~Nvidia() {
        close();
        if (library_) {
            dlclose(library_);
        }
    }

    Nvidia(const Nvidia &) = delete;

    Nvidia &operator=(const Nvidia &) = delete;

    bool isThere() const {
        return init_ != nullptr;
    }

    // shortcut: only the first card; go through nvmlDeviceGetCount for a computer with more.
    std::optional<ComputerUse::Graphics> read(double now, std::map<int, double> &programs) {
        if (!init_ || !shutdown_ || !device_ || !rates_ || now < restsUntil_ || !isAwake()) {
            close();
            return std::nullopt;
        }
        if (!card_) {
            isOpen_ = init_() == 0;
            if (!isOpen_ || device_(0, &card_) != 0) {
                close();
                restsUntil_ = now + rest;
                return std::nullopt;
            }
            used_ = now;
        }
        Rates rates{};
        if (rates_(card_, &rates) != 0) {
            close();
            return std::nullopt;
        }
        std::vector<Sample> samples(256);
        auto count = static_cast<unsigned>(samples.size());
        if (processes_ && processes_(card_, samples.data(), &count, seen_) == 0) {
            std::map<int, std::pair<double, int>> sums;
            for (const Sample &sample : samples) {
                if (count-- == 0) {
                    break;
                }
                if (sample.moment > seen_ && sample.graphics <= 100) {
                    auto &[sum, times] = sums[static_cast<int>(sample.process)];
                    sum += sample.graphics / 100.0;
                    ++times;
                }
            }
            for (const Sample &sample : samples) {
                seen_ = std::max(seen_, sample.moment);
            }
            for (const auto &[process, sum] : sums) {
                programs[process] = sum.first / sum.second;
            }
        }
        if (rates.graphics > 0) {
            used_ = now;
        } else if (now - used_ > patience) {
            close();
            restsUntil_ = now + rest;
        }
        ComputerUse::Graphics card{.name = "NVIDIA", .use = rates.graphics / 100.0};
        if (!card_) {
            return card;
        }
        Memory memory{};
        unsigned value = 0;
        if (memory_ && memory_(card_, &memory) == 0) {
            card.memory = memory.used;
            card.memoryTotal = memory.total;
        }
        // The first one of each is that of the card itself.
        if (temperature_ && temperature_(card_, 0, &value) == 0) {
            card.temperature = value;
        }
        if (power_ && power_(card_, &value) == 0) {
            card.power = value / 1000.0;
        }
        if (clock_ && clock_(card_, 0, &value) == 0) {
            card.frequency = value * 1e6;
        }
        return card;
    }

    private:
    struct Rates {
        unsigned graphics;
        unsigned memory;
    };

    struct Memory {
        unsigned long long total;
        unsigned long long free;
        unsigned long long used;
    };

    struct Sample {
        unsigned process;
        unsigned long long moment;
        unsigned graphics;
        unsigned memory;
        unsigned encoder;
        unsigned decoder;
    };

    static constexpr double patience = 20;
    static constexpr double rest = 40;

    template <typename Function> void find(Function &function, const char *name) {
        function = library_ ? reinterpret_cast<Function>(dlsym(library_, name)) : nullptr;
    }

    static bool isAwake() {
        std::error_code error;
        for (const auto &card : fs::directory_iterator("/sys/bus/pci/drivers/nvidia", error)) {
            if (contents(card.path() / "power" / "runtime_status").starts_with("active")) {
                return true;
            }
        }
        return false;
    }

    void close() {
        if (isOpen_) {
            shutdown_();
        }
        isOpen_ = false;
        card_ = nullptr;
    }

    void *const library_;
    int (*init_)() = nullptr;
    int (*shutdown_)() = nullptr;
    int (*device_)(unsigned, void **) = nullptr;
    int (*rates_)(void *, Rates *) = nullptr;
    int (*processes_)(void *, Sample *, unsigned *, unsigned long long) = nullptr;
    int (*memory_)(void *, Memory *) = nullptr;
    int (*temperature_)(void *, int, unsigned *) = nullptr;
    int (*power_)(void *, unsigned *) = nullptr;
    int (*clock_)(void *, int, unsigned *) = nullptr;
    bool isOpen_ = false;
    void *card_ = nullptr;
    double used_ = 0;
    double restsUntil_ = 0;
    unsigned long long seen_ = 0;
};

ActivityReader::ActivityReader(fs::path root) : root_(std::move(root)) {
    if (root_ == "/") {
        nvidia_ = std::make_unique<Nvidia>();
        watcher_ = std::make_unique<PacketWatcher>();
    }
}

ActivityReader::~ActivityReader() = default;

ComputerUse ActivityReader::read(double now) {
    // None the first time.
    const double passed = last_ ? std::max(0.0, now - *last_) : 0;
    ComputerUse use;
    readProcessor(use);
    readMemory(use);
    readDisks(use, passed);
    readNetwork(use, passed);
    readGraphics(use);
    readSensors(use);
    readProcesses(use, passed);
    if (nvidia_) {
        std::map<int, double> programs;
        if (const auto card = nvidia_->read(now, programs)) {
            use.graphics.push_back(*card);
        } else if (nvidia_->isThere()) {
            use.graphics.push_back({.name = "NVIDIA", .isAsleep = true});
        }
        for (ProcessUse &process : use.processes) {
            if (const auto found = programs.find(process.id); found != programs.end()) {
                process.graphics = std::max(process.graphics, found->second);
            }
        }
    }
    if (watcher_) {
        const auto &programs = watcher_->read();
        use.isNetworkWhole = watcher_->isWorking();
        for (ProcessUse &process : use.processes) {
            if (use.isNetworkWhole) {
                const auto found = programs.find(process.id);
                process.network = found == programs.end() ? 0 : found->second;
            }
        }
    }
    last_ = now;
    return use;
}

void ActivityReader::readProcessor(ComputerUse &use) {
    std::istringstream lines(contents(root_ / "proc/stat"));
    std::vector<Ticks> all;
    for (std::string line; std::getline(lines, line) && line.starts_with("cpu");) {
        std::istringstream fields(line);
        std::string name;
        fields >> name;
        Ticks ticks;
        uint64_t value = 0;
        // What a virtual computer takes, after the first eight, is in them already.
        for (int field = 0; field < 8 && fields >> value; ++field) {
            ticks.all += value;
            // The fourth is without work, and the fifth waits for a disk.
            ticks.busy += field == 3 || field == 4 ? 0 : value;
        }
        all.push_back(ticks);
    }
    const bool isKnown = ticks_.size() == all.size();
    passedTicks_ = 0;
    for (size_t index = 0; index < all.size(); ++index) {
        const uint64_t passed = isKnown ? since(ticks_[index].all, all[index].all) : 0;
        const double busy = passed ? std::min(
                                         1.0,
                                         static_cast<double>(since(ticks_[index].busy, all[index].busy)) /
                                             static_cast<double>(passed)
                                     )
                                   : 0;
        if (index == 0) {
            use.processor = busy;
            passedTicks_ = passed;
        } else {
            use.cores.push_back(busy);
        }
    }
    ticks_ = std::move(all);
}

void ActivityReader::readMemory(ComputerUse &use) const {
    std::istringstream lines(contents(root_ / "proc/meminfo"));
    std::map<std::string, uint64_t> values;
    for (std::string line; std::getline(lines, line);) {
        std::istringstream fields(line);
        std::string name;
        uint64_t value = 0;
        if (fields >> name >> value) {
            values[name] = value * 1024;
        }
    }
    use.memoryTotal = values["MemTotal:"];
    use.memory = since(values["MemAvailable:"], use.memoryTotal);
    use.swapTotal = values["SwapTotal:"];
    use.swap = since(values["SwapFree:"], use.swapTotal);
    use.memoryCached = since(values["MemFree:"], values["MemAvailable:"]);
    std::error_code error;
    for (const auto &disk : fs::directory_iterator(root_ / "sys/block", error)) {
        if (disk.path().filename().string().starts_with("zram")) {
            std::istringstream fields(contents(disk.path() / "mm_stat"));
            uint64_t whole = 0;
            uint64_t packed = 0;
            uint64_t taken = 0;
            if (fields >> whole >> packed >> taken) {
                use.compressed += taken;
            }
        }
    }
    const std::string pressure = contents(root_ / "proc/pressure/memory");
    if (const size_t mean = pressure.find("avg10="); mean != std::string::npos) {
        use.memoryPressure = std::strtod(pressure.c_str() + mean + 6, nullptr) / 100;
    }
}

void ActivityReader::readDisks(ComputerUse &use, double passed) {
    std::istringstream lines(contents(root_ / "proc/diskstats"));
    uint64_t read = 0;
    uint64_t written = 0;
    std::error_code error;
    for (std::string line; std::getline(lines, line);) {
        std::istringstream fields(line);
        std::string name;
        std::string skipped;
        uint64_t in = 0;
        uint64_t out = 0;
        fields >> skipped >> skipped >> name >> skipped >> skipped >> in >> skipped >> skipped >> skipped >>
            out;
        // Neither the parts of a disk, which are counted in it, nor those that are made of others.
        if (fields && fs::exists(root_ / "sys/block" / name / "device", error)) {
            if (use.diskName.empty()) {
                use.diskName = lineIn(root_ / "sys/block" / name / "device/model");
            }
            read += in * sectorSize;
            written += out * sectorSize;
        }
    }
    if (passed > 0) {
        use.diskRead = static_cast<double>(since(diskRead_, read)) / passed;
        use.diskWritten = static_cast<double>(since(diskWritten_, written)) / passed;
    }
    use.diskReadTotal = read;
    use.diskWrittenTotal = written;
    struct statvfs disk{};
    if (statvfs(root_.c_str(), &disk) == 0) {
        use.spaceTotal = static_cast<uint64_t>(disk.f_blocks) * disk.f_frsize;
        use.space = since(static_cast<uint64_t>(disk.f_bavail) * disk.f_frsize, use.spaceTotal);
    }
    diskRead_ = read;
    diskWritten_ = written;
}

void ActivityReader::readNetwork(ComputerUse &use, double passed) {
    std::istringstream lines(contents(root_ / "proc/net/dev"));
    uint64_t received = 0;
    uint64_t sent = 0;
    uint64_t most = 0;
    std::error_code error;
    for (std::string line; std::getline(lines, line);) {
        const size_t colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        const size_t first = line.find_first_not_of(' ');
        // What goes through a bridge or a tunnel goes through one of these too.
        if (!fs::exists(root_ / "sys/class/net" / line.substr(first, colon - first) / "device", error)) {
            continue;
        }
        std::istringstream fields(line.substr(colon + 1));
        uint64_t in = 0;
        uint64_t out = 0;
        uint64_t skipped = 0;
        fields >> in;
        for (int field = 0; field < 7; ++field) {
            fields >> skipped;
        }
        fields >> out;
        if (in + out >= most) {
            most = in + out;
            use.interface = line.substr(first, colon - first);
        }
        received += in;
        sent += out;
    }
    if (passed > 0) {
        use.received = static_cast<double>(since(received_, received)) / passed;
        use.sent = static_cast<double>(since(sent_, sent)) / passed;
    }
    use.receivedTotal = received;
    use.sentTotal = sent;
    received_ = received;
    sent_ = sent;
}

void ActivityReader::readGraphics(ComputerUse &use) const {
    std::error_code error;
    // shortcut: of those that the kernel tells of, only AMD's say how busy they are as a whole; add up the
    // programs for an Intel one once the shell is used with it.
    for (const auto &card : fs::directory_iterator(root_ / "sys/class/drm", error)) {
        if (const std::string busy = contents(card.path() / "device/gpu_busy_percent");
            card.path().filename().string().find('-') == std::string::npos && !busy.empty() &&
            card.path().filename().string().starts_with("card")) {
            const fs::path device = card.path() / "device";
            ComputerUse::Graphics graphics{
                .name = "AMD",
                .use = std::strtod(busy.c_str(), nullptr) / 100,
                .memory = static_cast<uint64_t>(
                    numberIn(device / "mem_info_vram_used") + numberIn(device / "mem_info_gtt_used")
                )
            };
            for (const auto &sensor : fs::directory_iterator(device / "hwmon", error)) {
                graphics.temperature = numberIn(sensor.path() / "temp1_input") / 1000;
                graphics.power = numberIn(sensor.path() / "power1_average") / 1e6;
                graphics.frequency = numberIn(sensor.path() / "freq1_input");
            }
            use.graphics.push_back(std::move(graphics));
        }
    }
}

void ActivityReader::readSensors(ComputerUse &use) {
    std::error_code error;
    for (const auto &sensor : fs::directory_iterator(root_ / "sys/class/hwmon", error)) {
        const std::string name = lineIn(sensor.path() / "name");
        // Those of the processors of AMD and Intel, and of a disk.
        if (name == "k10temp" || name == "coretemp") {
            use.temperature = numberIn(sensor.path() / "temp1_input") / 1000;
        } else if (name == "nvme" && use.diskTemperature == 0) {
            use.diskTemperature = numberIn(sensor.path() / "temp1_input") / 1000;
        }
    }
    int cores = 0;
    double sum = 0;
    for (size_t core = 0; core < use.cores.size(); ++core) {
        const double each = numberIn(
            root_ / "sys/devices/system/cpu" / ("cpu" + std::to_string(core)) / "cpufreq/scaling_cur_freq"
        );
        cores += each > 0 ? 1 : 0;
        sum += each * 1000;
    }
    use.frequency = cores ? sum / cores : 0;
    use.uptime = numberIn(root_ / "proc/uptime");
    // "1.52 3.84 3.85 1/1211 108965"
    std::istringstream load(contents(root_ / "proc/loadavg"));
    std::string skipped;
    std::string threads;
    load >> use.load >> skipped >> skipped >> threads;
    use.threads = std::atoi(threads.c_str() + std::min(threads.size(), threads.find('/') + 1));
    if (processorName_.empty()) {
        std::istringstream lines(contents(root_ / "proc/cpuinfo"));
        for (std::string line; processorName_.empty() && std::getline(lines, line);) {
            if (line.starts_with("model name") && line.find(": ") != std::string::npos) {
                // "AMD Ryzen 9 270 w/ Radeon 780M Graphics", "Intel(R) Core(TM) i7-8550U CPU @ 1.80GHz"
                processorName_ = line.substr(line.find(": ") + 2);
                for (const char *end : {" w/", " with ", " CPU", " @"}) {
                    processorName_ = processorName_.substr(0, processorName_.find(end));
                }
                for (const std::string mark : {"(R)", "(TM)"}) {
                    if (const size_t place = processorName_.find(mark); place != std::string::npos) {
                        processorName_.erase(place, mark.size());
                    }
                }
            }
        }
    }
    use.processorName = processorName_;
}

void ActivityReader::readProcesses(ComputerUse &use, double passed) {
    std::map<int, Known> known;
    const auto page = static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
    // Those of another root are not of this computer, and another program may tell all of it.
    std::map<uint64_t, uint64_t> now;
    if (nvidia_) {
        for (const auto &[socket, traffic] : readConnections()) {
            now[socket] = traffic.received + traffic.sent;
        }
    }
    std::map<uint64_t, uint64_t> connections;
    for (const auto &[socket, bytes] : now) {
        const auto before = connections_.find(socket);
        // A new one began at nothing, but the first time all of them are.
        const uint64_t old = before != connections_.end() ? before->second : connections_.empty() ? bytes : 0;
        connections[socket] = since(old, bytes);
    }
    connections_ = std::move(now);
    use.connections = static_cast<int>(connections_.size());
    std::error_code error;
    for (const auto &entry : fs::directory_iterator(root_ / "proc", error)) {
        const auto id = number(entry.path().filename().string());
        // It may end while it is read.
        const auto status = id ? statusOf(entry.path()) : std::nullopt;
        if (!status) {
            continue;
        }
        const auto before = known_.find(*id);
        const bool isOld = before != known_.end() && before->second.start == status->start;
        Known process = isOld ? before->second : Known{.start = status->start};
        if (process.command != status->command) {
            process.command = status->command;
            nameProcess(*id, process);
        }
        process.ticks = status->ticks;
        uint64_t network = 0;
        const bool isOfKernel = *id == kernelProcess || status->parent == kernelProcess;
        if (!isOfKernel) {
            const Files files = filesOf(*id, connections);
            process.graphics = files.graphics;
            network = files.network;
            std::istringstream lines(contents(entry.path() / "io"));
            process.disk = 0;
            for (std::string line; std::getline(lines, line);) {
                if (line.starts_with("read_bytes: ") || line.starts_with("write_bytes: ")) {
                    process.disk += std::strtoull(line.c_str() + line.find(' '), nullptr, 10);
                }
            }
        }
        ProcessUse program{
            .id = *id,
            .parent = status->parent,
            .start = status->start,
            .name = process.name,
            .entry = process.entry,
            .isOwn = process.isOwn
        };
        std::istringstream pages(contents(entry.path() / "statm"));
        uint64_t size = 0;
        uint64_t resident = 0;
        uint64_t shared = 0;
        if (pages >> size >> resident >> shared) {
            program.memory = since(shared, resident) * page;
        }
        if (isOld && passed > 0) {
            if (passedTicks_) {
                program.processor = std::min(
                    1.0,
                    static_cast<double>(since(before->second.ticks, process.ticks)) /
                        static_cast<double>(passedTicks_)
                );
            }
            program.graphics = std::min(
                1.0, static_cast<double>(since(before->second.graphics, process.graphics)) / (passed * 1e9)
            );
            program.disk = static_cast<double>(since(before->second.disk, process.disk)) / passed;
        }
        if (passed > 0) {
            program.network = static_cast<double>(network) / passed;
        }
        use.processes.push_back(std::move(program));
        known.emplace(*id, std::move(process));
    }
    known_ = std::move(known);
}

void ActivityReader::nameProcess(int id, Known &process) const {
    const fs::path folder = root_ / "proc" / std::to_string(id);
    process.name = process.command;
    const auto command = words(contents(folder / "cmdline"));
    if (!command.empty()) {
        std::string program = fs::path(command.front().substr(0, command.front().find(' '))).filename();
        std::error_code error;
        if (program == "exe") {
            program = fs::read_symlink(folder / "exe", error).filename();
        }
        // The kernel cuts the names at fifteen letters.
        if (program.starts_with(process.command) || process.command == "exe") {
            process.name = program;
        }
        // What each of those of a browser is for.
        for (const std::string &word : command) {
            if (word.starts_with("--type=")) {
                process.name += " (" + word.substr(7) + ")";
                break;
            }
        }
    }
    std::istringstream lines(contents(folder / "status"));
    for (std::string line; std::getline(lines, line);) {
        if (line.starts_with("Uid:")) {
            process.isOwn = std::strtoul(line.c_str() + 4, nullptr, 10) == getuid();
        }
    }
    process.entry.clear();
    // Of all that is there only this is kept.
    for (const std::string &variable : words(contents(folder / "environ"))) {
        constexpr std::string_view name = "GIO_LAUNCHED_DESKTOP_FILE=";
        if (variable.starts_with(name)) {
            process.entry = fs::path(variable.substr(name.size())).stem();
        }
    }
}

ActivityReader::Files ActivityReader::filesOf(int id, std::map<uint64_t, uint64_t> &connections) const {
    const fs::path folder = root_ / "proc" / std::to_string(id);
    std::error_code error;
    Files files;
    std::set<std::string> counted;
    for (const auto &file : fs::directory_iterator(folder / "fd", error)) {
        std::error_code gone;
        const std::string target = fs::read_symlink(file.path(), gone).string();
        if (constexpr std::string_view socket = "socket:["; target.starts_with(socket)) {
            const auto found = connections.find(std::strtoull(target.c_str() + socket.size(), nullptr, 10));
            if (found != connections.end()) {
                files.network += found->second;
                connections.erase(found);
            }
        }
        if (!target.starts_with("/dev/dri/")) {
            continue;
        }
        std::istringstream lines(contents(folder / "fdinfo" / file.path().filename()));
        std::string client;
        uint64_t sum = 0;
        for (std::string line; std::getline(lines, line);) {
            if (line.starts_with("drm-client-id:") || line.starts_with("drm-pdev:")) {
                client += line;
            } else if (line.starts_with("drm-engine-") && !line.starts_with("drm-engine-capacity")) {
                sum += std::strtoull(line.c_str() + line.find(':') + 1, nullptr, 10);
            }
        }
        // Several files can be of one client.
        if (counted.insert(client).second) {
            files.graphics += sum;
        }
    }
    return files;
}

std::vector<std::pair<std::string, std::string>> describeProcess(int id, int64_t now) {
    constexpr size_t mostCommand = 300;
    const fs::path folder = fs::path("/proc") / std::to_string(id);
    const auto status = statusOf(folder);
    if (!status) {
        return {};
    }
    std::vector<std::pair<std::string, std::string>> facts{{tr("Process ID"), std::to_string(id)}};
    if (const auto parent = statusOf(fs::path("/proc") / std::to_string(status->parent))) {
        facts.emplace_back(tr("Started By"), parent->command + " (" + std::to_string(status->parent) + ")");
    }
    const double running = numberIn("/proc/uptime") -
                           static_cast<double>(status->start) / static_cast<double>(sysconf(_SC_CLK_TCK));
    facts.emplace_back(tr("Started"), dateText(now - static_cast<int64_t>(running), now));
    std::istringstream lines(contents(folder / "status"));
    for (std::string line; std::getline(lines, line);) {
        if (line.starts_with("Uid:")) {
            const auto user = static_cast<uid_t>(std::strtoul(line.c_str() + 4, nullptr, 10));
            const passwd *known = getpwuid(user);
            facts.emplace_back(tr("User"), known ? known->pw_name : std::to_string(user));
        } else if (line.starts_with("Threads:")) {
            facts.emplace_back(tr("Threads"), std::to_string(std::strtoul(line.c_str() + 8, nullptr, 10)));
        }
    }
    std::error_code error;
    if (const auto file = fs::read_symlink(folder / "exe", error); !error) {
        facts.emplace_back(tr("File"), file.string());
    }
    std::string command;
    for (const std::string &word : words(contents(folder / "cmdline"))) {
        command += (command.empty() ? "" : " ") + word;
    }
    if (command.size() > mostCommand) {
        // Not in the middle of a letter.
        size_t end = mostCommand;
        while (end > 0 && (static_cast<unsigned char>(command[end]) & 0xc0) == 0x80) {
            --end;
        }
        command = command.substr(0, end) + "…";
    }
    if (!command.empty()) {
        facts.emplace_back(tr("Command"), command);
    }
    return facts;
}

std::string endProcess(int id, uint64_t start, bool isForced) {
    // From here on the number is not given to another.
    const int process = pidfd_open(id, 0);
    if (process < 0) {
        return errno == ESRCH ? "" : std::strerror(errno);
    }
    std::string problem;
    const auto status = statusOf(fs::path("/proc") / std::to_string(id));
    if (status && status->start == start &&
        pidfd_send_signal(process, isForced ? SIGKILL : SIGTERM, nullptr, 0) != 0 && errno != ESRCH) {
        problem = std::strerror(errno);
    }
    close(process);
    return problem;
}

} // namespace dewmorph
