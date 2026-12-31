//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/Keyboard.h"
#include "Language/Language.h"
#include "Language/Language.h"
#include "Services/DBus.h"
#include "Settings/Shortcuts.h"
#include <algorithm>
#include <gio/gio.h>
#include <regex>
#include <sstream>

namespace dewmorph {
namespace {
namespace fs = std::filesystem;

constexpr const char *rulesFile = "/usr/share/X11/xkb/rules/evdev.lst";
constexpr const char *ownFile = "dewmorph.kdl";

std::vector<std::string> parted(const std::string &text) {
    std::vector<std::string> parts;
    std::istringstream all(text);
    for (std::string part; std::getline(all, part, ',');) {
        parts.emplace_back(g_strstrip(part.data()));
    }
    return parts;
}

template <class Part> std::string joined(const std::vector<Part> &parts, const auto &textOf) {
    std::string text;
    for (size_t index = 0; index < parts.size(); ++index) {
        text += (index ? "," : "") + textOf(parts[index]);
    }
    return text;
}

bool isOf(const std::string &option, const std::vector<std::string> &kinds) {
    return std::ranges::any_of(kinds, [&](const std::string &kind) { return option.starts_with(kind); });
}

// What niri takes when its configuration has none.
std::vector<KeyboardLayout> systemLayouts() {
    g_autoptr(GDBusConnection) bus = dbus::connect(G_BUS_TYPE_SYSTEM, nullptr);
    constexpr const char *name = "org.freedesktop.locale1";
    g_autoptr(GDBusProxy) proxy = bus ? g_dbus_proxy_new_sync(
                                            bus,
                                            G_DBUS_PROXY_FLAGS_DO_NOT_CONNECT_SIGNALS,
                                            nullptr,
                                            name,
                                            "/org/freedesktop/locale1",
                                            name,
                                            nullptr,
                                            nullptr
                                        )
                                      : nullptr;
    const auto property = [&](const char *name) {
        return proxy ? parted(dbus::text(dbus::property(proxy, name).get())) : std::vector<std::string>();
    };
    const auto names = property("X11Layout");
    auto variants = property("X11Variant");
    variants.resize(std::max(variants.size(), names.size()));
    std::vector<KeyboardLayout> layouts;
    for (size_t index = 0; index < names.size(); ++index) {
        layouts.push_back({names[index], variants[index]});
    }
    return layouts.empty() ? std::vector<KeyboardLayout>{{"us"}} : layouts;
}

} // namespace

std::string Keyboard::option(const std::vector<std::string> &kinds) const {
    const auto found = std::ranges::find_if(options, [&](const auto &each) { return isOf(each, kinds); });
    return found == options.end() ? "" : *found;
}

void Keyboard::setOption(const std::vector<std::string> &kinds, const std::string &option) {
    std::erase_if(options, [&](const auto &each) { return isOf(each, kinds); });
    if (!option.empty()) {
        options.push_back(option);
    }
}

Keyboard readKeyboard(const std::string &configuration) {
    static const std::regex written(
        R"re((?:^|[\s{;])(?:(layout|variant|options)\s+"([^"]*)"|repeat-(delay|rate)\s+(\d{1,5})(?!\d)))re"
    );
    Keyboard keyboard;
    std::vector<std::string> names;
    std::vector<std::string> variants;
    std::istringstream lines(configuration);
    for (std::string line; std::getline(lines, line);) {
        line = line.substr(0, line.find("//"));
        for (std::sregex_iterator each(line.begin(), line.end(), written), end; each != end; ++each) {
            const std::string name = (*each)[1];
            if (name == "layout") {
                names = parted((*each)[2]);
                // It was of the ones before.
                variants.clear();
            } else if (name == "variant") {
                variants = parted((*each)[2]);
            } else if (name == "options") {
                keyboard.options = parted((*each)[2]);
            } else {
                ((*each)[3] == "delay" ? keyboard.delay : keyboard.rate) = std::stoi((*each)[4]);
            }
        }
    }
    variants.resize(std::max(variants.size(), names.size()));
    for (size_t index = 0; index < names.size(); ++index) {
        keyboard.layouts.push_back({names[index], variants[index]});
    }
    return keyboard;
}

std::string writtenKeyboard(const Keyboard &keyboard) {
    const auto itself = [](const std::string &option) { return option; };
    return "// \"Keyboard\", in the settings of Dewmorph, writes this file whole.\n"
           "input {\n    keyboard {\n        xkb {\n            layout \"" +
           joined(keyboard.layouts, [](const KeyboardLayout &each) { return each.name; }) +
           "\"\n            variant \"" +
           joined(keyboard.layouts, [](const KeyboardLayout &each) { return each.variant; }) +
           "\"\n            options \"" + joined(keyboard.options, itself) +
           "\"\n        }\n        repeat-delay " + std::to_string(keyboard.delay) +
           "\n        repeat-rate " + std::to_string(keyboard.rate) + "\n    }\n}\n";
}

std::vector<LayoutName> readLayoutNames(const std::string &rules) {
    static const std::regex ofLayout(R"(^\s+(\S+)\s+(.+)$)");
    static const std::regex ofVariant(R"(^\s+(\S+)\s+([^\s:]+):\s+(.+)$)");
    std::vector<LayoutName> names;
    std::string part;
    std::istringstream lines(rules);
    for (std::string line; std::getline(lines, line);) {
        std::smatch words;
        if (line.starts_with("! ")) {
            part = line.substr(2);
        } else if (part == "layout" && std::regex_match(line, words, ofLayout) && words[1] != "custom") {
            names.push_back({{words[1]}, tr(words[2].str())});
        } else if (part == "variant" && std::regex_match(line, words, ofVariant)) {
            names.push_back({{words[2], words[1]}, tr(words[3].str())});
        }
    }
    std::ranges::stable_sort(names, {}, &LayoutName::title);
    return names;
}

std::vector<LayoutName> layoutNames() {
    return readLayoutNames(readConfiguration(rulesFile));
}

std::string layoutTitle(const std::vector<LayoutName> &names, const KeyboardLayout &layout) {
    const auto found = std::ranges::find(names, layout, &LayoutName::layout);
    return found != names.end()     ? found->title
           : layout.variant.empty() ? layout.name
                                    : layout.name + " (" + layout.variant + ")";
}

std::optional<Keyboard> userKeyboard() {
    if (!isNiri()) {
        return std::nullopt;
    }
    const auto files = configurationFiles();
    const fs::path own = files.front().parent_path() / ownFile;
    std::string all;
    for (const fs::path &file : files) {
        // It is the last one that is included, and has the last word.
        all += file == own ? "" : readConfiguration(file) + "\n";
    }
    if (std::ranges::find(files, own) != files.end()) {
        all += readConfiguration(own);
    }
    Keyboard keyboard = readKeyboard(all);
    if (keyboard.layouts.empty()) {
        keyboard.layouts = systemLayouts();
    }
    return keyboard;
}

std::string setUserKeyboard(const Keyboard &keyboard) {
    const fs::path configuration = configurationFiles().front();
    if (!isNiri() || !fs::is_regular_file(configuration)) {
        return tr("There is no configuration of niri to write it in");
    }
    const fs::path own = configuration.parent_path() / ownFile;
    const bool wasThere = fs::exists(own);
    const std::string before = readConfiguration(own);
    const auto writeOwn = [&](const std::string &text) {
        return g_file_set_contents(own.c_str(), text.data(), static_cast<gssize>(text.size()), nullptr) != 0;
    };
    const auto undo = [&] {
        std::error_code error;
        if (wasThere) {
            writeOwn(before);
        } else {
            fs::remove(own, error);
        }
    };
    if (!writeOwn(writtenKeyboard(keyboard))) {
        return std::string(ownFile) + tr(" cannot be written");
    }
    const auto files = configurationFiles();
    const std::string text = readConfiguration(configuration);
    const bool isIncluded = std::ranges::find(files, own) != files.end();
    if (!isIncluded &&
        !writeConfiguration(
            configuration,
            text + (text.empty() || text.ends_with("\n") ? "" : "\n") + "include \"./" + ownFile + "\"\n"
        )) {
        undo();
        return configuration.filename().string() + tr(" cannot be written");
    }
    if (!isAccepted(configuration)) {
        if (!isIncluded) {
            writeConfiguration(configuration, text);
        }
        undo();
        return tr("niri does not accept it, and nothing was changed");
    }
    return "";
}

} // namespace dewmorph
