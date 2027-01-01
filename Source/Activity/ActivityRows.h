//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityReader.h"
#include <set>

namespace dewmorph {

enum class Resource : uint8_t { Processor, Memory, Energy, Disk, Network };

// Of the table.
enum class ActivityColumn : uint8_t {
    Name,
    Processor,
    ProcessorTime,
    Threads,
    Memory,
    Graphics,
    GraphicsTime,
    Energy,
    Power,
    Nap,
    Awake,
    Written,
    Read,
    Sent,
    Received,
    Id,
    User
};

// Those of the user, or all of them, one by one, or under their applications.
enum class ActivityChoice : uint8_t { Own, All, Applications };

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
    ActivityColumn column = ActivityColumn::Processor;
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
    // The one that started the others of its application, which has its name and its icon.
    bool isFirst = false;
    bool isExpanded = false;
    // All that they use together. What only a program has is of a program only.
    ProcessUse use{};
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

// Each program by itself, in the order of them all.
std::vector<ActivityRow> programRows(
    const std::vector<ActivityGroup> &groups,
    const ActivitySort &sort,
    bool isOfUser,
    const std::string &text,
    const std::map<std::string, std::string> &names
);

// What is written of it in a column, and nothing in that of the names.
std::string columnText(const ActivityRow &row, ActivityColumn column);

std::string percentText(double part);

std::string sizeText(double bytes);

} // namespace dewmorph
