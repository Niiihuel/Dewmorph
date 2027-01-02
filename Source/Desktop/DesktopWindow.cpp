//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Desktop/DesktopWindow.h"
#include "Appearance/AppearanceService.h"
#include "Bar/BarController.h"
#include "Desktop/DesktopController.h"
#include "Files/FileChanges.h"
#include "Files/FilesWindow.h"
#include "Images/ImageFile.h"
#include "Morphglass/Application/Window.h"
#include "MorphglassSDLHost.h"
#include "Services/Kept.h"
#include "Services/ServiceLoop.h"
#include "Services/SystemBus.h"
#include "Settings/ShellSettings.h"
#include "Windows/LayerWindow.h"
#include "Windows/ScreenPicture.h"
#include "Windows/WindowFrame.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace dewmorph {
namespace {
using namespace morphglass;

// Of the Dock, besides its icons: its glass around them, and what it is from the edge and the windows from it.
constexpr double dockRoom = 32;
// Between those of the plugins, which no name has.
constexpr char folderEnd = '\x1e';
constexpr const char *introducedName = "widgets-introduced";

std::string desktopFolder() {
    const char *folder = g_get_user_special_dir(G_USER_DIRECTORY_DESKTOP);
    return folder ? folder : g_get_home_dir();
}

std::string uriOf(const std::string &path) {
    g_autofree char *uri = g_filename_to_uri(path.c_str(), nullptr, nullptr);
    return uri ? uri : "";
}

EdgeInsets takenBy(const ShellSettings &settings) {
    EdgeInsets taken{};
    taken.top = settings.hidesHeader ? 0 : BarController::height;
    if (settings.dock.isShown && !settings.dock.hides) {
        (settings.dock.edge == DockEdge::Bottom ? taken.bottom
         : settings.dock.edge == DockEdge::Left ? taken.left
                                                : taken.right) = settings.dock.size + dockRoom;
    }
    return taken;
}

} // namespace

std::string lineOfFolders(const std::vector<PluginManifest> &plugins) {
    std::string line;
    for (const PluginManifest &each : plugins) {
        line += each.directory.string() + folderEnd;
    }
    return line;
}

int showDesktop(const std::string &screen) {
    const auto layer = LayerWindow::create("dewmorph-desktop", LayerWindow::Place::Widgets, screen, 1);
    if (!layer) {
        return EXIT_FAILURE;
    }
    const std::string name =
        screen.empty() ? SDL_GetDisplayName(SDL_GetDisplayForWindow(layer->window())) : screen;
    // What reads the disk.
    ServiceLoop work;
    work.start([] { return true; }, [] {});
    const auto desktop = std::make_shared<DesktopController>(
        DesktopActions{
            .makeFolder =
                [&] {
                    work.perform([] {
                        const auto made = makeFolder(uriOf(desktopFolder()));
                        if (!made.problem.empty()) {
                            std::fprintf(stderr, "Dewmorph: %s\n", made.problem.c_str());
                            return;
                        }
                        // The desktop does not show it.
                        showInFolder(desktopFolder());
                    });
                },
            .showInfo = [] { openBeside("dewmorph-files", infoWord, uriOf(desktopFolder()).c_str()); },
            .openFolder = [] { showInFolder(desktopFolder()); },
            .ask =
                [](const std::string &word) {
                    const std::string line = word + "\n";
                    (void)send(STDIN_FILENO, line.data(), line.size(), MSG_NOSIGNAL);
                },
            .keep = [&](const auto &widgets) { keepDesktopWidgets(widgets, name); },
            .introduced = [] { keep(introducedName, 1); },
            .capture = [&](bool isCapturing) { layer->setCapturing(isCapturing); },
            .picture = [&] { return pictureOf(layer->window(), {.part = {0, 0, 1 << 16, 1 << 16}}); },
            .behind =
                [&](lightmorph::Rect part) {
                    return pictureBehind(
                        layer->window(),
                        {static_cast<int>(part.origin.x),
                         static_cast<int>(part.origin.y),
                         static_cast<int>(part.size.width),
                         static_cast<int>(part.size.height)}
                    );
                }
        },
        keptDesktopWidgets(name),
        kept(introducedName) != 0
    );
    SDLHost::Options options;
    options.window = layer->window();
    options.pipelines = SDLHost::Pipelines::FirstFrame;
    const auto host = SDLHost::create(options, [&] { return desktop; });
    if (!host) {
        return EXIT_FAILURE;
    }
    auto settings = keptShellSettings();
    desktop->setTaken(takenBy(settings));
    KeptWatch watch([&] {
        settings = keptShellSettings();
        desktop->setTaken(takenBy(settings));
        desktop->setGlassWidgets(settings.hasGlassWidgets);
    });
    desktop->setGlassWidgets(settings.hasGlassWidgets);
    AppearanceService appearance([&, shown = std::filesystem::path()](const Appearance &now) mutable {
        desktop->view()->window()->setOverrideUserInterfaceStyle(styleOf(now));
        if (std::exchange(shown, now.wallpaper) == now.wallpaper) {
            return;
        }
        if (now.wallpaper.empty()) {
            desktop->setWallpaperLoader({});
            return;
        }
        desktop->setWallpaperLoader([&work, file = now.wallpaper](DesktopController::WallpaperLoaded loaded) {
            work.perform([file, loaded = std::move(loaded)] {
                performOnMainThread([loaded, picture = loadImage(file), moves = !videoOf(file).empty()] {
                    loaded(picture, moves);
                });
            });
        });
    });
    SystemBus session({&appearance, &watch}, G_BUS_TYPE_SESSION);
    std::thread([desktop, host] {
        for (std::string line; std::getline(std::cin, line);) {
            const auto end = line.find(' ');
            const auto word = line.substr(0, end);
            const auto rest = end == std::string::npos ? std::string() : line.substr(end + 1);
            if (word == "charges") {
                performOnMainThread([desktop, charges = chargesOf(rest)] { desktop->setCharges(charges); });
            } else if (word == "covered") {
                performOnMainThread([desktop, isCovered = rest == "1"] { desktop->setCovered(isCovered); });
            } else if (word == "plugins") {
                std::vector<PluginManifest> plugins;
                std::istringstream folders(rest);
                for (std::string folder; std::getline(folders, folder, folderEnd);) {
                    if (auto manifest = parsePluginManifest(std::filesystem::path(folder) / "plugin.json")) {
                        plugins.push_back(std::move(*manifest));
                    }
                }
                performOnMainThread([desktop, plugins = std::move(plugins)] { desktop->setPlugins(plugins); });
            } else if (word.starts_with("plugin:")) {
                performOnMainThread([desktop, word, rest] { desktop->setPluginContent(word, rest); });
            }
        }
        performOnMainThread([host] { host->close(); });
    }).detach();
    host->run();
    // Without waiting for the thread, which may be reading.
    std::fflush(stderr);
    std::_Exit(EXIT_SUCCESS);
}

} // namespace dewmorph
