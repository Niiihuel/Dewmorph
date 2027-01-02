//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityWindow.h"
#include "Activity/ActivityController.h"
#include "Appearance/Accent.h"
#include "Appearance/AppearanceService.h"
#include "Applications/ApplicationIcon.h"
#include "Files/FilesParts.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Window.h"
#include "MorphglassSDLHost.h"
#include "Services/SystemBus.h"
#include "Windows/BareWindow.h"
#include "Windows/CompositorService.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>

namespace dewmorph {
namespace {

constexpr unsigned interval = 2000;
// There is nothing to compare the first one with.
constexpr unsigned firstInterval = 400;

double secondsNow() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Those that others of it did not start, which end the rest themselves.
std::vector<ProcessUse> firstOnes(const std::vector<ProcessUse> &processes) {
    std::vector<ProcessUse> first;
    std::ranges::copy_if(processes, std::back_inserter(first), [&](const ProcessUse &process) {
        return std::ranges::find(processes, process.parent, &ProcessUse::id) == processes.end();
    });
    return first;
}

} // namespace

int showActivity() {
    if (!isOnlyWindow("activity")) {
        return EXIT_SUCCESS;
    }
    SDL_SetHint(SDL_HINT_APP_ID, activityIdentifier);
    const auto window = BareWindow::create(tr("Activity"), 1, true, true);
    if (!window) {
        return EXIT_FAILURE;
    }
    const auto [width, height] = ActivityController::usualSize;
    SDL_SetWindowSize(window->window(), static_cast<int>(width), static_cast<int>(height));

    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<morphglass::NavigationController> root;
    std::shared_ptr<ActivityController> activity;
    std::optional<WindowFrame> frame;
    AppearanceService appearance([&](const Appearance &now) {
        setAccent(now.accent);
        root->view()->setTintColor(accentColor());
        root->view()->window()->setOverrideUserInterfaceStyle(styleOf(now));
    });
    CompositorService compositor([](const auto &, const auto &) {}, [](const auto &...) {});
    // The icons, and what ends the programs.
    ServiceLoop files;
    ActivityActions actions{
        .quit =
            [&](const ActivityRow &row, bool isForced) {
                if (!isForced && !row.isProgram && row.hasWindows) {
                    compositor.quit(row.application);
                    return;
                }
                files.perform([&activity, row, isForced] {
                    std::string problem;
                    for (const ProcessUse &process : isForced ? row.processes : firstOnes(row.processes)) {
                        const std::string each = endProcess(process.id, process.start, isForced);
                        problem = problem.empty() ? each : problem;
                    }
                    if (!problem.empty()) {
                        performOnMainThread([&activity, title = row.title, problem] {
                            activity->tell("“" + title + tr("” does not end"), problem);
                        });
                    }
                });
            },
        .findLook =
            [&](const std::string &application) {
                files.perform([&activity, application] {
                    performOnMainThread([&activity,
                                         application,
                                         name = applicationName(application),
                                         icon = applicationIcon({application})] {
                        activity->setLook(application, name, icon);
                    });
                });
            },
        .describe =
            [&](int id, const auto &done) {
                files.perform([done, id] {
                    performOnMainThread([done, facts = describeProcess(id, std::time(nullptr))] {
                        done(facts);
                    });
                });
            },
        .close = [&] { host->close(); },
        .point = showPointer
    };
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] {
        activity = std::make_shared<ActivityController>(std::move(actions));
        root = ActivityController::create(activity);
        frame.emplace(
            window->window(),
            ActivityController::leastSize,
            *root->view(),
            MenuController::formBackground(),
            [&root](auto point) { return isGripOfBar(*root, point); }
        );
        frame->addButtons(*root->view());
        return root;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    const auto session =
        std::make_unique<SystemBus>(std::vector<SystemService *>{&appearance}, G_BUS_TYPE_SESSION);
    files.start([] { return true; }, [] {});
    ActivityReader reader;
    ServiceLoop reading;
    const std::function<void()> read = [&] {
        auto use = std::make_shared<ComputerUse>(reader.read(secondsNow()));
        performOnMainThread([&, use] {
            compositor.findApplications([&activity, use](const auto &windows) {
                activity->show(std::move(*use), windows);
            });
        });
        reading.perform(read, interval);
    };
    reading.start([] { return true; }, [] {});
    reading.perform([&] {
        reader.read(secondsNow());
        reading.perform(read, firstInterval);
    });
    host->run();
    reading.stop();
    files.stop();
    return EXIT_SUCCESS;
}

} // namespace dewmorph
