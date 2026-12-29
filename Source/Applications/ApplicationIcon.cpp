//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Applications/ApplicationIcon.h"
#include "Appearance/AppearanceService.h"
#include "Images/ImageFile.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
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

// Where the themes of icons are.
std::vector<fs::path> iconFolders() {
    std::vector<fs::path> folders{fs::path(g_get_home_dir()) / ".icons"};
    for (const fs::path &data : dataFolders()) {
        folders.push_back(data / "icons");
    }
    return folders;
}

// The theme where every application puts its own icon.
constexpr const char *commonTheme = "hicolor";

struct Theme {
    // Those that there are, from the best size for what is shown here to the worst.
    std::vector<fs::path> folders;
    // The themes that it builds on.
    std::vector<std::string> parents;
};

// As the icon theme specification says, but that one too large goes before one too small. `places` are where
// the theme may have its folders.
Theme readTheme(const std::string &name, const std::vector<fs::path> &places, int wantedSize) {
    Theme theme;
    g_autoptr(GKeyFile) index = g_key_file_new();
    g_key_file_set_list_separator(index, ',');
    const bool isThere = std::ranges::any_of(iconFolders(), [&](const fs::path &place) {
        return g_key_file_load_from_file(
            index, (place / name / "index.theme").c_str(), G_KEY_FILE_NONE, nullptr
        );
    });
    if (!isThere) {
        return theme;
    }
    const auto list = [&](const char *key) {
        g_auto(GStrv) values = g_key_file_get_string_list(index, "Icon Theme", key, nullptr, nullptr);
        std::vector<std::string> list;
        for (char **value = values; value && *value; ++value) {
            list.emplace_back(g_strstrip(*value));
        }
        return list;
    };
    theme.parents = list("Inherits");
    std::vector<std::string> directories = list("Directories");
    std::ranges::copy(list("ScaledDirectories"), std::back_inserter(directories));

    struct Ranked {
        // Whether its icons are smaller than wanted, and how far they are.
        std::pair<bool, int> rank;
        std::string directory;
    };

    std::vector<Ranked> ranked;
    for (const std::string &directory : directories) {
        const auto number = [&](const char *key, int otherwise) {
            const int value = g_key_file_get_integer(index, directory.c_str(), key, nullptr);
            return value > 0 ? value : otherwise;
        };
        g_autofree char *type = g_key_file_get_string(index, directory.c_str(), "Type", nullptr);
        const int size = number("Size", 0);
        int least = size;
        int most = size;
        if (g_strcmp0(type, "Scalable") == 0) {
            least = number("MinSize", size);
            most = number("MaxSize", size);
        } else if (g_strcmp0(type, "Fixed") != 0) {
            least -= number("Threshold", 2);
            most += number("Threshold", 2);
        }
        const int scale = number("Scale", 1);
        const bool isSmall = most * scale < wantedSize;
        const int distance = isSmall ? wantedSize - most * scale : std::max(least * scale - wantedSize, 0);
        ranked.push_back({{isSmall, distance}, directory});
    }
    std::ranges::stable_sort(ranked, {}, &Ranked::rank);
    std::error_code error;
    for (const Ranked &each : ranked) {
        for (const fs::path &place : places) {
            const fs::path folder = place / name / each.directory;
            if (fs::is_directory(folder, error)) {
                theme.folders.push_back(folder);
            }
        }
    }
    return theme;
}

// Read once, and again after something is installed there, which by the specification touches its folder.
// From any thread.
std::shared_ptr<const Theme> knownTheme(const std::string &name, int size) {
    struct Known {
        std::vector<fs::file_time_type> times;
        std::shared_ptr<const Theme> theme;
    };

    static std::mutex mutex;
    static std::map<std::pair<std::string, int>, Known> all;
    const auto places = iconFolders();
    std::vector<fs::file_time_type> times;
    std::error_code error;
    for (const fs::path &place : places) {
        times.push_back(fs::last_write_time(place / name, error));
    }
    const std::lock_guard lock(mutex);
    Known &known = all[{name, size}];
    if (!known.theme || known.times != times) {
        known = {std::move(times), std::make_shared<const Theme>(readTheme(name, places, size))};
    }
    return known.theme;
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

std::shared_ptr<const morphglass::Image>
themeIcon(const std::string &name, const std::string &folder, int size) {
    const auto load = [size](const fs::path &path) {
        return loadImage(path, std::max(size, usualVectorSide));
    };
    if (name.starts_with('/')) {
        return load(name);
    }
    // An application names itself, and it must not name a file elsewhere.
    if (name.empty() || name.find('/') != std::string::npos) {
        return nullptr;
    }
    const auto readIn = [&](const std::vector<fs::path> &places) {
        for (const fs::path &place : places) {
            for (const char *ending : {".png", ".svg"}) {
                if (auto image = load(place / (name + ending))) {
                    return image;
                }
            }
        }
        return std::shared_ptr<const morphglass::Image>();
    };
    if (!folder.empty()) {
        if (const auto image = readIn({folder})) {
            return image;
        }
        if (const auto image = readIn(readTheme(commonTheme, {folder}, size).folders)) {
            return image;
        }
    }
    // The one that the user chose, and what it builds on. The one of every application is always the last.
    std::vector<std::string> waiting{iconThemeName()};
    std::vector<std::string> seen{commonTheme, ""};
    while (!waiting.empty()) {
        const std::string next = std::move(waiting.back());
        waiting.pop_back();
        if (std::ranges::find(seen, next) != seen.end()) {
            continue;
        }
        const auto theme = knownTheme(next, size);
        if (const auto image = readIn(theme->folders)) {
            return image;
        }
        seen.push_back(next);
        waiting.insert(waiting.end(), theme->parents.rbegin(), theme->parents.rend());
    }
    if (const auto image = readIn(knownTheme(commonTheme, size)->folders)) {
        return image;
    }
    std::vector<fs::path> others = iconFolders();
    for (const fs::path &data : dataFolders()) {
        others.push_back(data / "pixmaps");
    }
    return readIn(others);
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

std::optional<std::string> installedName(const std::string &identifier) {
    // Some entries leave their keys empty, and would be taken for it.
    if (identifier.empty()) {
        return {};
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
    return {};
}

std::string applicationName(const std::string &identifier) {
    return installedName(identifier).value_or(identifier.substr(identifier.rfind('.') + 1));
}

} // namespace dewmorph
