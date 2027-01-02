//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Menus/MenuController.h"
#include "Morphglass/Views/Widget/Widget.h"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace dewmorph {

constexpr int pluginApiVersion = 1;

enum class PluginMode : uint8_t { Stream, Poll };

enum class PluginTone : uint8_t {
    Default,
    Muted,
    Accent,
    Green,
    Yellow,
    Orange,
    Red,
    Blue,
    Cyan,
    Purple,
    Pink
};

struct PluginColor {
    PluginTone tone = PluginTone::Default;
    std::optional<uint32_t> rgb{};

    bool operator==(const PluginColor &) const = default;
};

enum class SegmentKind : uint8_t { Stacked, Pair, Text, Symbol, Meter, Image };

struct PluginSegment {
    SegmentKind kind = SegmentKind::Text;
    // Top label for Stacked, or top line for Pair.
    std::string label{};
    // Bottom value for Stacked, bottom line for Pair, text for Text, symbol name for Symbol, or
    // what an SVG has for Image, which takes the color.
    std::string value{};
    PluginColor labelColor{.tone = PluginTone::Muted};
    PluginColor valueColor{.tone = PluginTone::Default};
    // 0..1 for Meter.
    double progress = 0;
    // Keeps width stable when digits change.
    double minWidth = 0;
    // Optional point size override for Symbol or Text, and the side of an Image.
    double size = 0;

    bool operator==(const PluginSegment &) const = default;
};

struct PluginMenuRow {
    enum class Kind : uint8_t { Title, Property, Choice, Switch, Button, Note, Header, Segmented, PopUp, Footer, View };

    Kind kind = Kind::Choice;
    std::string id{};
    std::string title{};
    std::string detail{};
    std::string value{};
    std::string icon{};
    // In a circle at the start, which is colored while it is on.
    std::string symbol{};
    // Of a view: JSON of the parts that widgets are made of.
    std::string content{};
    // Optional Dewmorph shell action (e.g. "activity", "settings", "search", "disable-plugin").
    std::string shellAction{};
    std::optional<PluginColor> tint{};
    std::vector<std::string> options{};
    size_t selectedIndex = 0;
    std::string buttonTitle{};
    std::string buttonIcon{};
    std::string buttonId{};
    bool buttonProminent = false;
    bool buttonEnabled = true;
    std::string secondaryId{};
    std::string secondaryTitle{};
    bool secondaryClosesMenu = false;
    bool closesMenu = false;
    // Of a title: whether there is a switch at its end.
    bool hasSwitch = false;
    bool isOn = false;
    bool isEnabled = true;

    bool operator==(const PluginMenuRow &) const = default;
};

struct PluginMenuSection {
    std::string title{};
    std::vector<PluginMenuRow> rows{};
    std::string id{};

    bool operator==(const PluginMenuSection &) const = default;
};

// What its author lets the user choose, and its page in the settings shows.
struct PluginSetting {
    enum class Kind : uint8_t {
        Switch,
        PopUp,
        // The name of those that follow it.
        Title,
        // Opens those that are in it.
        Page,
        // Something to do.
        Button,
        // Something to write that is not kept here, as a password. The plugin keeps it.
        Secret
    };

    struct Option {
        std::string value{};
        std::string title{};

        bool operator==(const Option &) const = default;
    };

    Kind kind = Kind::Switch;
    std::string id{};
    std::string title{};
    std::string detail{};
    // Until something is chosen: "on" or "off" of a switch.
    std::string value{};
    std::vector<Option> options{};
    // The page that it is in, if any.
    std::string page{};
    // Of a page: a file of the plugin.
    std::filesystem::path image{};

    // Whether it is something that is chosen, and can be that.
    bool takes(const std::string &value) const;

    bool operator==(const PluginSetting &) const = default;
};

// One that it offers for the desktop and the notification center. What is in it comes with its updates.
struct PluginWidget {
    std::string id{};
    std::string name{};
    std::string description{};
    // By size, from the smallest.
    std::vector<morphglass::WidgetFamily> families{};
    bool hasGlass = false;
    // What a press of it does in Dewmorph, such as "activity".
    std::string shellAction{};

    bool operator==(const PluginWidget &) const = default;
};

// By the name of each setting.
using PluginValues = std::map<std::string, std::string>;

struct PluginManifest {
    int apiVersion = 0;
    std::string id{};
    std::string name{};
    std::string description{};
    std::string version{};
    std::string author{};
    std::string symbol{"cube"};
    PluginTone color = PluginTone::Blue;
    // A picture of its own, in place of the symbol.
    std::filesystem::path icon{};
    std::filesystem::path directory{};
    std::filesystem::path executable{};
    PluginMode mode = PluginMode::Stream;
    unsigned intervalMs = 2000;
    bool enabledByDefault = true;
    std::vector<PluginSetting> settings{};
    std::vector<PluginWidget> widgets{};

    // Those of these that it has and can have.
    PluginValues valid(const PluginValues &values) const;

    bool operator==(const PluginManifest &) const = default;
};

struct PluginItem {
    // Monotonic runtime ID assigned by PluginService, starting at 1.
    uint32_t number = 0;
    PluginManifest manifest{};
    bool visible = false;
    std::string accessibility{};
    std::vector<PluginSegment> segments{};
    std::vector<PluginMenuSection> menu{};
    // What is in each of its widgets, by its id, as the JSON that it sent.
    std::map<std::string, std::string> widgets{};
    // What the plugin says that its settings are, for those that are chosen in its own menu too.
    PluginValues values{};
    // How many times it has said something else than what it was told.
    uint32_t changes = 0;

    bool operator==(const PluginItem &) const = default;
};

struct PluginActions {
    std::function<void(const std::string &id)> click{};
    std::function<void(const std::string &id, const std::string &action, const std::string &value)> invoke{};
    std::function<void(const std::string &id, bool isOpen)> setPopoverOpen{};
    std::function<void(const std::string &id, bool isEnabled)> setEnabled{};
};

// Priority-ordered search paths for plugins. First match for a given id wins.
std::vector<std::filesystem::path> pluginSearchDirectories();

// Where those that the user installs are.
std::filesystem::path userPluginFolder();

// Reads and validates a single plugin.json manifest.
std::optional<PluginManifest> parsePluginManifest(const std::filesystem::path &manifestFile);

// Scans `roots` for `<subdir>/plugin.json`, deduplicated by id and sorted by name then id.
std::vector<PluginManifest> discoverPlugins(const std::vector<std::filesystem::path> &roots = pluginSearchDirectories());

// Parses a single NDJSON update line into `item`. Returns false for malformed or oversized payloads.
bool parsePluginUpdate(const std::string &jsonLine, PluginItem &item);

// Runs the plugin once for what a button or a secret of its settings asks, with what was written as its
// input. What it says is for the user, and it waits for it. Not on the main thread.
struct PluginAnswer {
    bool isDone = false;
    std::string text{};

    bool operator==(const PluginAnswer &) const = default;
};
PluginAnswer tellPlugin(const PluginManifest &plugin, const std::string &setting, const std::string &text);

class PluginMenuCache;

// Builds native Morphglass MenuSections for a plugin popover.
std::vector<MenuSection> pluginMenu(
    const PluginItem &item,
    const PluginActions &actions,
    const std::function<void(const std::string &shellAction)> &hear,
    PluginMenuCache *cache = nullptr,
    const std::function<void()> &close = {}
);

} // namespace dewmorph
