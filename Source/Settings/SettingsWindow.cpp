//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/SettingsWindow.h"
#include "Appearance/Accent.h"
#include "Applications/ApplicationIcon.h"
#include "Display/BrightnessService.h"
#include "Morphglass/Application/Window.h"
#include "MorphglassSDLHost.h"
#include "Notifications/NotificationHistory.h"
#include "Services/DBus.h"
#include "Settings/SettingsController.h"
#include "Settings/Shortcuts.h"
#include "Windows/BareWindow.h"
#include "Windows/WindowFrame.h"
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <sys/file.h>

namespace dewmorph {
namespace {

// Says the words that the keys say to the shell.
class ShellCaller final : public SystemService {
    public:
    void say(const std::string &word) {
        perform([this, word] {
            if (!bus_) {
                return;
            }
            dbus::call(
                bus_,
                {"io.github.niiihuel.Dewmorph",
                 "/io/github/niiihuel/Dewmorph",
                 "org.freedesktop.Application"},
                "ActivateAction",
                g_variant_new("(sava{sv})", word.c_str(), nullptr, nullptr),
                ending()
            );
        });
    }

    protected:
    void open(GDBusConnection *bus) override {
        bus_ = bus;
    }

    void close() override {
        bus_ = nullptr;
    }

    private:
    GDBusConnection *bus_ = nullptr;
};

// The programs of the notifications that are kept, and those that are silent, by name.
std::vector<NotifyingProgram> findPrograms(const std::set<std::string> &silent) {
    std::map<std::string, std::shared_ptr<const morphglass::Image>> programs;
    for (const Notification &each : keptNotifications()) {
        if (const auto [program, isNew] = programs.try_emplace(each.application); isNew) {
            program->second = applicationIcon({each.entry, each.application});
        }
    }
    for (const std::string &name : silent) {
        if (const auto [program, isNew] = programs.try_emplace(name); isNew) {
            program->second = applicationIcon({name});
        }
    }
    std::vector<NotifyingProgram> all;
    for (const auto &[name, icon] : programs) {
        all.push_back({name, icon});
    }
    return all;
}

} // namespace

void openSettings() {
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocess) program =
        g_subprocess_new(G_SUBPROCESS_FLAGS_NONE, &error, "/proc/self/exe", "settings", nullptr);
    if (!program) {
        std::fprintf(stderr, "Dewmorph: the settings cannot be opened: %s\n", error->message);
    }
}

namespace {

// While the keys of a shortcut are typed nothing else gets them: Tab and Escape can be some.
struct KeyTaker {
    bool isTaking = false;
    // On the main thread, once what was pressed is not one of those that go with others.
    std::function<void(const SDL_KeyboardEvent &key)> take;
    // After a press or in another window.
    std::function<void()> leave;

    static bool SDLCALL filter(void *own, SDL_Event *event) {
        auto &self = *static_cast<KeyTaker *>(own);
        if (self.isTaking &&
            (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN || event->type == SDL_EVENT_WINDOW_FOCUS_LOST)) {
            self.isTaking = false;
            performOnMainThread(self.leave);
        }
        if (!self.isTaking || event->type != SDL_EVENT_KEY_DOWN) {
            return true;
        }
        const SDL_Keycode key = event->key.key;
        const bool goesWithOthers = (key >= SDLK_LCTRL && key <= SDLK_RGUI) || key == SDLK_MODE ||
                                    key == SDLK_CAPSLOCK || key == SDLK_LEVEL5_SHIFT ||
                                    key == SDLK_MULTI_KEY_COMPOSE;
        if (!event->key.repeat && !goesWithOthers) {
            // Not from inside of what reads the events.
            self.isTaking = false;
            performOnMainThread([&self, key = event->key] { self.take(key); });
        }
        return false;
    }
};

} // namespace

