//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <SDL3/SDL.h>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace dewmorph {

// The keys that say each of the words of the shell, such as "Super + Space" for `search`, in the text of the
// configuration of Hyprland or niri.
std::map<std::string, std::string> findShortcuts(const std::string &configuration);

// The line that has these keys already, from 1, or 0.
// shortcut: in Hyprland only of keys that are written whole, and not of those that join a variable; ask it
// for its binds when somebody misses it. There both would do what they do.
size_t lineWithKeys(const std::string &configuration, const std::string &keys);

// The same text with other keys for a word, or without its line when they are empty. Nothing when it does not
// have the word.
std::optional<std::string>
withShortcut(const std::string &configuration, const std::string &word, const std::string &keys);

// The same text with a line more, beside those of the shell if there are any.
std::string withNewShortcut(
    const std::string &configuration, const std::string &word, const std::string &keys, bool isNiri
);

// As they are written above. Empty when they cannot be a shortcut: alone, a letter has to be written.
std::string shortcutKeys(SDL_Keycode key, SDL_Keymod modifiers);

// Those of the compositor that this runs in: the first one, and then what it names.
std::vector<std::filesystem::path> configurationFiles();

std::map<std::string, std::string> userShortcuts();

// Whether that is niri, or else Hyprland.
bool isNiri();

std::string readConfiguration(const std::filesystem::path &file);

// A copy of it is left beside it the first time.
bool writeConfiguration(const std::filesystem::path &file, const std::string &text);

// What niri says of all of its configuration.
bool isAccepted(const std::filesystem::path &configuration);

// Writes a file of the settings' own beside the configuration of niri, which names it last for it to have the
// last word. What was wrong, or empty: everything is then as it was.
std::string writeOwnConfiguration(const char *name, const std::string &text);

// In the file of the user that has it, of which a copy is left beside it the first time. Empty keys take it
// away. Says why it could not, or nothing. The compositor reads it again by itself.
std::string setUserShortcut(const std::string &word, const std::string &keys);

} // namespace dewmorph
