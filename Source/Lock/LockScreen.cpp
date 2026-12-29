//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Lock/LockScreen.h"
#include "Appearance/AppearanceService.h"
#include "Battery/BatteryService.h"
#include "Display/IdleWatch.h"
#include "Images/ImageFile.h"
#include "Lock/LockView.h"
#include "Lock/Password.h"
#include "Lock/SignIn.h"
#include "MorphglassSDLHost.h"
#include "Network/NetworkService.h"
#include "Services/SystemBus.h"
#include "Windows/CompositorService.h"
#include "Windows/LockWindow.h"
#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <pwd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <wayland-client.h>

namespace dewmorph {
namespace {

// Nobody looks at a locked screen for long, and what does not move on it wears an OLED out.
constexpr std::chrono::seconds lightTime{30};

using Check = std::function<PasswordAnswer(const std::string &password)>;

LockView::Look lookOf(const passwd *user, const std::filesystem::path &picture) {
    LockView::Look look{.wallpaper = loadImage(picture), .face = nullptr};
    if (user) {
        const std::string all = user->pw_gecos ? user->pw_gecos : "";
        // The name is followed by a telephone and others.
        look.name = all.substr(0, all.find(','));
        if (look.name.empty()) {
            look.name = user->pw_name;
        }
        look.face = loadImage(std::filesystem::path("/var/lib/AccountsService/icons") / user->pw_name);
        if (!look.face) {
            look.face = loadImage(std::filesystem::path(user->pw_dir) / ".face");
        }
    }
    return look;
}

void tell(const char *what) {
    std::puts(what);
    std::fflush(stdout);
}

// `isNeeded` is true from when the session may be locked until it is not.
int showLock(std::atomic<bool> &isNeeded, const LockView::Look &look, const Check &check) {
    std::shared_ptr<morphglass::SDLHost> host;
    const auto window = LockWindow::create([&host, &isNeeded](LockWindow::State state) {
        using State = LockWindow::State;
        isNeeded = state != State::Unlocked;
        if (state == State::Locked || state == State::Unlocked) {
            tell(state == State::Locked ? lockerLocked : lockerUnlocked);
        }
        if (host && (state == State::Unlocked || state == State::Lost)) {
            host->close();
        }
    });
    if (!window) {
        return EXIT_FAILURE;
    }
    std::shared_ptr<LockView> view;
    const auto controller = std::make_shared<morphglass::ViewController>();
    morphglass::SDLHost::Options options;
    options.window = window->window();
    options.appearanceOverride = morphglass::UserInterfaceStyle::Dark;
    host = morphglass::SDLHost::create(options, [&] {
        view = LockView::create(look, [&](const std::string &password) {
            std::thread([&, password] {
                performOnMainThread([&, answer = check(password)] {
                    if (answer.isRight) {
                        window->unlock();
                    } else {
                        view->refuse(answer.message);
                    }
                });
            }).detach();
        });
        controller->setView(view);
        return controller;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    BatteryService battery([&view](const auto &state) { view->setBattery(state); });
    NetworkService network([&view](const auto &state) { view->setNetwork(state); });
    CompositorService compositor([](const auto &) {}, [](const auto &) {});
    SystemBus system({&battery, &network});
    const IdleWatch idle(window->window(), {lightTime}, false, [&compositor](size_t passed) {
        compositor.setScreensOn(passed == 0);
    });
    host->run();
    return isNeeded ? EXIT_FAILURE : EXIT_SUCCESS;
}

} // namespace

int lockScreen() {
    // The header may be gone when it is told of something.
    std::signal(SIGPIPE, SIG_IGN);
    void *shared =
        mmap(nullptr, sizeof(std::atomic<bool>), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (shared == MAP_FAILED) {
        return EXIT_FAILURE;
    }
    auto &isNeeded = *new (shared) std::atomic<bool>(false);
    for (;;) {
        const pid_t shown = fork();
        if (shown == 0) {
            return showLock(isNeeded, lookOf(getpwuid(getuid()), wallpaper()), [](const auto &password) {
                return checkPassword(password);
            });
        }
        int status = EXIT_FAILURE;
        while (shown > 0 && waitpid(shown, &status, 0) < 0 && errno == EINTR) {
        }
        if (!isNeeded) {
            return WIFEXITED(status) ? WEXITSTATUS(status) : EXIT_FAILURE;
        }
        // The compositor has to know that the other one is gone.
        sleep(1);
        // Or it ended itself, and there is nothing to lock.
        wl_display *display = wl_display_connect(nullptr);
        if (!display) {
            return EXIT_FAILURE;
        }
        wl_display_disconnect(display);
        std::fprintf(stderr, "Dewmorph: what locks the screen ended, and starts again\n");
    }
}

int loginScreen(const std::string &user, const std::vector<std::string> &command) {
    // Nobody is in yet: when it fails, it is for who runs it to show another login screen.
    std::atomic<bool> isNeeded = false;
    std::error_code error;
    // The folder of the user is closed to it, and the installer leaves their wallpaper here.
    const auto picture = std::filesystem::read_symlink("/proc/self/exe", error).parent_path() / "wallpaper";
    return showLock(isNeeded, lookOf(getpwnam(user.c_str()), picture), [&](const auto &password) {
        return signIn(user, password, command);
    });
}

} // namespace dewmorph
