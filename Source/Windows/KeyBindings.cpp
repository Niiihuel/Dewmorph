//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/KeyBindings.h"
#include <cstdlib>
#include <fstream>
#include <regex>

namespace dewmorph {
namespace {

// What it does, in words: "focus-column-left;" is "Focus column left".
std::string described(const std::string &action) {
    static const std::regex quoted(R"re("((?:[^"\\]|\\.)*)")re");
    std::string words;
    if (action.starts_with("spawn")) {
        for (std::sregex_iterator each(action.begin(), action.end(), quoted), end; each != end; ++each) {
            words += (words.empty() ? "" : " ") + (*each)[1].str();
        }
    } else {
        words = action.substr(0, action.find_last_not_of("; ") + 1);
        for (char &each : words) {
            each = each == '-' ? ' ' : each;
        }
    }
    if (!words.empty() && words[0] >= 'a' && words[0] <= 'z') {
        words[0] = static_cast<char>(words[0] - 'a' + 'A');
    }
    return words;
}

std::string spaced(const std::string &combo) {
    std::string keys;
    for (size_t start = 0; start <= combo.size();) {
        const size_t end = std::min(combo.find('+', start), combo.size());
        const std::string key = combo.substr(start, end - start);
        keys += (keys.empty() ? "" : " + ") + (key == "Mod" ? std::string("Super") : key);
        start = end + 1;
    }
    return keys;
}

void read(const std::filesystem::path &file, std::vector<KeyBinding> &found, int depth) {
    static const std::regex include(R"re(^\s*include\s.*"([^"]+)")re");
    static const std::regex bind(R"re(^\s*([A-Za-z0-9_+]+)\s[^{]*\{\s*(.*?)\s*\}\s*(//.*)?$)re");
    static const std::regex title(R"re(hotkey-overlay-title="((?:[^"\\]|\\.)*)")re");
    static const std::regex block(R"re(^\s*binds\s*\{)re");
    std::ifstream text(file);
    bool isInBinds = false;
    for (std::string line; std::getline(text, line);) {
        std::smatch part;
        if (!isInBinds) {
            if (std::regex_search(line, block)) {
                isInBinds = true;
            } else if (depth < 8 && std::regex_search(line, part, include)) {
                read(file.parent_path() / part[1].str(), found, depth + 1);
            }
        } else if (line.starts_with("}")) {
            isInBinds = false;
        } else if (std::regex_match(line, part, bind)) {
            const std::string keys = spaced(part[1].str());
            const std::string action = part[2].str();
            std::smatch given;
            found.push_back(
                {keys, std::regex_search(line, given, title) ? given[1].str() : described(action)}
            );
        }
    }
}

} // namespace

std::vector<KeyBinding> keyBindings(const std::filesystem::path &config) {
    std::vector<KeyBinding> found;
    read(config, found, 0);
    return found;
}

std::filesystem::path niriConfig() {
    if (const char *file = std::getenv("NIRI_CONFIG")) {
        return file;
    }
    const char *folder = std::getenv("XDG_CONFIG_HOME");
    const char *home = std::getenv("HOME");
    return (folder ? std::filesystem::path(folder) : std::filesystem::path(home ? home : "") / ".config") /
           "niri/config.kdl";
}

} // namespace dewmorph