int showSettings() {
    // For as long as the program runs.
    const auto lock = std::filesystem::path(g_get_user_runtime_dir()) / "dewmorph-settings.lock";
    const int file = ::open(lock.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    if (file >= 0 && flock(file, LOCK_EX | LOCK_NB) != 0) {
        return EXIT_SUCCESS;
    }
    SDL_SetHint(SDL_HINT_APP_ID, settingsIdentifier);
    const auto window = BareWindow::create("Settings", 1, true, true);
    if (!window) {
        return EXIT_FAILURE;
    }
    const auto [width, height] = SettingsController::usualSize;
    SDL_SetWindowSize(window->window(), static_cast<int>(width), static_cast<int>(height));

    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<morphglass::NavigationController> root;
    std::shared_ptr<SettingsController> settings;
    std::unique_ptr<AudioService> audio;
    std::optional<WindowFrame> frame;
    const auto change = [&settings](const auto &edit) { settings->change(edit); };
    BatteryService battery([&](const auto &now) { change([&](auto &state) { state.battery = now; }); });
    NetworkService network([&](const auto &now) { change([&](auto &state) { state.network = now; }); });
    BluetoothService bluetooth([&](const auto &now) { change([&](auto &state) { state.bluetooth = now; }); });
    BrightnessService brightness([&](const auto &now) {
        change([&](auto &state) { state.brightness = now; });
    });
    AppearanceService appearance([&](const Appearance &now) {
        setAccent(now.accent);
        root->view()->setTintColor(accentColor());
        // Its menus are not in the view of the root.
        root->view()->window()->setOverrideUserInterfaceStyle(
            !now.isDark   ? morphglass::UserInterfaceStyle::Unspecified
            : *now.isDark ? morphglass::UserInterfaceStyle::Dark
                          : morphglass::UserInterfaceStyle::Light
        );
        change([&](auto &state) { state.appearance = now; });
    });
    KeptWatch keptWatch([&] { change([](auto &state) { state.shell = keptShellSettings(); }); });
    ShellCaller shell;
    // It is told by who watches the file, as a change of the shell is.
    const auto changeShell = [&](const std::function<void(ShellSettings &)> &edit) {
        change([&](SettingsState &state) {
            const ShellSettings before = state.shell;
            edit(state.shell);
            keep(state.shell, before);
        });
    };
    ScreenshotService screenshots;
    // What takes a while to read or to write.
    ServiceLoop files;
    KeyTaker taker;
    const auto typeShortcut = [&](const std::string &word) {
        taker.isTaking = !word.empty();
        // Or the compositor does what they do now.
        SDL_SetWindowKeyboardGrab(window->window(), taker.isTaking);
        change([&](SettingsState &state) {
            state.typed = word;
            state.refused = {};
        });
    };
    taker.take = [&](const SDL_KeyboardEvent &key) {
        const std::string word = settings->state().typed;
        const SDL_Keymod held = key.mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_SHIFT);
        const bool isRemoved = key.key == SDLK_BACKSPACE && !held;
        // The key is what it writes without Shift, which has a name of its own.
        const std::string keys = isRemoved ? "" : shortcutKeys(key.key, key.mod);
        typeShortcut("");
        if (word.empty() || (key.key == SDLK_ESCAPE && !held)) {
            return;
        }
        if (keys.empty() && !isRemoved) {
            change([&](SettingsState &state) {
                state.refused = {word, "It needs Super, Ctrl or Alt with another key"};
            });
            return;
        }
        files.perform([&settings, word, keys] {
            const std::string problem = setUserShortcut(word, keys);
            performOnMainThread([&settings, word, problem, all = userShortcuts()] {
                settings->change([&](SettingsState &state) {
                    state.shortcuts = all;
                    state.refused = {word, problem};
                });
            });
        });
    };
    taker.leave = [&] { typeShortcut(""); };
    // Before there is anything in its queue, which this empties.
    SDL_SetEventFilter(KeyTaker::filter, &taker);
    SettingsActions actions{
        .status =
            {.setPowerMode = [&](const auto &mode) { battery.setMode(mode); },
             .setWiFi = [&](bool on) { network.setOn(on); },
             .scan = [&] { network.scan(); },
             .join = [&](const auto &name, const auto &password) { network.join(name, password); },
             .leave = [&] { network.leave(); },
             .forget = [&](const auto &name) { network.forget(name); },
             .setBluetooth = [&](bool on) { bluetooth.setOn(on); },
             .setConnected = [&](const auto &device,
                                 bool connected) { bluetooth.setConnected(device, connected); },
             .search = [&](bool on) { bluetooth.search(on); },
             .setBrightness = [&](double level) { brightness.setLevel(level); },
             .setVolume = [&](const auto &nodes, double volume) { audio->setVolume(nodes, volume); },
             .setOutput = [&](uint32_t node) { audio->setOutput(node); },
             .setNightShift = [changeShell](
                                  bool isOn
                              ) { changeShell([&](ShellSettings &now) { now.isNightShift = isOn; }); },
             .setDoNotDisturb = [changeShell](
                                    const Quiet &quiet
                                ) { changeShell([&](ShellSettings &now) { now.quiet = quiet; }); }},
        .changeAppearance =
            [&](const auto &edit) {
                Appearance wanted = settings->state().appearance;
                edit(wanted);
                appearance.set(wanted);
            },
        .changeShell = changeShell,
        .say = [&](const std::string &word) { shell.say(word); },
        .chooseFolder = [&](auto chosen) { screenshots.chooseFolder(std::move(chosen)); },
        .typeShortcut = typeShortcut
    };
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] {
        settings = std::make_shared<SettingsController>(std::move(actions), [&host] { host->close(); });
        settings->change([](SettingsState &state) {
            state.shell = keptShellSettings();
            state.computer = thisComputer();
        });
        root = SettingsController::create(settings);
        const auto view = root->view();
        frame.emplace(
            window->window(),
            SettingsController::leastSize,
            *view,
            MenuController::formBackground(),
            [&settings](auto point) { return settings->isGrip(point); }
        );
        return root;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    audio = std::make_unique<AudioService>([&](const AudioState &now) {
        change([&](auto &state) { state.audio = now; });
    });
    const auto system = std::make_unique<SystemBus>(
        std::vector<SystemService *>{&battery, &network, &bluetooth, &brightness}
    );
    const auto session = std::make_unique<SystemBus>(
        std::vector<SystemService *>{&appearance, &keptWatch, &shell}, G_BUS_TYPE_SESSION
    );
    files.start([] { return true; }, [] {});
    files.perform([&settings, silent = settings->state().shell.silent] {
        auto shortcuts = userShortcuts();
        auto programs = findPrograms(silent);
        performOnMainThread([&settings, shortcuts, programs] {
            settings->change([&](SettingsState &state) {
                state.shortcuts = shortcuts;
                state.programs = programs;
            });
        });
        auto wallpapers = findWallpapers(wallpaperFolder());
        loadSmall(wallpapers, std::filesystem::path(g_get_user_cache_dir()) / "dewmorph" / "wallpapers");
        performOnMainThread([&settings, wallpapers] {
            settings->change([&](SettingsState &state) { state.wallpapers = wallpapers; });
        });
    });
    host->run();
    SDL_SetEventFilter(nullptr, nullptr);
    files.stop();
    audio.reset();
    return EXIT_SUCCESS;
}

} // namespace dewmorph
