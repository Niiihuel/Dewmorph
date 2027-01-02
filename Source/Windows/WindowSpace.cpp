//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Windows/WindowSpace.h"
#include "Settings/Shortcuts.h"
#include <cmath>
#include <format>
#include <regex>
#include <sstream>

namespace dewmorph {
namespace {

constexpr const char *ownFile = "dewmorph-windows.kdl";

std::string withoutComments(const std::string &configuration) {
    std::string text;
    std::istringstream lines(configuration);
    for (std::string line; std::getline(lines, line);) {
        text += line.substr(0, line.find("//")) + "\n";
    }
    return text;
}

// Of what is there twice, the last.
std::optional<double> lastNumber(const std::string &text, const std::regex &named) {
    std::optional<double> found;
    for (std::sregex_iterator each(text.begin(), text.end(), named), end; each != end; ++each) {
        found = std::stod((*each)[1]);
    }
    return found;
}

} // namespace

WindowShape readWindowShape(const std::string &configuration) {
    static const std::regex ofGaps(R"((?:^|[\s{;])gaps\s+(\d+(?:\.\d+)?))");
    static const std::regex ofCorners(R"((?:^|[\s{;])geometry-corner-radius\s+(\d+(?:\.\d+)?))");
    const std::string text = withoutComments(configuration);
    return {.gaps = lastNumber(text, ofGaps), .cornerRadius = lastNumber(text, ofCorners)};
}

std::string writtenWindowShape(const WindowShape &shape) {
    std::string text = "// \"Appearance\", in the settings of Dewmorph, writes this file whole.\n";
    if (shape.gaps) {
        text += std::format("layout {{\n    gaps {}\n}}\n", *shape.gaps);
    }
    if (shape.cornerRadius) {
        text += std::format(
            "window-rule {{\n    geometry-corner-radius {}\n    clip-to-geometry true\n}}\n", *shape.cornerRadius
        );
    }
    return text;
}

std::string setUserWindowShape(const WindowShape &change) {
    const auto own = configurationFiles().front().parent_path() / ownFile;
    WindowShape shape = readWindowShape(readConfiguration(own));
    shape.gaps = change.gaps ? change.gaps : shape.gaps;
    shape.cornerRadius = change.cornerRadius ? change.cornerRadius : shape.cornerRadius;
    return writeOwnConfiguration(ownFile, writtenWindowShape(shape));
}

void WindowSpaceWatch::open(GDBusConnection *) {
    if (isNiri()) {
        const auto changed = +[](GFileMonitor *, GFile *, GFile *, GFileMonitorEvent, WindowSpaceWatch *self) {
            // It may name other files now.
            self->perform([self] {
                self->close();
                self->open(nullptr);
            });
        };
        for (const auto &each : configurationFiles()) {
            g_autoptr(GFile) file = g_file_new_for_path(each.c_str());
            GFileMonitor *monitor = g_file_monitor_file(file, G_FILE_MONITOR_WATCH_MOVES, nullptr, nullptr);
            if (monitor) {
                g_signal_connect(monitor, "changed", G_CALLBACK(changed), this);
                monitors_.push_back(monitor);
            }
        }
    }
    performOnMainThread([handler = handler_, space = userWindowSpace()] { (*handler)(space); });
}

void WindowSpaceWatch::close() {
    for (GFileMonitor *each : std::exchange(monitors_, {})) {
        g_signal_handlers_disconnect_by_data(each, this);
        g_object_unref(each);
    }
}

WindowSpace readWindowSpace(const std::string &configuration) {
    const std::string text = withoutComments(configuration);
    static const std::regex ofStruts(R"((?:^|[\s{;])struts\s*\{([^}]*)\})");
    static const std::regex ofSide(R"((top|bottom|left|right)\s+(-?\d+(?:\.\d+)?))");
    WindowSpace space;
    const WindowShape shape = readWindowShape(configuration);
    space.gaps = shape.gaps.value_or(space.gaps);
    space.cornerRadius = shape.cornerRadius.value_or(space.cornerRadius);
    const std::sregex_iterator end;
    for (std::sregex_iterator each(text.begin(), text.end(), ofStruts); each != end; ++each) {
        const std::string sides = (*each)[1];
        for (std::sregex_iterator side(sides.begin(), sides.end(), ofSide); side != end; ++side) {
            const std::string name = (*side)[1];
            (name == "top"      ? space.top
             : name == "bottom" ? space.bottom
             : name == "left"   ? space.left
                                : space.right) = std::stod((*side)[2]);
        }
    }
    return space;
}

std::optional<WindowSpace> userWindowSpace() {
    if (!isNiri()) {
        return std::nullopt;
    }
    std::string all;
    for (const auto &file : configurationFiles()) {
        all += readConfiguration(file) + "\n";
    }
    return readWindowSpace(all);
}

int extraUnderHeader(const std::optional<WindowSpace> &space, int wanted) {
    return space ? wanted - static_cast<int>(std::lround(space->gaps + space->top)) : 0;
}

int extraBesideDock(const std::optional<WindowSpace> &space, morphglass::DockEdge edge, int wanted) {
    if (!space) {
        return 0;
    }
    const double strut = edge == morphglass::DockEdge::Bottom ? space->bottom
                         : edge == morphglass::DockEdge::Left ? space->left
                                                              : space->right;
    return wanted - static_cast<int>(std::lround(space->gaps + strut));
}

} // namespace dewmorph
