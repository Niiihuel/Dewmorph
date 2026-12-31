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

constexpr const char *unknown = "–";

template <typename... Values> std::string written(const char *format, Values... values) {
    std::array<char, 64> text{};
    std::snprintf(text.data(), text.size(), format, values...);
    return text.data();
}

std::string size(uint64_t bytes) {
    return sizeText(static_cast<double>(bytes));
}

std::string rate(double bytes) {
    return sizeText(bytes) + "/s";
}

std::string degrees(double temperature) {
    return temperature > 0 ? written("%.0f °C", temperature) : unknown;
}

std::string clockText(double frequency) {
    return frequency <= 0     ? unknown
           : frequency >= 1e9 ? written("%.1f GHz", frequency / 1e9)
                              : written("%.0f MHz", frequency / 1e6);
}

double share(uint64_t part, uint64_t whole) {
    return whole ? static_cast<double>(part) / static_cast<double>(whole) : 0;
}

ResourceUse::Part partOf(const char *title, uint64_t part, uint64_t whole) {
    return {title, size(part), share(part, whole)};
}

ResourceUse processorUse(const ComputerUse &use) {
    return {
        .value = percentText(use.processor),
        .about = use.processorName,
        .brief = percentText(use.processor),
        .levels = {use.processor},
        .facts =
            {{tr("Temperature"), degrees(use.temperature)},
             {tr("Speed"), clockText(use.frequency)},
             {tr("Load"), written("%.2f", use.load)},
             {tr("Programs"), std::to_string(use.processes.size())},
             {tr("Threads"), std::to_string(use.threads)},
             {tr("Uptime"), timeText(use.uptime)}},
        .partsTitle = std::to_string(use.cores.size()) + tr(" Cores"),
        .cores = use.cores
    };
}

ResourceUse memoryUse(const ComputerUse &use) {
    const uint64_t rest = use.memoryTotal - std::min(use.memoryTotal, use.memory);
    const uint64_t cached = std::min(rest, use.memoryCached);
    return {
        .value = size(use.memory),
        .about = tr("of ") + size(use.memoryTotal),
        .brief = percentText(share(use.memory, use.memoryTotal)),
        .levels = {share(use.memory, use.memoryTotal)},
        .facts =
            {{tr("Available"), size(rest)},
             {tr("Cached"), size(use.memoryCached)},
             {tr("Pressure"), percentText(use.memoryPressure)},
             {tr("Swap Used"), size(use.swap)},
             {tr("Compressed"), use.compressed ? size(use.compressed) : unknown},
             {tr("Swap Size"), use.swapTotal ? size(use.swapTotal) : unknown}},
        .partsTitle = tr("Memory"),
        .parts =
            {partOf(tr("Used"), use.memory, use.memoryTotal),
             partOf(tr("Cached"), cached, use.memoryTotal),
             partOf(tr("Free"), rest - cached, use.memoryTotal)},
        .whole = percentText(share(use.memory, use.memoryTotal))
    };
}

ResourceUse graphicsUse(const ComputerUse &use) {
    // Of two cards, the one that works.
    const auto busiest = std::ranges::max_element(use.graphics, {}, [](const ComputerUse::Graphics &card) {
        return card.isAsleep ? -1 : card.use;
    });
    if (busiest == use.graphics.end()) {
        return {.value = unknown, .brief = unknown, .levels = {0}};
    }
    ResourceUse all{
        .value = busiest->isAsleep ? unknown : percentText(busiest->use),
        .about = busiest->name,
        .brief = busiest->isAsleep ? unknown : percentText(busiest->use),
        .levels = {busiest->use},
        .facts = {
            {tr("Temperature"), degrees(busiest->temperature)},
            {tr("Power"), busiest->power > 0 ? written("%.1f W", busiest->power) : unknown},
            {tr("Speed"), clockText(busiest->frequency)},
            {tr("Memory"), busiest->memory ? size(busiest->memory) : unknown}
        }
    };
    if (busiest->memoryTotal) {
        all.facts.push_back({tr("Memory Total"), size(busiest->memoryTotal)});
        const uint64_t used = std::min(busiest->memory, busiest->memoryTotal);
        all.partsTitle = tr("Memory");
        all.parts = {
            partOf(tr("Used"), used, busiest->memoryTotal),
            partOf(tr("Free"), busiest->memoryTotal - used, busiest->memoryTotal)
        };
        all.whole = percentText(share(used, busiest->memoryTotal));
    }
    for (const ComputerUse::Graphics &card : use.graphics) {
        if (&card != &*busiest) {
            all.facts.push_back({card.name, card.isAsleep ? tr("Asleep") : percentText(card.use)});
        }
    }
    return all;
}

ResourceUse diskUse(const ComputerUse &use) {
    return {
        .value = rate(use.diskRead + use.diskWritten),
        .about = use.diskName,
        .brief = rate(use.diskRead + use.diskWritten),
        .levels = {use.diskRead, use.diskWritten},
        .facts =
            {{tr("Reading"), rate(use.diskRead)},
             {tr("Writing"), rate(use.diskWritten)},
             {tr("Temperature"), degrees(use.diskTemperature)},
             {tr("Read"), size(use.diskReadTotal)},
             {tr("Written"), size(use.diskWrittenTotal)},
             {tr("Free"), use.spaceTotal ? size(use.spaceTotal - use.space) : unknown}},
        .partsTitle = tr("Space"),
        .parts =
            {partOf(tr("Used"), use.space, use.spaceTotal),
             partOf(tr("Free"), use.spaceTotal - use.space, use.spaceTotal)},
        .whole = percentText(share(use.space, use.spaceTotal))
    };
}

ResourceUse networkUse(const ComputerUse &use) {
    const uint64_t total = use.receivedTotal + use.sentTotal;
    return {
        .value = rate(use.received + use.sent),
        .about = use.interface,
        .brief = rate(use.received + use.sent),
        .levels = {use.received, use.sent},
        .facts =
            {{tr("Receiving"), rate(use.received)},
             {tr("Sending"), rate(use.sent)},
             {tr("Connections"), std::to_string(use.connections)},
             {tr("Received"), size(use.receivedTotal)},
             {tr("Sent"), size(use.sentTotal)},
             // What each of them has in the table.
             {tr("By Program"), use.isNetworkWhole ? tr("All") : "TCP only"}},
        .partsTitle = tr("Since It Started"),
        .parts = {partOf(tr("Received"), use.receivedTotal, total), partOf(tr("Sent"), use.sentTotal, total)},
        .whole = size(total)
    };
}

} // namespace

ResourceUse resourceUse(Resource resource, const ComputerUse &use) {
    switch (resource) {
        case Resource::Memory:
            return memoryUse(use);
        case Resource::Graphics:
            return graphicsUse(use);
        case Resource::Disk:
            return diskUse(use);
        case Resource::Network:
            return networkUse(use);
        default:
            return processorUse(use);
    }
}

double chartEnd(double most) {
    // What is hardly anything does not look like a lot.
    double unit = 1024;
    double end = 100 * unit;
    while (end < most) {
        for (const int step : {2, 4, 10, 20, 40, 100, 200, 400}) {
            end = step * unit;
            if (end >= most && end >= 100 * 1024) {
                return end;
            }
        }
        unit *= 1024;
    }
    return end;
}

std::string timeText(double seconds) {
    const auto minutes = static_cast<int>(seconds / 60);
    const int hours = minutes / 60;
    return hours >= 24 ? written("%d d %d h", hours / 24, hours % 24)
           : hours     ? written("%d h %d min", hours, minutes % 60)
                       : written("%d min", minutes);
}

} // namespace dewmorph
