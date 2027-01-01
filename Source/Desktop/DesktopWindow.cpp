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
#include <iostream>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace dewmorph {
namespace {
using namespace morphglass;

// Of the Dock, besides its icons: its glass around them, and what it is from the edge and the windows from it.
constexpr double dockRoom = 32;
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
            .chooseWallpaper =
                [] {
                    constexpr std::string_view line = "wallpaper\n";
                    (void)send(STDIN_FILENO, line.data(), line.size(), MSG_NOSIGNAL);
                },
            .keep = [&](const auto &widgets) { keepDesktopWidgets(widgets, name); },
            .introduced = [] { keep(introducedName, 1); },
            .capture = [&](bool isCapturing) { layer->setCapturing(isCapturing); },
            .picture = [&] { return pictureOf(layer->window(), {.part = {0, 0, 1 << 16, 1 << 16}}); }
        },
        keptDesktopWidgets(name),
        kept(introducedName) != 0
    );
    SDLHost::Options options;
    options.window = layer->window();
    const auto host = SDLHost::create(options, [&] { return desktop; });
    if (!host) {
        return EXIT_FAILURE;
    }
    auto settings = keptShellSettings();
    desktop->setTaken(takenBy(settings));
    KeptWatch watch([&] {
        settings = keptShellSettings();
        desktop->setTaken(takenBy(settings));
    });
    AppearanceService appearance([&, shown = std::filesystem::path()](const Appearance &now) mutable {
        desktop->view()->window()->setOverrideUserInterfaceStyle(styleOf(now));
        if (std::exchange(shown, now.wallpaper) != now.wallpaper) {
            work.perform([&desktop, file = now.wallpaper] {
                performOnMainThread([&desktop, picture = file.empty() ? nullptr : loadImage(file)] {
                    desktop->setWallpaper(picture);
                });
            });
        }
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
