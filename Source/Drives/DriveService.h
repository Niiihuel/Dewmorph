//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <cstdint>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace dewmorph {

// A disk that can be taken away, with files that can be read.
struct Drive {
    // What UDisks knows it by.
    std::string path;
    std::string name;
    uint64_t size = 0;
    // It is not to be unplugged yet.
    bool isEjecting = false;

    bool operator==(const Drive &) const = default;
};

// The disks and the cards that are plugged in, through UDisks.
// shortcut: none of those that are encrypted; ask for their password when one is used.
class DriveService final : public SystemService {
    public:
    // Each is called on the main thread.
    struct Handlers {
        // The first time with those that were already there.
        std::function<void(const std::vector<Drive> &)> changed;
        // Its files are in the folder.
        std::function<void(const std::filesystem::path &folder)> opened;
        // It is safe to unplug, or something still uses it.
        std::function<void(bool isSafe)> ejected;
    };

    explicit DriveService(Handlers handlers);

    ~DriveService() override;

    // Its files, for the file manager.
    void show(std::string drive);

    // Once all that was written to it is there.
    void eject(std::string drive);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    struct Connection;

    void read();

    void unmount(const std::string &drive, std::vector<std::string> volumes);

    void turnOff(const std::string &drive);

    void finish(const std::string &drive, bool isSafe);

    const std::shared_ptr<Handlers> handlers_;
    std::optional<std::vector<Drive>> drives_;
    std::set<std::string> ejecting_;
    // They can be unplugged, and are not shown any longer.
    // shortcut: also when another program opens one again before that; follow where it is mounted if it
    // matters.
    std::set<std::string> ejected_;
    std::unique_ptr<Connection> connection_;
};

} // namespace dewmorph
