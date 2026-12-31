//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityRows.h"
#include "Language/Language.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <glib.h>
#include <tuple>

namespace dewmorph {
namespace {

std::string folded(const std::string &text) {
    g_autofree char *result = g_utf8_casefold(text.c_str(), static_cast<gssize>(text.size()));
    return result;
}

double valueOf(const ActivityRow &row, Resource resource) {
    switch (resource) {
        case Resource::Memory:
            return static_cast<double>(row.memory);
        case Resource::Graphics:
            return row.graphics;
        case Resource::Disk:
            return row.disk;
        case Resource::Network:
            return row.network;
        default:
            return row.processor;
    }
}

void add(ActivityRow &row, const ProcessUse &process) {
    row.processor += process.processor;
    row.memory += process.memory;
    row.graphics = std::min(1.0, row.graphics + process.graphics);
    row.disk += process.disk;
    row.network += process.network;
    row.processes.push_back(process);
}

void sortRows(std::vector<ActivityRow> &rows, const ActivitySort &sort) {
    std::ranges::stable_sort(rows, [&](const ActivityRow &one, const ActivityRow &other) {
        // What is of no application is always at the end.
        if (one.kind != other.kind) {
            return one.kind < other.kind;
        }
        const double first = valueOf(one, sort.resource);
        const double second = valueOf(other, sort.resource);
        if (sort.resource != Resource::Name && first != second) {
            return sort.isAscending ? first < second : first > second;
        }
        const auto name = [](const ActivityRow &row) { return std::pair(folded(row.title), row.key); };
        return sort.resource == Resource::Name && !sort.isAscending ? name(one) > name(other)
                                                                    : name(one) < name(other);
    });
}

} // namespace

std::vector<ActivityGroup>
groupProcesses(const std::vector<ProcessUse> &processes, const std::map<uint32_t, std::string> &windows) {
    std::map<int, const ProcessUse *> byId;
    for (const ProcessUse &process : processes) {
        byId[process.id] = &process;
    }
    // An application can have another name in its windows than in its entry.
    std::map<std::string, std::string> ofEntries;
    std::map<int, std::string> roots;
    for (const auto &[id, application] : windows) {
        const auto found = byId.find(static_cast<int>(id));
        // shortcut: the windows of X11 are of the program that brings them to niri; those applications are
        // known by their entry only. Read _NET_WM_PID when one is opened in another way.
        if (application.empty() || found == byId.end() ||
            found->second->name.starts_with("xwayland-satellite")) {
            continue;
        }
        roots[found->first] = application;
        if (!found->second->entry.empty()) {
            ofEntries[folded(found->second->entry)] = application;
        }
    }
    std::map<std::string, std::string> spellings;
    for (const auto &[id, application] : roots) {
        spellings.try_emplace(folded(application), application);
    }
    const auto applicationOf = [&](const ProcessUse &process) -> std::string {
        const ProcessUse *each = &process;
        // They cannot go around, but what is read while it changes might.
        for (int steps = 0; steps < 64; ++steps) {
            if (const auto root = roots.find(each->id); root != roots.end()) {
                return root->second;
            }
            const auto parent = byId.find(each->parent);
            if (parent == byId.end()) {
                break;
            }
            each = parent->second;
        }
        if (process.entry.empty() || !process.isOwn) {
            return {};
        }
        const std::string entry = folded(process.entry);
        if (const auto found = ofEntries.find(entry); found != ofEntries.end()) {
            return found->second;
        }
        return spellings.try_emplace(entry, process.entry).first->second;
    };
    std::map<std::pair<ActivityGroup::Kind, std::string>, ActivityGroup> groups;
    for (const ProcessUse &process : processes) {
        const std::string application = applicationOf(process);
        const auto kind = !application.empty() ? ActivityGroup::Kind::Application
                          : process.isOwn      ? ActivityGroup::Kind::Background
                                               : ActivityGroup::Kind::System;
        ActivityGroup &group = groups[{kind, application}];
        group.kind = kind;
        group.application = application;
        group.hasWindows = group.hasWindows || roots.contains(process.id);
        group.processes.push_back(process);
    }
    std::vector<ActivityGroup> all;
    for (auto &[key, group] : groups) {
        all.push_back(std::move(group));
    }
    return all;
}

std::vector<ActivityRow> activityRows(
    const std::vector<ActivityGroup> &groups,
    const ActivitySort &sort,
    const std::set<std::string> &expanded,
    const std::string &text,
    const std::map<std::string, std::string> &names
) {
    const std::string wanted = folded(text);
    const auto isFound = [&](const std::string &name) {
        return folded(name).find(wanted) != std::string::npos;
    };
    std::vector<ActivityRow> rows;
    for (const ActivityGroup &group : groups) {
        const auto name = names.find(group.application);
        ActivityRow row{
            .key = group.kind == ActivityGroup::Kind::Background ? "background"
                   : group.kind == ActivityGroup::Kind::System   ? "system"
                                                                 : "application " + group.application,
            .title = group.kind == ActivityGroup::Kind::Background ? tr("Background")
                     : group.kind == ActivityGroup::Kind::System   ? tr("System")
                     : name == names.end()                         ? group.application
                                                                   : name->second,
            .kind = group.kind,
            .application = group.application,
            .hasWindows = group.hasWindows
        };
        for (const ProcessUse &process : group.processes) {
            add(row, process);
        }
        row.isExpanded = expanded.contains(row.key);
        rows.push_back(std::move(row));
    }
    sortRows(rows, sort);
    std::vector<ActivityRow> all;
    for (ActivityRow &row : rows) {
        std::vector<ActivityRow> programs;
        const bool isWhole = isFound(row.title);
        for (const ProcessUse &process : row.processes) {
            if (wanted.empty() || !isWhole ? !isFound(process.name) : !row.isExpanded) {
                continue;
            }
            ActivityRow program{
                .key = std::to_string(process.id) + " " + std::to_string(process.start),
                .title = process.name,
                .kind = row.kind,
                .application = row.application,
                .isProgram = true
            };
            add(program, process);
            programs.push_back(std::move(program));
        }
        if (!isWhole && programs.empty()) {
            continue;
        }
        // Those that are found are seen.
        row.isExpanded = row.isExpanded || (!wanted.empty() && !isWhole);
        const bool isExpanded = row.isExpanded;
        sortRows(programs, sort);
        all.push_back(std::move(row));
        if (isExpanded) {
            std::ranges::move(programs, std::back_inserter(all));
        }
    }
    return all;
}

std::string percentText(double part) {
    std::array<char, 16> text{};
    // What is not nothing does not say so.
    const double percent = part > 0 ? std::max(0.1, part * 100) : 0;
    std::snprintf(text.data(), text.size(), percent > 0 && percent < 99.95 ? "%.1f%%" : "%.0f%%", percent);
    return text.data();
}

std::string sizeText(double bytes) {
    constexpr std::array units{"KB", "MB", "GB", "TB"};
    double value = bytes / 1024;
    size_t unit = 0;
    while (value >= 999.5 && unit + 1 < units.size()) {
        value /= 1024;
        ++unit;
    }
    std::array<char, 32> text{};
    std::snprintf(
        text.data(), text.size(), value < 10 && unit > 0 ? "%.1f %s" : "%.0f %s", value, units[unit]
    );
    return text.data();
}

} // namespace dewmorph
