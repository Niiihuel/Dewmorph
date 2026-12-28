//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Applications/ApplicationIcon.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <ranges>

namespace dewmorph {
namespace {
namespace fs = std::filesystem;

// Where applications install what they bring, the user's own first.
std::vector<fs::path> dataFolders() {
    const auto variable = [](const char *name, std::string otherwise) {
        const char *value = std::getenv(name);
        return value && *value ? std::string(value) : otherwise;
    };
    const std::string home = variable("HOME", "");
    std::vector<fs::path> folders{variable("XDG_DATA_HOME", home + "/.local/share")};
    for (const auto part :
         variable("XDG_DATA_DIRS", "/usr/local/share:/usr/share") | std::views::split(':')) {
        folders.emplace_back(std::string(part.begin(), part.end()));
    }
    return folders;
}

std::string lowercase(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return std::tolower(c); });
    return text;
}

// shortcut: only bitmaps of the theme every application installs in, no SVG and none of the user's theme;
// look them up as the icon theme specification says when the icons of the tray come, which need it.
std::shared_ptr<const morphglass::Image> bitmap(const std::string &name) {
    std::error_code error;
    if (name.starts_with('/')) {
        return morphglass::Image::fromFile(name);
    }
    // An application names itself, and it must not name a file elsewhere.
    if (name.empty() || name.find('/') != std::string::npos) {
        return nullptr;
    }
    const std::string file = name + ".png";
    for (const fs::path &folder : dataFolders()) {
        // The smallest one that is sharp at twice the size it is shown.
        for (const char *size : {"64x64", "128x128", "256x256", "512x512", "48x48"}) {
            if (const auto path = folder / "icons/hicolor" / size / "apps" / file; fs::exists(path, error)) {
                return morphglass::Image::fromFile(path);
            }
        }
        if (const auto path = folder / "pixmaps" / file; fs::exists(path, error)) {
            return morphglass::Image::fromFile(path);
        }
    }
    return nullptr;
}

// What an application's entry in the menus has.
struct Entry {
    std::string name;
    std::string icon;
};

// None when the entry is not known by any of the names.
std::optional<Entry> readEntry(const fs::path &path, const std::vector<std::string> &names) {
    const auto isKnown = [&](std::string text) {
        return std::ranges::find(names, lowercase(std::move(text))) != names.end();
    };
    std::ifstream file(path);
    Entry entry;
    bool known = isKnown(path.stem().string());
    // Other groups are for actions, with names and icons of their own.
    for (std::string line;
         std::getline(file, line) && (!line.starts_with('[') || line == "[Desktop Entry]");) {
        if (line.starts_with("Icon=")) {
            entry.icon = line.substr(5);
        } else if (line.starts_with("Name=")) {
            entry.name = line.substr(5);
            known = known || isKnown(line.substr(5));
        } else if (line.starts_with("StartupWMClass=")) {
            known = known || isKnown(line.substr(15));
        } else if (line.starts_with("Exec=")) {
            known = known || isKnown(fs::path(line.substr(5, line.find(' ') - 5)).filename().string());
        }
    }
    return known ? std::optional(entry) : std::nullopt;
}

} // namespace

std::shared_ptr<const morphglass::Image> applicationIcon(const std::vector<std::string> &names) {
    std::vector<std::string> lowered;
    for (const std::string &name : names) {
        lowered.push_back(lowercase(name));
        for (const std::string &candidate : {name, lowered.back()}) {
            // Only an entry may name a file, not what an application says of itself.
            if (auto image = candidate.starts_with('/') ? nullptr : bitmap(candidate)) {
                return image;
            }
        }
    }
    std::error_code error;
    for (const fs::path &folder : dataFolders()) {
        for (const auto &entry : fs::directory_iterator(folder / "applications", error)) {
            if (entry.path().extension() != ".desktop") {
                continue;
            }
            if (const auto known = readEntry(entry.path(), lowered)) {
                if (auto image = bitmap(known->icon)) {
                    return image;
                }
            }
        }
    }
    return nullptr;
}

std::string applicationName(const std::string &identifier) {
    // Some entries leave their keys empty, and would be taken for it.
    if (identifier.empty()) {
        return "";
    }
    const std::vector<std::string> names{lowercase(identifier)};
    std::error_code error;
    // Its own entry has its identifier for a name, and others may start the same program.
    if (identifier.find('/') == std::string::npos) {
        for (const fs::path &folder : dataFolders()) {
            const auto path = folder / "applications" / (identifier + ".desktop");
            if (const auto entry = readEntry(path, names); entry && !entry->name.empty()) {
                return entry->name;
            }
        }
    }
    for (const fs::path &folder : dataFolders()) {
        for (const auto &each : fs::directory_iterator(folder / "applications", error)) {
            if (each.path().extension() == ".desktop") {
                if (const auto entry = readEntry(each.path(), names); entry && !entry->name.empty()) {
                    return entry->name;
                }
            }
        }
    }
    return identifier.substr(identifier.rfind('.') + 1);
}

} // namespace dewmorph
