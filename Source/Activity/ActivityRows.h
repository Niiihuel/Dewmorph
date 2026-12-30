//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityReader.h"
#include <set>

namespace dewmorph {

enum class Resource : uint8_t { Name, Processor, Memory, Graphics, Disk, Network };

// An application with its programs, or those that are of none.
struct ActivityGroup {
    enum class Kind : uint8_t { Application, Background, System };

    Kind kind = Kind::Application;
    // By which Wayland knows its windows, or its entry in the menus. Empty in the others.
    std::string application{};
    bool hasWindows = false;
    std::vector<ProcessUse> processes{};
};

// Each program goes with the window of the one that started it, or with the entry that it was opened from.
// The windows are those of `CompositorService::findApplications`.
std::vector<ActivityGroup>
groupProcesses(const std::vector<ProcessUse> &processes, const std::map<uint32_t, std::string> &windows);

struct ActivitySort {
    Resource resource = Resource::Processor;
    bool isAscending = false;

    bool operator==(const ActivitySort &) const = default;
};

// A line of the table: a group, or one of its programs under it.
struct ActivityRow {
    // The same while it is there.
    std::string key;
    std::string title;
    ActivityGroup::Kind kind = ActivityGroup::Kind::Application;
    std::string application{};
    bool hasWindows = false;
    bool isProgram = false;
    bool isExpanded = false;
    double processor = 0;
    uint64_t memory = 0;
    double graphics = 0;
    double disk = 0;
    double network = 0;
    // Those that end with it.
    std::vector<ProcessUse> processes{};
};

// The applications in their order, and after them what is of none. With a text there are those that have it
// in their name, and the programs that do under theirs. `names` are those of the applications for people.
std::vector<ActivityRow> activityRows(
    const std::vector<ActivityGroup> &groups,
    const ActivitySort &sort,
    const std::set<std::string> &expanded,
    const std::string &text,
    const std::map<std::string, std::string> &names
);

std::string percentText(double part);

std::string sizeText(double bytes);

} // namespace dewmorph
