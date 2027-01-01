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

double valueOf(const ProcessUse &use, ActivityColumn column) {
    switch (column) {
        case ActivityColumn::Processor:
            return use.processor;
        case ActivityColumn::ProcessorTime:
            return use.processorTime;
        case ActivityColumn::Threads:
            return use.threads;
        case ActivityColumn::Memory:
            return static_cast<double>(use.memory);
        case ActivityColumn::Graphics:
            return use.graphics;
        case ActivityColumn::GraphicsTime:
            return use.graphicsTime;
        case ActivityColumn::Energy:
            return (use.processor + graphicsWeight * use.graphics) * 100;
        case ActivityColumn::Power:
            return use.power * 100;
        case ActivityColumn::Awake:
            return use.isKeepingAwake;
        case ActivityColumn::Written:
            return static_cast<double>(use.diskWritten);
        case ActivityColumn::Read:
            return static_cast<double>(use.diskRead);
        case ActivityColumn::Sent:
            return use.sent;
        case ActivityColumn::Received:
            return use.received;
        case ActivityColumn::Id:
            return use.id;
        default:
            return 0;
    }
}

void add(ActivityRow &row, const ProcessUse &process) {
    ProcessUse &use = row.use;
    use.processor += process.processor;
    use.processorTime += process.processorTime;
    use.threads += process.threads;
    use.memory += process.memory;
    use.graphics = std::min(1.0, use.graphics + process.graphics);
    use.graphicsTime += process.graphicsTime;
    use.power += process.power;
    use.isKeepingAwake = use.isKeepingAwake || process.isKeepingAwake;
    use.disk += process.disk;
    use.diskRead += process.diskRead;
    use.diskWritten += process.diskWritten;
    use.network += process.network;
    use.received += process.received;
    use.sent += process.sent;
    use.user = process.user;
    row.processes.push_back(process);
}

ActivityRow rowOf(const ActivityGroup &group, const ProcessUse &process) {
    return {
        .key = std::to_string(process.id) + " " + std::to_string(process.start),
        .title = process.name,
        .kind = group.kind,
        .application = group.application,
        .isProgram = true,
        .use = process,
        .processes = {process}
    };
}

std::string written(const char *format, double value) {
    std::array<char, 32> text{};
    std::snprintf(text.data(), text.size(), format, value);
    return text.data();
}

// "4.20", "1:03.52", "2:04:10.00"
std::string timeText(double seconds) {
    const auto minutes = static_cast<int>(seconds / 60);
    const std::string rest = written(minutes ? "%05.2f" : "%.2f", seconds - 60.0 * minutes);
    return minutes >= 60 ? std::to_string(minutes / 60) + ":" + written("%02.0f", minutes % 60) + ":" + rest
           : minutes     ? std::to_string(minutes) + ":" + rest
                         : rest;
}

void sortRows(std::vector<ActivityRow> &rows, const ActivitySort &sort, bool isOfAll = false) {
    std::ranges::stable_sort(rows, [&](const ActivityRow &one, const ActivityRow &other) {
        // What is of no application is always at the end.
        if (!isOfAll && one.kind != other.kind) {
            return one.kind < other.kind;
        }
        const double first = valueOf(one.use, sort.column);
        const double second = valueOf(other.use, sort.column);
        if (first != second) {
            return sort.isAscending ? first < second : first > second;
        }
        const bool isOfUser = sort.column == ActivityColumn::User;
        const auto name = [&](const ActivityRow &row) {
            return std::tuple(isOfUser ? row.use.user : "", folded(row.title), row.key);
        };
        return (sort.column == ActivityColumn::Name || isOfUser) && !sort.isAscending
                   ? name(one) > name(other)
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
            programs.push_back(rowOf({.kind = row.kind, .application = row.application}, process));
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

std::vector<ActivityRow> programRows(
    const std::vector<ActivityGroup> &groups,
    const ActivitySort &sort,
    bool isOfUser,
    const std::string &text,
    const std::map<std::string, std::string> &names
) {
    const std::string wanted = folded(text);
    std::vector<ActivityRow> rows;
    for (const ActivityGroup &group : groups) {
        for (const ProcessUse &process : group.processes) {
            if (isOfUser && !process.isOwn) {
                continue;
            }
            ActivityRow row = rowOf(group, process);
            row.isFirst =
                group.kind == ActivityGroup::Kind::Application &&
                std::ranges::find(group.processes, process.parent, &ProcessUse::id) == group.processes.end();
            if (row.isFirst) {
                const auto name = names.find(group.application);
                row.title = name == names.end() ? group.application : name->second;
            }
            if (folded(row.title).find(wanted) != std::string::npos ||
                folded(process.name).find(wanted) != std::string::npos) {
                rows.push_back(std::move(row));
            }
        }
    }
    sortRows(rows, sort, true);
    return rows;
}

std::string columnText(const ActivityRow &row, ActivityColumn column) {
    const ProcessUse &use = row.use;
    switch (column) {
        case ActivityColumn::Name:
            return "";
        case ActivityColumn::Processor:
        case ActivityColumn::Graphics:
            return written("%.1f", valueOf(use, column) * 100);
        case ActivityColumn::Energy:
            return written("%.1f", valueOf(use, column));
        case ActivityColumn::Power:
            return written("%.2f", valueOf(use, column));
        // Nothing here puts a program to sleep by itself.
        case ActivityColumn::Nap:
            return tr("No");
        case ActivityColumn::Awake:
            return use.isKeepingAwake ? tr("Yes") : tr("No");
        case ActivityColumn::ProcessorTime:
        case ActivityColumn::GraphicsTime:
            return timeText(valueOf(use, column));
        case ActivityColumn::Threads:
            return std::to_string(use.threads);
        case ActivityColumn::Id:
            return row.isProgram ? std::to_string(use.id) : "";
        case ActivityColumn::User:
            return use.user;
        default:
            return sizeText(valueOf(use, column));
    }
}

std::string percentText(double part) {
    return written("%.2f%%", part * 100);
}

std::string sizeText(double bytes) {
    constexpr std::array units{"KB", "MB", "GB", "TB"};
    constexpr std::array formats{"%.0f ", "%.1f ", "%.2f ", "%.2f "};
    if (bytes < 1) {
        return "0 bytes";
    }
    double value = bytes / 1024;
    size_t unit = 0;
    while (value >= 999.5 && unit + 1 < units.size()) {
        value /= 1024;
        ++unit;
    }
    return written(formats[unit], value) + units[unit];
}

} // namespace dewmorph
