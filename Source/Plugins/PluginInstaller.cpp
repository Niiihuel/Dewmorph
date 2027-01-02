//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Plugins/PluginInstaller.h"
#include "Files/Archives.h"
#include "Language/Language.h"
#include <algorithm>
#include <glib.h>

namespace dewmorph {
namespace {
namespace fs = std::filesystem;

std::string uriOf(const fs::path &path) {
    g_autofree char *uri = g_filename_to_uri(path.c_str(), nullptr, nullptr);
    return uri ? uri : "";
}

fs::path pathOf(const std::string &uri) {
    g_autofree char *path = g_filename_from_uri(uri.c_str(), nullptr, nullptr);
    return path ? path : "";
}

// On the same disk, for it to go to its place at once. No plugin is looked for there.
fs::path waitingIn(const fs::path &folder) {
    return folder.parent_path() / "plugin-offer";
}

} // namespace

PluginOffer openPlugin(const fs::path &archive, const fs::path &folder) {
    const fs::path waiting = waitingIn(folder);
    std::error_code error;
    fs::remove_all(waiting, error);
    fs::create_directories(waiting, error);
    const fs::path copy = waiting / archive.filename();
    if (error || !fs::copy_file(archive, copy, error)) {
        return {.problem = error.message()};
    }
    FileTask task;
    const auto outcome = extractArchive(uriOf(copy), "", task);
    if (!outcome.problem.empty()) {
        return {.problem = outcome.problem};
    }
    if (outcome.change.places.empty()) {
        return {.problem = tr("There is no plugin in it.")};
    }
    auto manifest = parsePluginManifest(pathOf(outcome.change.places.front().to) / "plugin.json");
    if (!manifest) {
        return {.problem = tr("There is no plugin in it, or it is not for this version.")};
    }
    return {.manifest = std::move(manifest)};
}

std::string installPlugin(const PluginManifest &offered, const fs::path &folder) {
    std::error_code error;
    fs::create_directories(folder, error);
    if (error) {
        return error.message();
    }
    const auto installed = discoverPlugins({folder});
    if (const auto before = std::ranges::find(installed, offered.id, &PluginManifest::id);
        before != installed.end()) {
        if (auto problem = removePlugin(*before); !problem.empty()) {
            return problem;
        }
    }
    const fs::path place = folder / offered.id;
    // A folder that is there and is no plugin may have something else of the user.
    if (fs::exists(place, error)) {
        return tr("There is something else in its place: ") + place.string();
    }
    fs::rename(offered.directory, place, error);
    if (error) {
        return error.message();
    }
    fs::remove_all(waitingIn(folder), error);
    return {};
}

bool isOfUser(const PluginManifest &plugin, const fs::path &folder) {
    return !folder.empty() && plugin.directory.parent_path() == folder;
}

std::string removePlugin(const PluginManifest &plugin) {
    return trashFiles({uriOf(plugin.directory)}).problem;
}

} // namespace dewmorph
