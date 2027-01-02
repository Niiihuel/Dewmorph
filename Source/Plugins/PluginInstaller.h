//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Plugins/PluginTypes.h"

namespace dewmorph {

// Those that the user brings, in a folder of their own. All of it waits for the disk, so none of it is for
// the main thread.

// What is in an archive, before it is installed.
struct PluginOffer {
    std::optional<PluginManifest> manifest{};
    std::string problem{};

    bool operator==(const PluginOffer &) const = default;
};

// It is left beside the folder of the plugins, in place of the one that was offered before.
PluginOffer openPlugin(const std::filesystem::path &archive, const std::filesystem::path &folder = userPluginFolder());

// Puts there what was offered. The one of the user with the same id goes to the trash. Tells what went wrong.
std::string
installPlugin(const PluginManifest &offered, const std::filesystem::path &folder = userPluginFolder());

// Whether the user installed it, and can remove it.
bool isOfUser(const PluginManifest &plugin, const std::filesystem::path &folder = userPluginFolder());

// To the trash.
std::string removePlugin(const PluginManifest &plugin);

} // namespace dewmorph
