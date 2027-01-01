//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityRows.h"
#include "Services/ServiceLoop.h"
#include <atomic>
#include <memory>

namespace morphglass {
class Image;
}

namespace dewmorph {

struct HungryApplication {
    // By which Wayland knows its windows, or its entry in the menus.
    std::string application;
    std::string name{};
    std::shared_ptr<const morphglass::Image> icon{};

    bool operator==(const HungryApplication &) const = default;
};

// Those that take so much that the battery notices, from the most.
std::vector<std::string> hungryApplications(const std::vector<ActivityGroup> &groups);

// Looks for them only while somebody sees them.
class EnergyWatch final {
    public:
    // As `CompositorService::findApplications`.
    using Find = std::function<void(std::function<void(std::map<uint32_t, std::string>)> found)>;

    // Both are called on the main thread.
    EnergyWatch(Find find, std::function<void(std::vector<HungryApplication>)> changed);

    ~EnergyWatch();

    EnergyWatch(const EnergyWatch &) = delete;

    EnergyWatch &operator=(const EnergyWatch &) = delete;

    void setWatching(bool isWatching);

    private:
    void read(unsigned turn);

    const Find find_;
    const std::function<void(std::vector<HungryApplication>)> changed_;
    bool isWatching_ = false;
    // Of each time that it is asked to look: what is left of the one before is not told.
    std::shared_ptr<std::atomic<unsigned>> turn_ = std::make_shared<std::atomic<unsigned>>(0);
    // On the thread.
    std::unique_ptr<ActivityReader> reader_;
    ServiceLoop loop_;
};

} // namespace dewmorph
