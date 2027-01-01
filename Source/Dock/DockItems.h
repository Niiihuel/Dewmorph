//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Applications/ApplicationService.h"
#include "Morphglass/Views/Dock/Dock.h"
#include "Settings/ShellSettings.h"
#include "Windows/CompositorService.h"
#include <map>

namespace dewmorph {

// What the Dock has besides the applications, which go by the files of their entries.
inline constexpr const char *dockLauncher = "launcher";
inline constexpr const char *dockDownloads = "downloads";
inline constexpr const char *dockTrash = "trash";
// Before the one that the user opened but does not keep, and before the windows and the folders.
inline constexpr const char *dockOpenSeparator = "separator.open";
inline constexpr const char *dockLastSeparator = "separator.last";
// Before the number of a window that is in it, and the identifier of a program without an entry.
inline constexpr const char *dockWindow = "window:";
inline constexpr const char *dockProgram = "program:";

// What the Dock shows, from what there is.
struct DockContent {
    // Those of the system, in the order of their names.
    std::vector<Application> applications{};
    // Those that the user keeps in it, by the files of their entries.
    std::vector<std::string> kept{};
    std::vector<OpenWindow> windows{};
    // The pictures of the windows that are in it, by their numbers, once they are there.
    std::map<std::string, std::shared_ptr<const morphglass::Image>> pictures{};
    bool isTrashFull = false;
};

// The identifier of its item, for a window: that of its application.
std::string dockItemOf(const DockContent &content, const OpenWindow &window);

// From the first to the last. `icon` gives the picture of one of them by its identifier.
std::vector<morphglass::DockItem> dockItems(
    const DockContent &content,
    const std::function<std::shared_ptr<const morphglass::Image>(const std::string &identifier)> &icon
);

// Those that the user keeps, as they are in the Dock once one was moved.
std::vector<std::string> keptIn(const std::vector<morphglass::DockItem> &items);

// Where windows of an application open from and close to, where a window of a number is, or, without any of
// both, where the next one goes.
struct DockPlace {
    std::string application{};
    std::string window{};
    // In points of the screen.
    lightmorph::Rect frame{};
};

// What to write to niri for its windows to come from the icons and go to them.
std::string
requestForDock(const std::string &screen, morphglass::DockEdge edge, const std::vector<DockPlace> &places);

// The picture of a window in a square, with the icon of its application over its corner, as in a Mac.
std::shared_ptr<const morphglass::Image> dockPicture(
    const std::shared_ptr<const morphglass::Image> &window,
    const std::shared_ptr<const morphglass::Image> &icon,
    size_t side
);

} // namespace dewmorph
