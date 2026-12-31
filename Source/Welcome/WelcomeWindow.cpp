//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Welcome/WelcomeWindow.h"
#include "Appearance/Accent.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "MorphglassSDLHost.h"
#include "Services/DBus.h"
#include "Settings/ShellSettings.h"
#include "Settings/Shortcuts.h"
#include "Welcome/WelcomeAssistant.h"
#include "Windows/LayerWindow.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <glib.h>

namespace dewmorph {

int showWelcome() {
    if (!isOnlyWindow("welcome")) {
        return EXIT_SUCCESS;
    }
    const auto window = LayerWindow::create("dewmorph-welcome", LayerWindow::Place::Screen, "", 1);
    if (!window) {
        return EXIT_FAILURE;
    }
    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<WelcomeAssistant> assistant;
    const auto change = [&](const auto &edit) { assistant->change(edit); };
    // What takes a while to read or to write.
    ServiceLoop files;
    std::filesystem::path shown;
    const auto showPicture = [&](const std::filesystem::path &file) {
        if (std::exchange(shown, file) == file) {
            return;
        }
        files.perform([&, file] {
            performOnMainThread([&, file, picture = loadImage(file)] {
                if (file == shown && picture) {
                    change([&](WelcomeState &state) { state.picture = picture; });
                }
            });
        });
    };
    AppearanceService appearance([&](const Appearance &now) {
        setAccent(now.accent);
        assistant->view()->setTintColor(accentColor());
        assistant->view()->window()->setOverrideUserInterfaceStyle(styleOf(now));
        change([&](WelcomeState &state) { state.appearance = now; });
        showPicture(now.wallpaper);
    });
    std::unique_ptr<PackageService> packages;
    const auto keepSettings = [](const std::function<void(ShellSettings &)> &edit) {
        const ShellSettings before = keptShellSettings();
        ShellSettings now = before;
        edit(now);
        keep(now, before);
    };
    WelcomeActions actions{
        .setLanguage =
            [&](const std::string &code) {
                keepSettings([&](ShellSettings &now) { now.language = code; });
                speak(code);
            },
        .setLayout =
            [&](const KeyboardLayout &layout) {
                Keyboard keyboard = *assistant->state().keyboard;
                // It takes the place of the first one, or changes it with that if it was there.
                auto &layouts = keyboard.layouts;
                if (const auto there = std::ranges::find(layouts, layout); there != layouts.end()) {
                    std::iter_swap(layouts.begin(), there);
                } else if (layouts.empty()) {
                    layouts.push_back(layout);
                } else {
                    layouts.front() = layout;
                }
                files.perform([&, keyboard] {
                    performOnMainThread([&, problem = setUserKeyboard(keyboard), now = userKeyboard()] {
                        change([&](WelcomeState &state) {
                            state.keyboard = now;
                            state.keyboardProblem = problem;
                        });
                    });
                });
            },
        .changeAppearance =
            [&](const auto &edit) {
                Appearance wanted = assistant->state().appearance;
                edit(wanted);
                appearance.set(wanted);
            },
        .setAutomatic =
            [&](bool isAutomatic) {
                keepSettings([&](ShellSettings &now) { now.isAutomatic = isAutomatic; });
                change([&](WelcomeState &state) { state.isAutomatic = isAutomatic; });
            },
        .setScale =
            [&](double scale) {
                const auto screen = assistant->state().screen;
                if (!screen || screen->scale == scale) {
                    return;
                }
                change([&](WelcomeState &state) { state.screen->scale = scale; });
                files.perform([&, screen = *screen, scale] {
                    performOnMainThread([&, screen, problem = setUserScale(screen, scale)] {
                        change([&](WelcomeState &state) {
                            state.screenProblem = problem;
                            if (!problem.empty()) {
                                state.screen = screen;
                            }
                        });
                    });
                });
            },
        .measure = [&](const auto &names) { packages->ask(names); },
        .finish =
            [&](const auto &names) {
                keepSettings([&](ShellSettings &now) {
                    now.isWelcomed = true;
                    // The shell installs them, and tells how it goes.
                    now.wantedPackages.clear();
                    for (const std::string &name : names) {
                        now.wantedPackages += (now.wantedPackages.empty() ? "" : ":") + name;
                    }
                });
                host->close();
            }
    };
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] {
        assistant = WelcomeAssistant::create(std::move(actions));
        assistant->change([&](WelcomeState &state) {
            state.language = userLanguage();
            // It is behind the first thing that is seen.
            shown = chosenWallpaper();
            if (std::error_code error; !std::filesystem::is_regular_file(shown, error)) {
                // The desktop has it too by the time that it is seen.
                shown = usualWallpaper();
                chooseWallpaper(shown);
            }
            state.picture = loadImage(shown);
            state.isAutomatic = keptShellSettings().isAutomatic;
        });
        return assistant;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    packages = std::make_unique<PackageService>([&](const PackagesState &now) {
        change([&](WelcomeState &state) {
            state.suggested = now.suggested;
            state.change = now.change;
        });
    });
    packages->suggest(suggestedApplications());
    const auto session =
        std::make_unique<SystemBus>(std::vector<SystemService *>{&appearance}, G_BUS_TYPE_SESSION);
    files.start([] { return true; }, [] {});
    files.perform([&] {
        performOnMainThread([&,
                             screen = userScreen(),
                             shortcuts = userShortcuts(),
                             keyboard = userKeyboard(),
                             names = layoutNames()] {
            change([&](WelcomeState &state) {
                state.keyboard = keyboard;
                state.layoutNames = names;
                state.screen = screen;
                state.shortcuts = shortcuts;
            });
        });
        auto all = allWallpapers();
        loadSmall(all, std::filesystem::path(g_get_user_cache_dir()) / "dewmorph" / "wallpapers");
        // Who enters for the first time has none, and who comes back has more of them in the settings.
        std::erase_if(all, [folder = ownWallpaperFolder()](const Wallpaper &each) {
            return each.file.parent_path() != folder;
        });
        performOnMainThread([&, all] { change([&](WelcomeState &state) { state.wallpapers = all; }); });
    });
    // Who opened it waits for this, for the desktop not to be seen before.
    performOnMainThread([] {
        performOnMainThread([] {
            std::puts("shown");
            std::fflush(stdout);
        });
    });
    host->run();
    files.stop();
    packages.reset();
    return EXIT_SUCCESS;
}

} // namespace dewmorph
