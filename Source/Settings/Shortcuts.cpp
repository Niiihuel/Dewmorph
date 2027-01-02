//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/Shortcuts.h"
#include "Language/Language.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <glib.h>
#include <glib/gstdio.h>
#include <regex>
#include <sstream>
#include <xkbcommon/xkbcommon.h>

namespace dewmorph {
namespace {
namespace fs = std::filesystem;

constexpr std::array<const char *, 4> modifierNames{"Super", "Ctrl", "Alt", "Shift"};

// The keys and the word.
const std::regex &lineOfNiri() {
    static const std::regex line(
        R"re(^\s*([^\s/"{]+)[^{]*\{[^}]*"io\.github\.niiihuel\.Dewmorph"\s+"([a-z-]+)")re"
    );
    return line;
}

const std::regex &lineOfHyprland() {
    static const std::regex line(R"re(^\s*hl\.bind\(\s*"([^"]+)".*"dewmorph:([a-z-]+)")re");
    return line;
}

// "SUPER + space" and "Mod+Space" are both "Super + Space", and the order of the first ones is no matter.
std::string shownKeys(const std::string &keys) {
    std::array<bool, modifierNames.size()> modifiers{};
    std::string rest;
    std::istringstream parts(keys);
    for (std::string part; std::getline(parts, part, '+');) {
        g_autofree char *key = g_ascii_strdown(g_strstrip(part.data()), -1);
        std::string name = key;
        if (name.empty()) {
            continue;
        }
        if (name == "mod" || name == "super_l" || name == "win" || name == "mod4") {
            name = "super";
        } else if (name == "control") {
            name = "ctrl";
        }
        name[0] = g_ascii_toupper(name[0]);
        const auto modifier = std::ranges::find(modifierNames, name);
        if (modifier != modifierNames.end()) {
            modifiers[modifier - modifierNames.begin()] = true;
        } else {
            rest += (rest.empty() ? "" : " + ") + name;
        }
    }
    std::string shown;
    for (size_t index = 0; index < modifiers.size(); ++index) {
        if (modifiers[index]) {
            shown += std::string(shown.empty() ? "" : " + ") + modifierNames[index];
        }
    }
    return shown + (shown.empty() || rest.empty() ? "" : " + ") + rest;
}

// As each of them writes it.
// shortcut: niri has another key for Mod if it is told to; look for `mod-key` when somebody does.
std::string writtenKeys(const std::string &keys, bool isNiri) {
    std::string written = keys;
    if (isNiri) {
        std::erase(written, ' ');
        return written.starts_with("Super+") ? "Mod" + written.substr(5) : written;
    }
    g_autofree char *upper = g_ascii_strup(written.c_str(), -1);
    return upper;
}

std::vector<std::string> linesOf(const std::string &text) {
    std::vector<std::string> lines;
    std::istringstream all(text);
    for (std::string line; std::getline(all, line);) {
        lines.push_back(line);
    }
    return lines;
}

std::string joined(const std::vector<std::string> &lines) {
    std::string text;
    for (const std::string &line : lines) {
        text += line + "\n";
    }
    return text;
}

} // namespace

std::string readConfiguration(const fs::path &file) {
    std::ostringstream text;
    text << std::ifstream(file).rdbuf();
    return text.str();
}

bool isNiri() {
    return g_getenv("NIRI_SOCKET") != nullptr;
}

bool writeConfiguration(const fs::path &file, const std::string &text) {
    std::error_code error;
    // It may be a link to where the user keeps them all.
    const fs::path own = fs::canonical(file, error);
    GStatBuf status{};
    if (error || g_stat(own.c_str(), &status) != 0) {
        return false;
    }
    fs::copy_file(own, own.string() + ".before-dewmorph", fs::copy_options::skip_existing, error);
    return !error && g_file_set_contents_full(
                         own.c_str(),
                         text.data(),
                         static_cast<gssize>(text.size()),
                         G_FILE_SET_CONTENTS_CONSISTENT,
                         static_cast<int>(status.st_mode & 07777),
                         nullptr
                     );
}

bool isAccepted(const fs::path &configuration) {
    std::string file = configuration.string();
    std::array<char *, 5> words{
        const_cast<char *>("niri"),
        const_cast<char *>("validate"),
        const_cast<char *>("-c"),
        file.data(),
        nullptr
    };
    int status = 0;
    const auto flags = static_cast<GSpawnFlags>(
        G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL
    );
    return g_spawn_sync(
               nullptr, words.data(), nullptr, flags, nullptr, nullptr, nullptr, nullptr, &status, nullptr
           ) &&
           g_spawn_check_wait_status(status, nullptr);
}

std::map<std::string, std::string> findShortcuts(const std::string &configuration) {
    std::map<std::string, std::string> found;
    for (const std::string &line : linesOf(configuration)) {
        std::smatch parts;
        // The first of two is the one that people look for.
        if (std::regex_search(line, parts, lineOfNiri()) ||
            std::regex_search(line, parts, lineOfHyprland())) {
            found.try_emplace(parts[2], shownKeys(parts[1]));
        }
    }
    return found;
}

size_t lineWithKeys(const std::string &configuration, const std::string &keys) {
    static const std::regex any(R"re(^\s*(?:hl\.bind\(\s*"([^"]+)"|([^\s/"{(]+)[^{]*\{))re");
    const auto lines = linesOf(configuration);
    for (size_t index = 0; index < lines.size(); ++index) {
        std::smatch parts;
        if (std::regex_search(lines[index], parts, any) &&
            shownKeys(parts[1].matched ? parts[1] : parts[2]) == keys) {
            return index + 1;
        }
    }
    return 0;
}

std::optional<std::string>
withShortcut(const std::string &configuration, const std::string &word, const std::string &keys) {
    auto lines = linesOf(configuration);
    for (auto line = lines.begin(); line != lines.end(); ++line) {
        std::smatch parts;
        const bool isOfNiri = std::regex_search(*line, parts, lineOfNiri());
        if ((!isOfNiri && !std::regex_search(*line, parts, lineOfHyprland())) || parts[2] != word) {
            continue;
        }
        if (keys.empty()) {
            lines.erase(line);
            return joined(lines);
        }
        const auto start = static_cast<size_t>(parts.position(1));
        const auto end = start + static_cast<size_t>(parts.length(1));
        std::string written = writtenKeys(keys, isOfNiri);
        size_t rest = end;
        if (isOfNiri) {
            // What comes after them stays in its column if there is room.
            rest = line->find_first_not_of(' ', end);
            written.resize(std::max(rest - start, written.size() + 1), ' ');
        }
        line->replace(start, rest - start, written);
        return joined(lines);
    }
    return std::nullopt;
}

std::string withNewShortcut(
    const std::string &configuration, const std::string &word, const std::string &keys, bool isNiri
) {
    auto lines = linesOf(configuration);
    const std::string written = writtenKeys(keys, isNiri);
    const std::string line =
        isNiri ? "    " + written + R"( { spawn "gapplication" "action" "io.github.niiihuel.Dewmorph" ")" +
                     word + "\"; }"
               : "hl.bind(\"" + written + R"(", hl.dsp.event("dewmorph:)" + word + "\"))";
    const std::regex &own = isNiri ? lineOfNiri() : lineOfHyprland();
    const auto last = std::find_if(lines.rbegin(), lines.rend(), [&](const std::string &each) {
        return std::regex_search(each, own);
    });
    if (last != lines.rend()) {
        lines.insert(last.base(), line);
        return joined(lines);
    }
    static const std::regex binds(R"(^\s*binds\s*\{\s*(//.*)?$)");
    const auto block = std::ranges::find_if(lines, [&](const std::string &each) {
        return isNiri && std::regex_search(each, binds);
    });
    if (block != lines.end()) {
        lines.insert(block + 1, line);
    } else if (isNiri) {
        lines.insert(lines.end(), {"binds {", line, "}"});
    } else {
        lines.push_back(line);
    }
    return joined(lines);
}

std::string shortcutKeys(SDL_Keycode key, SDL_Keymod modifiers) {
    static const std::map<SDL_Keycode, const char *> names{
        {SDLK_RETURN, "Return"},
        {SDLK_ESCAPE, "Escape"},
        {SDLK_BACKSPACE, "BackSpace"},
        {SDLK_TAB, "Tab"},
        {SDLK_DELETE, "Delete"},
        {SDLK_INSERT, "Insert"},
        {SDLK_HOME, "Home"},
        {SDLK_END, "End"},
        {SDLK_PAGEUP, "Page_Up"},
        {SDLK_PAGEDOWN, "Page_Down"},
        {SDLK_LEFT, "Left"},
        {SDLK_RIGHT, "Right"},
        {SDLK_UP, "Up"},
        {SDLK_DOWN, "Down"}
    };
    // Those that write nothing can be alone.
    static const std::map<SDL_Keycode, const char *> alone{
        {SDLK_PRINTSCREEN, "Print"},
        {SDLK_PAUSE, "Pause"},
        {SDLK_SCROLLLOCK, "Scroll_Lock"},
        {SDLK_MENU, "Menu"},
        {SDLK_MEDIA_PLAY_PAUSE, "XF86AudioPlay"},
        {SDLK_MEDIA_STOP, "XF86AudioStop"},
        {SDLK_MEDIA_NEXT_TRACK, "XF86AudioNext"},
        {SDLK_MEDIA_PREVIOUS_TRACK, "XF86AudioPrev"},
        {SDLK_AC_SEARCH, "XF86Search"}
    };
    std::string name;
    bool canBeAlone = true;
    if (key >= SDLK_F1 && key <= SDLK_F12) {
        name = "F" + std::to_string(key - SDLK_F1 + 1);
    } else if (key >= SDLK_F13 && key <= SDLK_F24) {
        name = "F" + std::to_string(key - SDLK_F13 + 13);
    } else if (const auto other = alone.find(key); other != alone.end()) {
        name = other->second;
    } else {
        canBeAlone = false;
        std::array<char, 64> written{};
        if (const auto known = names.find(key); known != names.end()) {
            name = known->second;
        } else if (
            key >= SDLK_SPACE && (key & (SDLK_SCANCODE_MASK | SDLK_EXTENDED_MASK)) == 0 &&
            xkb_keysym_get_name(xkb_utf32_to_keysym(key), written.data(), written.size()) > 0
        ) {
            name = written.data();
        }
    }
    if (name.empty() || (!canBeAlone && (modifiers & (SDL_KMOD_GUI | SDL_KMOD_CTRL | SDL_KMOD_ALT)) == 0)) {
        return "";
    }
    constexpr std::array<SDL_Keymod, modifierNames.size()> masks{
        SDL_KMOD_GUI, SDL_KMOD_CTRL, SDL_KMOD_ALT, SDL_KMOD_SHIFT
    };
    std::string keys;
    for (size_t index = 0; index < masks.size(); ++index) {
        if (modifiers & masks[index]) {
            keys += std::string(modifierNames[index]) + "+";
        }
    }
    return shownKeys(keys + name);
}

std::vector<fs::path> configurationFiles() {
    static const std::regex named(
        R"re(^\s*(?:include\s+(?:optional=\S+\s+)?"([^"]+)"|(?:local\s.*=\s*)?require\s*\(?\s*["']([^"']+)["']))re"
    );
    const char *own = g_getenv("NIRI_CONFIG");
    const fs::path folder = g_get_user_config_dir();
    std::vector<fs::path> files{
        !isNiri() ? folder / "hypr" / "hyprland.lua"
        : own     ? fs::path(own)
                  : folder / "niri" / "config.kdl"
    };
    for (size_t index = 0; index < files.size(); ++index) {
        const fs::path beside = files[index].parent_path();
        for (const std::string &line : linesOf(readConfiguration(files[index]))) {
            std::smatch parts;
            if (!std::regex_search(line, parts, named)) {
                continue;
            }
            std::string name = parts[1].matched ? parts[1] : parts[2];
            if (parts[2].matched) {
                std::ranges::replace(name, '.', '/');
                name += ".lua";
            }
            const fs::path file = (beside / name).lexically_normal();
            if (fs::is_regular_file(file) && std::ranges::find(files, file) == files.end()) {
                files.push_back(file);
            }
        }
    }
    return files;
}

std::map<std::string, std::string> userShortcuts() {
    std::map<std::string, std::string> all;
    for (const fs::path &file : configurationFiles()) {
        all.merge(findShortcuts(readConfiguration(file)));
    }
    return all;
}

std::string setUserShortcut(const std::string &word, const std::string &keys) {
    const auto files = configurationFiles();
    if (!fs::is_regular_file(files.front())) {
        return tr("There is no configuration of niri or Hyprland to write it in");
    }
    std::optional<fs::path> beside;
    std::optional<std::pair<fs::path, std::string>> changed;
    std::string before;
    for (const fs::path &file : files) {
        const std::string text = readConfiguration(file);
        const auto words = findShortcuts(text);
        if (const auto known = words.find(word); known != words.end() && known->second == keys) {
            return "";
        }
        if (const size_t line = keys.empty() ? 0 : lineWithKeys(text, keys)) {
            return keys + tr(" is in use already: line ") + std::to_string(line) + tr(" of ") +
                   file.filename().string();
        }
        if (!beside && !words.empty()) {
            beside = file;
        }
        if (!changed) {
            if (const auto now = withShortcut(text, word, keys)) {
                changed = {file, *now};
                before = text;
            }
        }
    }
    if (!changed) {
        if (keys.empty()) {
            return "";
        }
        const fs::path file = beside.value_or(files.front());
        before = readConfiguration(file);
        changed = {file, withNewShortcut(before, word, keys, isNiri())};
    }
    if (!writeConfiguration(changed->first, changed->second)) {
        return changed->first.filename().string() + tr(" cannot be written");
    }
    if (isNiri() && !isAccepted(files.front())) {
        writeConfiguration(changed->first, before);
        return tr("niri does not accept it, and nothing was changed");
    }
    return "";
}

std::string writeOwnConfiguration(const char *name, const std::string &wanted) {
    const fs::path configuration = configurationFiles().front();
    if (!isNiri() || !fs::is_regular_file(configuration)) {
        return tr("There is no configuration of niri to write it in");
    }
    const fs::path own = configuration.parent_path() / name;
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
    if (!writeOwn(wanted)) {
        return std::string(name) + tr(" cannot be written");
    }
    const auto files = configurationFiles();
    const std::string text = readConfiguration(configuration);
    const bool isIncluded = std::ranges::find(files, own) != files.end();
    if (!isIncluded &&
        !writeConfiguration(
            configuration,
            text + (text.empty() || text.ends_with("\n") ? "" : "\n") + "include \"./" + name + "\"\n"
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
