//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

namespace dewmorph {

// What takes room in a disk: a folder with what is in it, or a file.
struct StorageItem {
    // The files of a folder that are too small to tell apart are one.
    enum class Kind { Folder, File, Rest };

    // As the disk has it, which may not be text.
    std::string name{};
    Kind kind = Kind::Folder;
    // What it takes in the disk, and not how long it is.
    uint64_t size = 0;
    // Of files.
    uint64_t count = 0;
    // The folders that this user cannot read.
    uint64_t unread = 0;
    // From the largest, and the rest at the end.
    std::vector<StorageItem> children{};
};

// All that is under a folder, which is measured once: from then on only what changes is.
struct StorageTree {
    // Absolute, without a slash at the end.
    std::string path;
    StorageItem item;

    bool contains(const std::string &other) const;

    // Null when it is not there, or too small to have a place of its own.
    const StorageItem *find(const std::string &other) const;

    // Without an item it is taken away. The folders around it change with it.
    void replace(const std::string &other, std::optional<StorageItem> with);
};

std::string storagePath(const std::string &folder, const std::string &name);

// Whether it is the folder, or is in it.
bool isInStorage(const std::string &path, const std::string &folder);

// Reads all of a folder, or a file, with some threads of its own, which takes seconds. `moved` is called on
// this one some times each second with what there is of the first level. Other disks that are mounted inside
// are not of it, nor are the snapshots, whose files are those that are already there. None when it is
// stopped, or when it is not there.
std::optional<StorageItem> scanStorage(
    const std::string &path, const std::stop_token &stop, const std::function<void(StorageItem)> &moved = {}
);

} // namespace dewmorph
