//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityDetails.h"
#include "Language/Language.h"
#include <algorithm>
#include <array>
#include <cstdio>

namespace dewmorph {
namespace {

template <typename... Values> std::string written(const char *format, Values... values) {
    std::array<char, 64> text{};
    std::snprintf(text.data(), text.size(), format, values...);
    return text.data();
}

std::string size(uint64_t bytes) {
    return sizeText(static_cast<double>(bytes));
}

// "2,084"
std::string count(double number) {
    std::string text = written("%.0f", number);
    for (auto place = static_cast<std::ptrdiff_t>(text.size()) - 3; place > 0; place -= 3) {
        text.insert(static_cast<size_t>(place), ",");
    }
    return text;
}

using Tint = ResourceUse::Tint;

ResourceUse processorUse(const ComputerUse &use) {
    return {
        .facts =
            {{tr("System"), percentText(use.system), Tint::Second},
             {tr("User"), percentText(use.processor - use.system), Tint::First},
             {tr("Idle"), percentText(1 - use.processor)}},
        .others =
            {{tr("Threads"), count(use.threads)},
             {tr("Processes"), count(static_cast<double>(use.processes.size()))}},
        .title = tr("CPU LOAD"),
        .levels = {use.processor, use.system}
    };
}

ResourceUse memoryUse(const ComputerUse &use) {
    return {
        .facts =
            {{tr("Physical Memory"), size(use.memoryTotal)},
             {tr("Memory Used"), size(use.memory)},
             {tr("Cached Files"), size(use.memoryCached)},
             {tr("Swap Used"), size(use.swap)}},
        .others =
            {{tr("App Memory"), size(use.memoryOfPrograms)},
             {tr("Wired Memory"), size(use.memoryWired)},
             {tr("Compressed"), size(use.compressed)}},
        .title = tr("MEMORY USED"),
        .levels =
            {use.memoryTotal ? static_cast<double>(use.memory) / static_cast<double>(use.memoryTotal) : 0},
        .startsWithChart = true
    };
}

// "4:32"
std::string hoursText(int64_t seconds) {
    return written("%d:%02d", static_cast<int>(seconds / 3600), static_cast<int>(seconds / 60 % 60));
}

ResourceUse energyUse(const ComputerUse &use) {
    ResourceUse all{.title = tr("ENERGY IMPACT"), .levels = {0}, .isOfAny = true, .startsWithChart = true};
    for (const ProcessUse &process : use.processes) {
        all.levels.front() += process.processor + graphicsWeight * process.graphics;
    }
    if (use.power) {
        const PowerUse &power = *use.power;
        all.facts = {{tr("Remaining charge"), written("%.0f%%", power.charge * 100)}};
        if (power.left > 0) {
            all.facts.push_back(
                {power.isPluggedIn ? tr("Time until full") : tr("Time remaining"), hoursText(power.left)}
            );
        }
        all.facts.push_back(
            {power.isPluggedIn ? tr("Time on AC") : tr("Time on battery"), hoursText(power.since)}
        );
        all.pastTitle = tr("BATTERY (Last 12 hours)");
        all.past = power.history;
    }
    return all;
}

ResourceUse passingUse(
    const ComputerUse::Passing &times,
    const std::array<const char *, 4> &names,
    std::vector<ResourceUse::Fact> others,
    const char *title
) {
    return {
        .facts =
            {{names[0], count(static_cast<double>(times.in))},
             {names[1], count(static_cast<double>(times.out))},
             {names[2], count(times.inEach), Tint::First},
             {names[3], count(times.outEach), Tint::Second}},
        .others = std::move(others),
        .title = title,
        .levels = {times.inEach, times.outEach},
        .isOfBoth = true
    };
}

} // namespace

ResourceUse resourceUse(Resource resource, const ComputerUse &use) {
    switch (resource) {
        case Resource::Memory:
            return memoryUse(use);
        case Resource::Energy:
            return energyUse(use);
        case Resource::Disk:
            return passingUse(
                use.diskTimes,
                {tr("Reads in"), tr("Writes out"), tr("Reads in/sec"), tr("Writes out/sec")},
                {{tr("Data read"), size(use.disk.in)},
                 {tr("Data written"), size(use.disk.out)},
                 {tr("Data read/sec"), sizeText(use.disk.inEach)},
                 {tr("Data written/sec"), sizeText(use.disk.outEach)}},
                "IO"
            );
        case Resource::Network:
            return passingUse(
                use.packets,
                {tr("Packets in"), tr("Packets out"), tr("Packets in/sec"), tr("Packets out/sec")},
                {{tr("Data received"), size(use.network.in)},
                 {tr("Data sent"), size(use.network.out)},
                 {tr("Download"), sizeText(use.network.inEach) + "/s"},
                 {tr("Upload"), sizeText(use.network.outEach) + "/s"}},
                tr("PACKETS")
            );
        default:
            return processorUse(use);
    }
}

} // namespace dewmorph
