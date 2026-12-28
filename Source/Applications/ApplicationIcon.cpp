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

// shortcut: only bitmaps of the theme every application installs in, no SVG and none of the user's theme;
// look them up as the icon theme specification says once something here draws an SVG, which most of those
// are.
std::shared_ptr<const morphglass::Image> themeIcon(const std::string &name, const std::string &folder) {
    std::error_code error;
    const auto read = [&](const fs::path &path) {
        return fs::is_regular_file(path, error) ? morphglass::Image::fromFile(path) : nullptr;
    };
    if (name.starts_with('/')) {
        return read(name);
    }
    // An application names itself, and it must not name a file elsewhere.
    if (name.empty() || name.find('/') != std::string::npos) {
        return nullptr;
    }
    const std::string file = name + ".png";
    const auto readTheme = [&](const fs::path &theme, std::initializer_list<const char *> sizes) {
        std::shared_ptr<const morphglass::Image> image;
        for (const char *size : sizes) {
            for (const char *kind : {"apps", "status"}) {
                image = image ? image : read(theme / size / kind / file);
            }
        }
        return image;
    };
    // The smallest one that is sharp at twice the size it is shown, and then those that are not.
    const auto readSharp = [&](const fs::path &theme) {
        return readTheme(theme, {"64x64", "128x128", "256x256", "512x512", "48x48"});
    };
    const auto readSmall = [&](const fs::path &theme) {
        return readTheme(theme, {"32x32", "24x24", "22x22", "16x16"});
    };
    if (!folder.empty()) {
        const fs::path own(folder);
        for (const auto &image : {read(own / file), readSharp(own / "hicolor"), readSmall(own / "hicolor")}) {
            if (image) {
                return image;
            }
        }
    }
    for (const fs::path &data : dataFolders()) {
        if (const auto image = readSharp(data / "icons/hicolor")) {
            return image;
        }
        if (const auto image = read(data / "pixmaps" / file)) {
            return image;
        }
    }
    for (const fs::path &data : dataFolders()) {
        if (const auto image = readSmall(data / "icons/hicolor")) {
            return image;
        }
    }
    return nullptr;
}

std::shared_ptr<const morphglass::Image> applicationIcon(const std::vector<std::string> &names) {
    std::vector<std::string> lowered;
    for (const std::string &name : names) {
        lowered.push_back(lowercase(name));
        for (const std::string &candidate : {name, lowered.back()}) {
            // Only an entry may name a file, not what an application says of itself.
            if (auto image = candidate.starts_with('/') ? nullptr : themeIcon(candidate)) {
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
                if (auto image = themeIcon(known->icon)) {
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
