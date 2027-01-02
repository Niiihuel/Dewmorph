//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Lock/LockScreen.h"
#include "Appearance/AppearanceService.h"
#include "Battery/BatteryService.h"
#include "Display/IdleWatch.h"
#include "Images/ImageFile.h"
#include "Lock/FaceCheck.h"
#include "Lock/LockView.h"
#include "Lock/Password.h"
#include "Lock/SignIn.h"
#include "MorphglassSDLHost.h"
#include "Network/NetworkService.h"
#include "Services/SystemBus.h"
#include "Session/SessionService.h"
#include "Settings/ShellSettings.h"
#include "Vulkan/Device.h"
#include "Wallpaper/Wallpaper.h"
#include "Windows/CompositorService.h"
#include "Windows/LayerWindow.h"
#include "Windows/LockWindow.h"
#include "Windows/ScreenPicture.h"
#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <optional>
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
// In seconds, for what takes less than one.
constexpr unsigned leavingTime = 4;

using Check = std::function<PasswordAnswer(const std::string &password)>;

LockView::Look lookOf(const passwd *user, const std::filesystem::path &picture, bool moves) {
    LockView::Look look{
        .wallpaper = loadImage(picture), .player = playerOf(moves ? videoOf(picture) : ""), .face = nullptr
    };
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

// What a locker leaves to the next one, since it may end at any time.
struct Session {
    // From when it may be locked until it is not.
    std::atomic<bool> isLocked = false;
    // The password was right, and it only has to be unlocked.
    std::atomic<bool> isOpen = false;
};

// What it has fills it. A controller keeps its view for good, and the lock's goes from one to another.
class Holder final : public morphglass::View {
    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        for (const auto &view : subviews()) {
            view->setFrame(bounds());
        }
    }
};

std::shared_ptr<morphglass::ViewController> controllerOf(const std::shared_ptr<LockView> &view) {
    const auto holder = std::make_shared<Holder>();
    holder->addSubview(view);
    const auto controller = std::make_shared<morphglass::ViewController>();
    controller->setView(holder);
    return controller;
}

// Unlocks the session, and what the lock showed goes over the windows as they are now.
void unlock(LockWindow &window, const std::shared_ptr<LockView> &view) {
    // Nobody could enter if this did not end. The next locker unlocks at once.
    alarm(leavingTime);
    SDL_Rect screen{};
    const bool isCovered =
        window.hasOneScreen() && SDL_GetDisplayBounds(SDL_GetDisplayForWindow(window.window()), &screen);
    const auto cover =
        isCovered ? LayerWindow::create("dewmorph-unlock", LayerWindow::Place::Cover, "", screen.h) : nullptr;
    if (cover) {
        cover->setInputRects({});
        morphglass::SDLHost::Options options;
        options.window = cover->window();
        options.appearanceOverride = morphglass::UserInterfaceStyle::Dark;
        if (const auto host = morphglass::SDLHost::create(options, [&] { return controllerOf(view); })) {
            // The host draws at once what is exposed: it has to be there before the windows are.
            SDL_Event exposed{};
            exposed.window.type = SDL_EVENT_WINDOW_EXPOSED;
            exposed.window.windowID = SDL_GetWindowID(cover->window());
            SDL_PushEvent(&exposed);
            // A compositor shows a frame only once the GPU is done with it, and unlocks without waiting for
            // that: the windows would be seen for a moment before this covers them. The second answer comes
            // after it has taken the frame.
            host->device()->waitUntilIdle();
            wl_display_roundtrip(displayOf(cover->window()));
            wl_display_roundtrip(displayOf(cover->window()));
            window.unlock();
            view->leave([&host] { host->close(); });
            host->run();
        }
    }
    window.unlock();
}

