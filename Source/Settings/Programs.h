//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace dewmorph {

// What opens the files or the links of a kind.
struct DefaultProgram {
    // "Web Browser".
    std::string title;
    std::shared_ptr<const morphglass::Image> icon{};
    // The files of the entries of those that can, and their names.
    std::vector<std::string> ids{};
    std::vector<std::string> names{};
    // One of those names, or empty.
    std::string chosen{};
};

// Without the kinds that no program is for.
std::vector<DefaultProgram> defaultPrograms();

// All of its kind that it can open.
void setDefaultProgram(const std::string &title, const std::string &id);

// What opens when the session begins, by the rules of the desktop for "autostart".
struct LoginItem {
    // The file of its entry.
    std::string id;
    std::string name;
    std::shared_ptr<const morphglass::Image> icon{};
    bool isOn = true;
};

// Those of the user and those that the programs bring, but for the ones that ask not to be shown.
std::vector<LoginItem>
loginItems(const std::filesystem::path &own, const std::vector<std::filesystem::path> &system);

std::vector<LoginItem> loginItems();

// What the programs bring is not touched: the user has a file of their own over it.
bool setLoginItem(
    const std::string &id,
    bool isOn,
    const std::filesystem::path &own,
    const std::vector<std::filesystem::path> &system
);

bool setLoginItem(const std::string &id, bool isOn);

// One of the applications that are installed.
bool addLoginItem(const std::string &application);

} // namespace dewmorph
