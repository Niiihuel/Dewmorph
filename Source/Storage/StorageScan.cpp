//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Storage/StorageScan.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <glib.h>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace dewmorph {
namespace {

using Kind = StorageItem::Kind;

// A file of less is one of the rest.
constexpr uint64_t leastFile = 1 << 20;
// Of what `st_blocks` counts, whatever the disk has.
constexpr uint64_t blockSize = 512;
constexpr std::chrono::milliseconds tellingPause{150};

// The places inside of `path` where another disk is.
std::set<std::string> otherDisks(const std::string &path) {
    // The last one is over those before it.
    std::map<std::string, std::string> disks;
    std::ifstream mounts("/proc/self/mountinfo");
    for (std::string line; std::getline(mounts, line);) {
        std::istringstream words(line);
        std::string number, parent, disk, root, place;
        words >> number >> parent >> disk >> root >> place;
        g_autofree char *plain = g_strcompress(place.c_str());
        disks[plain] = disk;
    }
    std::string own;
    size_t longest = 0;
    for (const auto &[place, disk] : disks) {
        if (isInStorage(path, place) && place.size() >= longest) {
            longest = place.size();
            own = disk;
        }
    }
    std::set<std::string> others;
    for (const auto &[place, disk] : disks) {
        // shortcut: a folder that is mounted at two places of one disk is counted twice; know them by their
        // inode if someone does that.
        if (disk != own) {
            others.insert(place);
        }
    }
    return others;
}

// From the largest, with the sums of a folder whose children have theirs.
void settle(StorageItem &folder) {
    folder.size = folder.count = 0;
    folder.unread = folder.unread && folder.children.empty() ? 1 : 0;
    for (const StorageItem &child : folder.children) {
        folder.size += child.size;
        folder.count += child.count;
        folder.unread += child.unread;
    }
    std::ranges::sort(folder.children, [](const StorageItem &one, const StorageItem &other) {
        const bool isRest = one.kind == Kind::Rest;
        return isRest != (other.kind == Kind::Rest) ? !isRest
               : one.size != other.size             ? one.size > other.size
                                                    : one.name < other.name;
    });
}

void settleAll(StorageItem &item) {
    if (item.kind == Kind::Folder) {
        for (StorageItem &child : item.children) {
            settleAll(child);
        }
        settle(item);
    }
}

class Walk {
    public:
    Walk(std::string path, std::stop_token stop)
        : path_(std::move(path)), stop_(std::move(stop)), others_(otherDisks(path_)) {}

    std::optional<StorageItem> run(const std::function<void(StorageItem)> &moved) {
        StorageItem whole{.name = path_.substr(path_.rfind('/') + 1)};
        steps_.push_back({&whole, path_, 0});
        // The first level alone, since the sums are of what is in it.
        read(take());
        sums_ = std::deque<std::atomic<uint64_t>>(whole.children.size());
        for (size_t index = 0; index < whole.children.size(); ++index) {
            sums_[index] = whole.children[index].size;
        }
        for (Step &step : steps_) {
            step.top = static_cast<size_t>(step.folder - whole.children.data());
        }
        {
            std::vector<std::jthread> threads;
            const unsigned count = std::clamp(std::thread::hardware_concurrency(), 2U, 8U);
            for (unsigned index = 0; index < count; ++index) {
                threads.emplace_back([this] { work(); });
            }
            std::unique_lock lock(mutex_);
            while (!ended_.wait_for(lock, tellingPause, [this] { return isEnded(); })) {
                lock.unlock();
                if (moved) {
                    moved(now(whole));
                }
                lock.lock();
            }
        }
        if (stop_.stop_requested()) {
            return std::nullopt;
        }
        settleAll(whole);
        return whole;
    }

    private:
    struct Step {
        StorageItem *folder;
        std::string path;
        // The one of the first level that it is in.
        size_t top;
    };

    // With the lock.
    bool isEnded() const {
        return stop_.stop_requested() || (steps_.empty() && busy_ == 0);
    }

    Step take() {
        // The last one, or there would be as many waiting as folders in the disk.
        Step step = std::move(steps_.back());
        steps_.pop_back();
        ++busy_;
        return step;
    }

    void work() {
        std::unique_lock lock(mutex_);
        while (true) {
            // Whoever stops it does not know of who waits.
            while (!isEnded() && steps_.empty()) {
                ended_.wait_for(lock, tellingPause);
            }
            if (isEnded()) {
                ended_.notify_all();
                return;
            }
            Step step = take();
            lock.unlock();
            read(std::move(step));
            lock.lock();
        }
    }

    // What the first level has until now. The threads only write below it, and in the sums.
    StorageItem now(const StorageItem &whole) const {
        StorageItem item{.name = whole.name};
        for (size_t index = 0; index < whole.children.size(); ++index) {
            const StorageItem &child = whole.children[index];
            item.children.push_back({.name = child.name, .kind = child.kind, .size = sums_[index]});
        }
        settle(item);
        return item;
    }

    bool isCounted(const struct stat &file) {
        if (file.st_nlink < 2) {
            return false;
        }
        const std::lock_guard lock(linksMutex_);
        return !links_.emplace(file.st_dev, file.st_ino).second;
    }

