//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Activity/EnergyWatch.h"
#include "Applications/ApplicationIcon.h"
#include "Morphglass/Application/Window.h"
#include <algorithm>
#include <chrono>

namespace dewmorph {
namespace {

// Of a core, with what it takes of the graphics card.
// shortcut: a guess, as Apple does not tell its own; measure it with the sensors of the battery when it tells
// of too many or of too few.
constexpr double hungry = 0.25;
// Long enough for what only starts not to be told.
constexpr unsigned firstInterval = 1500;
constexpr unsigned interval = 5000;

double secondsNow() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace

std::vector<std::string> hungryApplications(const std::vector<ActivityGroup> &groups) {
    std::vector<std::pair<double, std::string>> found;
    for (const ActivityGroup &group : groups) {
        if (group.kind != ActivityGroup::Kind::Application) {
            continue;
        }
        double use = 0;
        for (const ProcessUse &process : group.processes) {
            use += process.processor + graphicsWeight * process.graphics;
        }
        if (use >= hungry) {
            found.emplace_back(-use, group.application);
        }
    }
    std::ranges::sort(found);
    std::vector<std::string> names;
    std::ranges::transform(found, std::back_inserter(names), [](const auto &each) { return each.second; });
    return names;
}

EnergyWatch::EnergyWatch(Find find, std::function<void(std::vector<HungryApplication>)> changed)
    : find_(std::move(find)), changed_(std::move(changed)) {
    loop_.start([] { return true; }, [] {});
}

EnergyWatch::~EnergyWatch() {
    ++*turn_;
    loop_.stop();
}

void EnergyWatch::setWatching(bool isWatching) {
    if (isWatching == isWatching_) {
        return;
    }
    isWatching_ = isWatching;
    const unsigned turn = ++*turn_;
    loop_.perform([this, turn, isWatching] {
        reader_ = isWatching ? std::make_unique<ActivityReader>("/", false) : nullptr;
        if (reader_) {
            reader_->read(secondsNow());
            loop_.perform([this, turn] { read(turn); }, firstInterval);
        }
    });
}

void EnergyWatch::read(unsigned turn) {
    if (turn != *turn_ || !reader_) {
        return;
    }
    auto use = std::make_shared<ComputerUse>(reader_->read(secondsNow()));
    performOnMainThread([this, turn, use, now = turn_] {
        if (turn != *now) {
            return;
        }
        find_([this, turn, use, now](const auto &windows) {
            if (turn != *now) {
                return;
            }
            // The icons are in the disk.
            loop_.perform([this, turn, now, groups = groupProcesses(use->processes, windows)] {
                std::vector<HungryApplication> all;
                for (const std::string &each : hungryApplications(groups)) {
                    all.push_back({each, applicationName(each), applicationIcon({each})});
                }
                performOnMainThread([this, turn, now, all = std::move(all)] {
                    if (turn == *now) {
                        changed_(all);
                    }
                });
            });
        });
    });
    loop_.perform([this, turn] { read(turn); }, interval);
}

} // namespace dewmorph
