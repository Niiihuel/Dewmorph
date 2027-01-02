//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace dewmorph {

// What the header keeps from one time to the next, in a small file. 0 is what was never kept.
std::filesystem::path keptFolder();

int64_t kept(const char *name, const std::filesystem::path &folder = keptFolder());

// Empty without one.
std::string keptText(const char *name, const std::filesystem::path &folder = keptFolder());

void keep(const char *name, int64_t value, const std::filesystem::path &folder = keptFolder());

// All of them at once.
void keep(
    const std::vector<std::pair<std::string, int64_t>> &values,
    const std::filesystem::path &folder = keptFolder(),
    const std::vector<std::pair<std::string, std::string>> &texts = {}
);

// How tinted the glass is, from 0 for clear to 100. Every program reads it, and that of a Mac is the usual one.
constexpr int usualGlassTint = 50;

int keptGlassTint(const std::filesystem::path &folder = keptFolder());

void keepGlassTint(int tint, const std::filesystem::path &folder = keptFolder());

// Calls `changed`, as of the signal of the monitor, when something is kept. Null where files cannot be watched.
GFileMonitor *watchKept(GCallback changed, void *self);

// Tells of what is kept, whoever does it: the settings are a program of their own.
class KeptWatch final : public SystemService {
    public:
    // Called on the main thread after each change, also after those of this program.
    explicit KeptWatch(std::function<void()> changed)
        : handler_(std::make_shared<std::function<void()>>(std::move(changed))) {}

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    const std::shared_ptr<std::function<void()>> handler_;
    GFileMonitor *monitor_ = nullptr;
};

} // namespace dewmorph