    void read(Step step) {
        const int file = open(step.path.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        DIR *list = file < 0 ? nullptr : fdopendir(file);
        if (!list) {
            if (file >= 0) {
                close(file);
            }
            step.folder->unread = 1;
        }
        std::vector<StorageItem> children;
        StorageItem rest{.kind = Kind::Rest};
        uint64_t sum = 0;
        for (const dirent *entry = nullptr; list && !stop_.stop_requested() && (entry = readdir(list));) {
            const std::string name = entry->d_name;
            struct stat facts{};
            if (name == "." || name == ".." ||
                fstatat(file, entry->d_name, &facts, AT_SYMLINK_NOFOLLOW | AT_NO_AUTOMOUNT) != 0) {
                continue;
            }
            const uint64_t size = static_cast<uint64_t>(facts.st_blocks) * blockSize;
            if (S_ISDIR(facts.st_mode)) {
                if (name != ".snapshots" && !others_.contains(storagePath(step.path, name))) {
                    children.push_back({.name = name});
                    // The list of its files takes room in some disks.
                    rest.size += size;
                    sum += size;
                }
                continue;
            }
            const uint64_t own = isCounted(facts) ? 0 : size;
            sum += own;
            if (own >= leastFile) {
                children.push_back({.name = name, .kind = Kind::File, .size = own, .count = 1});
            } else {
                rest.size += own;
                ++rest.count;
            }
        }
        if (list) {
            closedir(list);
        }
        if (rest.size || rest.count) {
            children.push_back(std::move(rest));
        }
        if (!sums_.empty()) {
            sums_[step.top] += sum;
        }
        const std::lock_guard lock(mutex_);
        step.folder->children = std::move(children);
        for (StorageItem &child : step.folder->children) {
            if (child.kind == Kind::Folder) {
                steps_.push_back({&child, storagePath(step.path, child.name), step.top});
            }
        }
        --busy_;
        ended_.notify_all();
    }

    const std::string path_;
    const std::stop_token stop_;
    const std::set<std::string> others_;
    std::mutex mutex_;
    std::condition_variable ended_;
    std::vector<Step> steps_;
    size_t busy_ = 0;
    std::deque<std::atomic<uint64_t>> sums_;
    std::mutex linksMutex_;
    // A file with more than one name takes its room once.
    std::set<std::pair<dev_t, ino_t>> links_;
};

// The names from the folder to the other path.
std::vector<std::string> namesTo(const std::string &path, const std::string &folder) {
    std::vector<std::string> names;
    std::istringstream rest(path.substr(std::min(path.size(), folder == "/" ? 1 : folder.size() + 1)));
    for (std::string name; std::getline(rest, name, '/');) {
        names.push_back(name);
    }
    return names;
}

auto childNamed(auto &children, const std::string &name) {
    return std::ranges::find_if(children, [&](const StorageItem &child) {
        return child.kind != Kind::Rest && child.name == name;
    });
}

void replaceIn(
    StorageItem &folder, const std::vector<std::string> &names, size_t depth, std::optional<StorageItem> &with
) {
    const auto child = childNamed(folder.children, names[depth]);
    const bool isThere = child != folder.children.end();
    if (depth + 1 < names.size()) {
        if (!isThere) {
            return;
        }
        replaceIn(*child, names, depth + 1, with);
    } else if (with) {
        with->name = names[depth];
        if (isThere) {
            *child = std::move(*with);
        } else {
            folder.children.push_back(std::move(*with));
        }
    } else if (isThere) {
        folder.children.erase(child);
    }
    settle(folder);
}

} // namespace

std::string storagePath(const std::string &folder, const std::string &name) {
    return folder == "/" ? "/" + name : folder + "/" + name;
}

bool isInStorage(const std::string &path, const std::string &folder) {
    return folder == "/" || path == folder || path.starts_with(folder + "/");
}

bool StorageTree::contains(const std::string &other) const {
    return isInStorage(other, path);
}

const StorageItem *StorageTree::find(const std::string &other) const {
    if (!contains(other)) {
        return nullptr;
    }
    const StorageItem *found = &item;
    for (const std::string &name : namesTo(other, path)) {
        const auto child = childNamed(found->children, name);
        if (child == found->children.end()) {
            return nullptr;
        }
        found = &*child;
    }
    return found;
}

void StorageTree::replace(const std::string &other, std::optional<StorageItem> with) {
    if (!contains(other)) {
        return;
    }
    const auto names = namesTo(other, path);
    if (!names.empty()) {
        replaceIn(item, names, 0, with);
    } else if (with) {
        item = std::move(*with);
    }
}

std::optional<StorageItem> scanStorage(
    const std::string &path, const std::stop_token &stop, const std::function<void(StorageItem)> &moved
) {
    struct stat facts{};
    if (lstat(path.c_str(), &facts) != 0) {
        return std::nullopt;
    }
    if (!S_ISDIR(facts.st_mode)) {
        return StorageItem{
            .name = path.substr(path.rfind('/') + 1),
            .kind = Kind::File,
            .size = static_cast<uint64_t>(facts.st_blocks) * blockSize,
            .count = 1
        };
    }
    return Walk(path, stop).run(moved);
}

} // namespace dewmorph
