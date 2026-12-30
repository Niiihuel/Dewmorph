//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityDetails.h"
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

ResourceUse processorUse(const ComputerUse &use) {
    return {
        .value = percentText(use.processor),
        .about = use.processorName,
        .levels = {use.processor},
        .facts = {
            {"Temperature", degrees(use.temperature)},
            {"Speed", clockText(use.frequency)},
            {"Load", written("%.2f", use.load)},
            {"Programs", std::to_string(use.processes.size())},
            {"Threads", std::to_string(use.threads)},
            {"Uptime", timeText(use.uptime)}
        }
    };
}

ResourceUse memoryUse(const ComputerUse &use) {
    return {
        .value = size(use.memory),
        .about = "of " + size(use.memoryTotal),
        .levels = {share(use.memory, use.memoryTotal)},
        .facts = {
            {"Available", size(use.memoryTotal - std::min(use.memoryTotal, use.memory))},
            {"Cached", size(use.memoryCached)},
            {"Pressure", percentText(use.memoryPressure)},
            {"Swap Used", size(use.swap)},
            {"Compressed", use.compressed ? size(use.compressed) : unknown},
            {"Swap Size", use.swapTotal ? size(use.swapTotal) : unknown}
        }
    };
}

ResourceUse graphicsUse(const ComputerUse &use) {
    // Of two cards, the one that works.
    const auto busiest = std::ranges::max_element(use.graphics, {}, [](const ComputerUse::Graphics &card) {
        return card.isAsleep ? -1 : card.use;
    });
    if (busiest == use.graphics.end()) {
        return {.value = unknown, .levels = {0}};
    }
    ResourceUse all{
        .value = busiest->isAsleep ? unknown : percentText(busiest->use),
        .about = busiest->name,
        .levels = {busiest->use},
        .facts = {
            {"Temperature", degrees(busiest->temperature)},
            {"Power", busiest->power > 0 ? written("%.1f W", busiest->power) : unknown},
            {"Speed", clockText(busiest->frequency)},
            {"Memory", busiest->memory ? size(busiest->memory) : unknown}
        }
    };
    if (busiest->memoryTotal) {
        all.facts.push_back({"Memory Total", size(busiest->memoryTotal)});
    }
    for (const ComputerUse::Graphics &card : use.graphics) {
        if (&card != &*busiest) {
            all.facts.push_back({card.name, card.isAsleep ? "Asleep" : percentText(card.use)});
        }
    }
    return all;
}

ResourceUse diskUse(const ComputerUse &use) {
    return {
        .value = rate(use.diskRead + use.diskWritten),
        .about = use.diskName,
        .levels = {use.diskRead, use.diskWritten},
        .facts = {
            {"Reading", rate(use.diskRead)},
            {"Writing", rate(use.diskWritten)},
            {"Temperature", degrees(use.diskTemperature)},
            {"Read", size(use.diskReadTotal)},
            {"Written", size(use.diskWrittenTotal)},
            {"Free", use.spaceTotal ? size(use.spaceTotal - use.space) : unknown}
        }
    };
}

ResourceUse networkUse(const ComputerUse &use) {
    return {
        .value = rate(use.received + use.sent),
        .about = use.interface,
        .levels = {use.received, use.sent},
        .facts = {
            {"Receiving", rate(use.received)},
            {"Sending", rate(use.sent)},
            {"Connections", std::to_string(use.connections)},
            {"Received", size(use.receivedTotal)},
            {"Sent", size(use.sentTotal)},
            // What each of them has in the table.
            {"By Program", use.isNetworkWhole ? "All" : "TCP only"}
        }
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
