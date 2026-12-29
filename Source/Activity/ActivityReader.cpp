//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityReader.h"
#include <algorithm>
#include <cerrno>
#include <charconv>
#include <csignal>
#include <cstring>
#include <dlfcn.h>
#include <fstream>
#include <set>
#include <sstream>
#include <sys/pidfd.h>
#include <sys/stat.h>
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
    }

    ~Nvidia() {
        close();
        if (library_) {
            dlclose(library_);
        }
    }

    Nvidia(const Nvidia &) = delete;

    Nvidia &operator=(const Nvidia &) = delete;

    // shortcut: only the first card; go through nvmlDeviceGetCount for a computer with more.
    std::optional<double> read(double now, std::map<int, double> &programs) {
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
        return rates.graphics / 100.0;
    }

    private:
    struct Rates {
        unsigned graphics;
        unsigned memory;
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
    bool isOpen_ = false;
    void *card_ = nullptr;
    double used_ = 0;
    double restsUntil_ = 0;
    unsigned long long seen_ = 0;
};

ActivityReader::ActivityReader(fs::path root) : root_(std::move(root)) {
    if (root_ == "/") {
        nvidia_ = std::make_unique<Nvidia>();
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
    readProcesses(use, passed);
    if (nvidia_) {
        std::map<int, double> programs;
        if (const auto busy = nvidia_->read(now, programs)) {
            use.graphics.push_back({"NVIDIA", *busy});
        }
        for (ProcessUse &process : use.processes) {
            if (const auto found = programs.find(process.id); found != programs.end()) {
                process.graphics = std::max(process.graphics, found->second);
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
    use.swap = since(values["SwapFree:"], values["SwapTotal:"]);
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
            read += in * sectorSize;
            written += out * sectorSize;
        }
    }
    if (passed > 0) {
        use.diskRead = static_cast<double>(since(diskRead_, read)) / passed;
        use.diskWritten = static_cast<double>(since(diskWritten_, written)) / passed;
    }
    diskRead_ = read;
    diskWritten_ = written;
}

void ActivityReader::readNetwork(ComputerUse &use, double passed) {
    std::istringstream lines(contents(root_ / "proc/net/dev"));
    uint64_t received = 0;
    uint64_t sent = 0;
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
        received += in;
        sent += out;
    }
    if (passed > 0) {
        use.received = static_cast<double>(since(received_, received)) / passed;
        use.sent = static_cast<double>(since(sent_, sent)) / passed;
    }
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
            use.graphics.push_back({"AMD", std::strtod(busy.c_str(), nullptr) / 100});
        }
    }
}

void ActivityReader::readProcesses(ComputerUse &use, double passed) {
    std::map<int, Known> known;
    const auto page = static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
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
        const bool isOfKernel = *id == kernelProcess || status->parent == kernelProcess;
        if (!isOfKernel) {
            process.graphics = graphicsTime(*id);
            std::istringstream lines(contents(entry.path() / "io"));
            process.disk = 0;
            for (std::string line; std::getline(lines, line);) {
                if (line.starts_with("read_bytes: ") || line.starts_with("write_bytes: ")) {
                    process.disk += std::strtoull(line.c_str() + line.find(' '), nullptr, 10);
                }
            }
        }
        ProcessUse now{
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
            now.memory = since(shared, resident) * page;
        }
        if (isOld && passed > 0) {
            if (passedTicks_) {
                now.processor = std::min(
                    1.0,
                    static_cast<double>(since(before->second.ticks, process.ticks)) /
                        static_cast<double>(passedTicks_)
                );
            }
            now.graphics = std::min(
                1.0, static_cast<double>(since(before->second.graphics, process.graphics)) / (passed * 1e9)
            );
            now.disk = static_cast<double>(since(before->second.disk, process.disk)) / passed;
        }
        use.processes.push_back(std::move(now));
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

uint64_t ActivityReader::graphicsTime(int id) const {
    const fs::path folder = root_ / "proc" / std::to_string(id);
    std::error_code error;
    uint64_t time = 0;
    std::set<std::string> counted;
    for (const auto &file : fs::directory_iterator(folder / "fd", error)) {
        std::error_code gone;
        if (!fs::read_symlink(file.path(), gone).string().starts_with("/dev/dri/")) {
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
            time += sum;
        }
    }
    return time;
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