int showLock(Session &shared, const LockView::Look &look, const Check &check, bool isLogin) {
    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<LockView> view;
    std::optional<FaceCheck> face;
    bool isIdle = false;
    bool isSleeping = false;
    bool isDark = false;
    // At the end of it.
    bool isBlack = false;
    bool hasArrived = false;
    std::optional<SessionService> session;
    CompositorService compositor([](const auto &...) {}, [](const auto &...) {});
    const auto settle = [&] {
        if (isBlack && isIdle) {
            compositor.setScreensOn(false);
        }
        if (isBlack && isSleeping) {
            session->allowSleep();
        }
        // What waits for this may put the computer to sleep, with what is on the screen.
        if (hasArrived && (isBlack || !isSleeping)) {
            tell(lockerLocked);
            hasArrived = false;
        }
    };
    const auto updateDark = [&] {
        if (const bool wanted = isIdle || isSleeping; wanted != isDark) {
            isDark = wanted;
            isBlack = false;
            view->setDark(isDark, [&, wanted] {
                isBlack = wanted;
                settle();
            });
        }
        settle();
    };
    const bool isFirst = !shared.isLocked;
    const auto window = LockWindow::create([&](LockWindow::State state) {
        using State = LockWindow::State;
        shared.isLocked = state != State::Unlocked;
        if (state == State::Unlocked) {
            tell(lockerUnlocked);
        } else if (state == State::Locked && view) {
            view->arrive([&] {
                hasArrived = true;
                settle();
            });
        }
        if (host && (state == State::Unlocked || state == State::Lost)) {
            host->close();
        }
    });
    if (!window) {
        return EXIT_FAILURE;
    }
    if (shared.isOpen) {
        const bool isLocked = window->lock();
        window->unlock();
        return isLocked ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    morphglass::SDLHost::Options options;
    options.window = window->window();
    options.appearanceOverride = morphglass::UserInterfaceStyle::Dark;
    host = morphglass::SDLHost::create(options, [&] {
        view = LockView::create(look, [&](const std::string &password) {
            std::thread([&, password] {
                performOnMainThread([&, answer = check(password)] {
                    if (answer.isRight) {
                        shared.isOpen = true;
                        host->close();
                    } else {
                        view->refuse(answer.message);
                    }
                });
            }).detach();
        });
        // shortcut: not in the login screen, which cannot read the faces of the user, and where the keyring
        // needs the password.
        if (!isLogin && canCheckFace(faceService)) {
            view->setFaceHandler([&](bool looks) {
                face.reset();
                if (looks) {
                    face.emplace([&](FaceAnswer answer) {
                        view->showFace(answer, [&] {
                            shared.isOpen = true;
                            host->close();
                        });
                    });
                }
            });
        }
        return controllerOf(view);
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    // shortcut: with more screens nothing tells which of them SDL takes the picture of, and it comes from
    // black; ask for that of the window when the others show more than black.
    if (isFirst && !isLogin && window->hasOneScreen()) {
        // Larger than any screen.
        view->setDesktop(pictureOf(window->window(), {.part = {0, 0, 1 << 16, 1 << 16}}));
    }
    // The last thing, since some compositors show nothing from here to the first frame.
    if (!window->lock()) {
        return EXIT_FAILURE;
    }
    session.emplace([&](bool isGoing) {
        isSleeping = isGoing;
        updateDark();
    });
    BatteryService battery([&view](const auto &state) { view->setBattery(state); });
    NetworkService network([&view](const auto &state) { view->setNetwork(state); });
    SystemBus system({&battery, &network, &*session});
    const IdleWatch idle(window->window(), {lightTime}, false, [&](size_t passed) {
        isIdle = passed > 0;
        if (!isIdle) {
            compositor.setScreensOn(true);
        }
        updateDark();
    });
    host->run();
    // The camera is not left on.
    face.reset();
    if (shared.isOpen) {
        if (isLogin) {
            window->unlock();
        } else {
            unlock(*window, view);
        }
    }
    return shared.isLocked ? EXIT_FAILURE : EXIT_SUCCESS;
}

} // namespace

int lockScreen() {
    // The header may be gone when it is told of something.
    std::signal(SIGPIPE, SIG_IGN);
    void *memory = mmap(nullptr, sizeof(Session), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED) {
        return EXIT_FAILURE;
    }
    auto &session = *new (memory) Session;
    // Not after one that ended by itself, in case it was the video: nobody could enter.
    for (bool moves = true;; moves = false) {
        const pid_t shown = fork();
        if (shown == 0) {
            return showLock(
                session,
                lookOf(getpwuid(getuid()), lockedWallpaper(keptShellSettings().lockWallpaper), moves),
                [](const auto &password) { return checkPassword(password); },
                false
            );
        }
        int status = EXIT_FAILURE;
        while (shown > 0 && waitpid(shown, &status, 0) < 0 && errno == EINTR) {
        }
        const int result = WIFEXITED(status) ? WEXITSTATUS(status) : EXIT_FAILURE;
        if (session.isLocked) {
            // The compositor has to know that the other one is gone.
            sleep(1);
            // Or it ended itself, and there is nothing to lock.
            if (countScreens() < 0) {
                return EXIT_FAILURE;
            }
            std::fprintf(stderr, "Dewmorph: what locks the screen ended, and starts again\n");
        } else if (result == EXIT_SUCCESS) {
            return result;
        }
        const bool wasWithoutScreen = LockWindow::lockWithoutScreen([&session](LockWindow::State state) {
            session.isLocked = state != LockWindow::State::Unlocked;
            if (state == LockWindow::State::Locked) {
                tell(lockerLocked);
            }
        });
        if (!wasWithoutScreen && !session.isLocked) {
            return result;
        }
    }
}

int loginScreen(const std::string &user, const std::vector<std::string> &command) {
    // Nobody is in yet: when it fails, it is for who runs it to show another login screen.
    Session session;
    std::error_code error;
    // The folder of the user is closed to it, and the shell leaves their wallpaper here, with shareWithLogin.
    // greeter-session tells where: the program there can be a link to the package's.
    const char *folder = std::getenv("DEWMORPH_GREETER_DIR");
    const auto picture = (folder ? std::filesystem::path(folder)
                                 : std::filesystem::read_symlink("/proc/self/exe", error).parent_path()) /
                         "wallpaper";
    return showLock(
        session,
        lookOf(getpwnam(user.c_str()), picture, false),
        [&](const auto &password) { return signIn(user, password, command); },
        true
    );
}

} // namespace dewmorph
