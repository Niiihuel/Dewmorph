//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/Folder.h"
#include "Settings/SettingsWindow.h"
#include "Appearance/Accent.h"
#include "Applications/ApplicationIcon.h"
#include "Display/BrightnessService.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "MorphglassSDLHost.h"
#include "Notifications/NotificationHistory.h"
#include "Services/DBus.h"
#include "Settings/SettingsController.h"
#include "Settings/Shortcuts.h"
#include "Windows/BareWindow.h"
#include "Windows/FileDialog.h"
#include "Windows/WindowFrame.h"
#include "Windows/WindowSpace.h"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <unistd.h>

namespace dewmorph {
namespace {

constexpr const char *askedPath = "/io/github/niiihuel/Dewmorph/Settings";
constexpr const char *askedSignal = "Asked";

// Says the words that the keys say to the shell.
// It also hears which pane is asked for while the window is already open.
class ShellCaller final : public SystemService {
    public:
    // `asked` is called on the main thread.
    explicit ShellCaller(std::function<void(const std::string &part)> asked)
        : asked_(std::make_shared<std::function<void(const std::string &)>>(std::move(asked))) {}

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
        asking_ = g_dbus_connection_signal_subscribe(
            bus,
            nullptr,
            settingsIdentifier,
            askedSignal,
            askedPath,
            nullptr,
            G_DBUS_SIGNAL_FLAGS_NONE,
            [](auto *, auto *, auto *, auto *, auto *, GVariant *arguments, void *own) {
                if (!g_variant_is_of_type(arguments, G_VARIANT_TYPE("(s)"))) {
                    return;
                }
                const char *part = nullptr;
                g_variant_get(arguments, "(&s)", &part);
                performOnMainThread([asked = std::weak_ptr(static_cast<ShellCaller *>(own)->asked_),
                                     part = std::string(part)] {
                    if (const auto hear = asked.lock()) {
                        (*hear)(part);
                    }
                });
            },
            this,
            nullptr
        );
    }

    void close() override {
        if (bus_) {
            g_dbus_connection_signal_unsubscribe(bus_, asking_);
        }
        bus_ = nullptr;
    }

    private:
    GDBusConnection *bus_ = nullptr;
    guint asking_ = 0;
    const std::shared_ptr<std::function<void(const std::string &part)>> asked_;
};

std::optional<Pane> paneOf(const std::string &part) {
    static const std::map<std::string, Pane> panes{
        {"appearance", Pane::Appearance},
        {"wifi", Pane::WiFi},
        {"network", Pane::Network},
        {"bluetooth", Pane::Bluetooth},
        {"battery", Pane::Battery},
        {"dock", Pane::Dock},
        {"display", Pane::Display},
        {"sound", Pane::Sound},
        {"focus", Pane::Focus},
        {"language", Pane::Language},
        {"plugins", Pane::Plugins},
        {"updates", Pane::Updates},
        {"wallpaper", Pane::Wallpaper}
    };
    const auto found = panes.find(part);
    return found == panes.end() ? std::nullopt : std::optional(found->second);
}

// To the window that is already open.
void askFor(const std::string &part) {
    GDBusConnection *bus = dbus::connect(G_BUS_TYPE_SESSION, nullptr);
    if (!bus) {
        return;
    }
    g_dbus_connection_emit_signal(
        bus, nullptr, askedPath, settingsIdentifier, askedSignal, g_variant_new("(s)", part.c_str()), nullptr
    );
    g_dbus_connection_flush_sync(bus, nullptr, nullptr);
    g_object_unref(bus);
}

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

int showSettings(const std::string &part) {
    if (!isOnlyWindow("settings")) {
        askFor(part);
        return EXIT_SUCCESS;
    }
    SDL_SetHint(SDL_HINT_APP_ID, settingsIdentifier);
    const auto window = BareWindow::create(tr("Settings"), 1, true, true);
    if (!window) {
        return EXIT_FAILURE;
    }
    const auto [width, height] = SettingsController::usualSize;
    SDL_SetWindowSize(window->window(), static_cast<int>(width), static_cast<int>(height));

    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<morphglass::SplitViewController> root;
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
        root->view()->window()->setOverrideUserInterfaceStyle(styleOf(now));
        change([&](auto &state) { state.appearance = now; });
    });
    UpdateService updates([&](const auto &now) { change([&](auto &state) { state.updates = now; }); });
    NotesService notes([&](const auto &now) { change([&](auto &state) { state.notes = now; }); });
    const std::string language = userLanguage();
    KeptWatch keptWatch([&] {
        if (userLanguage() != language) {
            host->close();
            return;
        }
        change([](auto &state) { state.shell = keptShellSettings(); });
    });
    const auto openPart = [&](const std::string &wanted) {
        constexpr std::string_view ofPlugin = "plugins ";
        if (wanted.starts_with(ofPlugin)) {
            if (settings->state().plugins.empty()) {
                change([](SettingsState &state) { state.plugins = discoverPlugins(); });
            }
            settings->openPlugin(wanted.substr(ofPlugin.size()));
            return;
        }
        const auto pane = paneOf(wanted);
        if (pane == Pane::Updates) {
            // It is there once it is known that there is what finds them.
            change([](SettingsState &state) { state.updates.isPresent = true; });
        }
        if (pane) {
            settings->open(*pane);
        }
    };
    ShellCaller shell(openPart);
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
                state.refused = {word, tr("It needs Super, Ctrl or Alt with another key")};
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
    const auto changeKeyboard = [&](const std::function<void(Keyboard &)> &edit) {
        if (!settings->state().keyboard) {
            return;
        }
        Keyboard wanted = *settings->state().keyboard;
        edit(wanted);
        change([&](SettingsState &state) { state.keyboard = wanted; });
        files.perform([&settings, wanted] {
            const std::string problem = setUserKeyboard(wanted);
            performOnMainThread([&settings, problem, now = userKeyboard()] {
                settings->change([&](SettingsState &state) {
                    state.keyboard = now;
                    state.keyboardProblem = problem;
                });
            });
        });
    };
    // What is still to be written, as a slider goes faster than niri reads.
    const auto wantedWindows = std::make_shared<WindowShape>();
    const auto changeWindows = [&, wantedWindows](const WindowShape &shape) {
        const bool isWaiting = *wantedWindows != WindowShape{};
        for (const auto &[now, field] :
             {std::pair(&WindowSpace::gaps, &WindowShape::gaps),
              std::pair(&WindowSpace::cornerRadius, &WindowShape::cornerRadius)}) {
            if (shape.*field) {
                (*wantedWindows).*field = shape.*field;
                change([&](SettingsState &state) { (*state.windowSpace).*now = *(shape.*field); });
            }
        }
        if (isWaiting) {
            return;
        }
        files.perform([&, wantedWindows] {
            performOnMainThread([&, wantedWindows] {
                files.perform([&, wantedWindows, shape = std::exchange(*wantedWindows, {})] {
                    const std::string problem = setUserWindowShape(shape);
                    performOnMainThread([&, problem, wantedWindows, now = userWindowSpace()] {
                        change([&](SettingsState &state) {
                            state.windowProblem = problem;
                            if (*wantedWindows == WindowShape{}) {
                                state.windowSpace = now;
                            }
                        });
                    });
                });
            });
        });
    };
    const auto setScale = [&](double scale) {
        if (!settings->state().screen || settings->state().screen->scale == scale) {
            return;
        }
        const Screen screen = *settings->state().screen;
        change([&](SettingsState &state) { state.screen->scale = scale; });
        files.perform([&settings, screen, scale] {
            const std::string problem = setUserScale(screen, scale);
            performOnMainThread([&settings, screen, problem] {
                settings->change([&](SettingsState &state) {
                    state.screenProblem = problem;
                    if (!problem.empty()) {
                        state.screen = screen;
                    }
                });
            });
        });
    };
    const auto readLoginItems = [&settings] {
        performOnMainThread([&settings, all = loginItems()] {
            settings->change([&](SettingsState &state) { state.loginItems = all; });
        });
    };
    const auto readDefaultPrograms = [&settings] {
        performOnMainThread([&settings, all = defaultPrograms()] {
            settings->change([&](SettingsState &state) { state.defaultPrograms = all; });
        });
    };
    std::unique_ptr<ApplicationService> applications;
    std::unique_ptr<PackageService> packages;
    const auto findApplications = [&] {
        if (!applications) {
            applications = std::make_unique<ApplicationService>([&](const auto &all) {
                change([&](SettingsState &state) { state.applications = all; });
            });
        }
    };
    SettingsActions actions{
        .status =
            {.setPowerMode = [&](const auto &mode) { battery.setMode(mode); },
             .setChargeLimited = [&](bool isLimited) { battery.setChargeLimited(isLimited); },
             .setWiFi = [&](bool on) { network.setOn(on); },
             .scan = [&] { network.scan(); },
             .join = [&](const auto &name, const auto &password) { network.join(name, password); },
             .leave = [&] { network.leave(); },
             .forget = [&](const auto &name) { network.forget(name); },
             .setAddresses = [&](const auto &wanted) { network.setAddresses(wanted); },
             .setBluetooth = [&](bool on) { bluetooth.setOn(on); },
             .setConnected = [&](const auto &device,
                                 bool connected) { bluetooth.setConnected(device, connected); },
             .forgetDevice = [&](const auto &device) { bluetooth.forget(device); },
             .search = [&](bool on) { bluetooth.search(on); },
             .setBrightness = [&](double level) { brightness.setLevel(level); },
             .setVolume = [&](const auto &nodes, double volume) { audio->setVolume(nodes, volume); },
             .setOutput = [&](uint32_t node) { audio->setOutput(node); },
             .setMuted = [&](const auto &nodes, bool isMuted) { audio->setMuted(nodes, isMuted); },
             .setInput = [&](const std::string &node) { audio->setInput(node); },
             .setNightShift = [changeShell](
                                  bool isOn
                              ) { changeShell([&](ShellSettings &now) { now.isNightShift = isOn; }); },
             .setDoNotDisturb = [changeShell](
                                    const Quiet &quiet
                                ) { changeShell([&](ShellSettings &now) { now.quiet = quiet; }); },
             .openUri = [](const std::string &uri) { openFile(uri); }},
        .changeAppearance =
            [&](const auto &edit) {
                Appearance wanted = settings->state().appearance;
                edit(wanted);
                appearance.set(wanted);
            },
        .changeShell = changeShell,
        .say = [&](const std::string &word) { shell.say(word); },
        .openWelcome = [] { openOwnWindow("welcome"); },
        .openStorage = [] { openBeside("dewmorph-storage"); },
        .chooseFolder = [&](auto chosen) { screenshots.chooseFolder(std::move(chosen)); },
        .typeShortcut = typeShortcut,
        .checkUpdates = [&] { updates.check(); },
        .installUpdates = [&] { updates.install(); },
        .askNotes = [&](const auto &update) { notes.ask(update); },
        .changeKeyboard = changeKeyboard,
        .changeWindows = changeWindows,
        .setScale = setScale,
        .setDefaultProgram =
            [&](const auto &title, const auto &id) {
                files.perform([=] {
                    setDefaultProgram(title, id);
                    readDefaultPrograms();
                });
            },
        .setLoginItem =
            [&](const auto &id, bool isOn) {
                files.perform([=] {
                    setLoginItem(id, isOn);
                    readLoginItems();
                });
            },
        .addLoginItem =
            [&](const auto &id) {
                files.perform([=] {
                    addLoginItem(id);
                    readLoginItems();
                });
            },
        .findApplications = findApplications,
        .readPackages =
            [&] {
                if (!packages) {
                    packages = std::make_unique<PackageService>([&](const PackagesState &now) {
                        change([&](SettingsState &state) { state.packages = now; });
                    });
                }
            },
        .findPackages = [&](const auto &text) { packages->find(text); },
        .askPackage = [&](const auto &package) { packages->ask(package); },
        .changePackage = [&](const auto &package) { packages->change(package); },
        .openApplication =
            [&](const auto &id) {
                findApplications();
                applications->open(id);
            },
        .setWired = [&](const auto &name, bool isOn) { network.setWired(name, isOn); },
        .setTunnel = [&](const auto &path, bool isOn) { network.setTunnel(path, isOn); },
        .setTunnelUser = [&](const auto &path, const auto &user) { network.setTunnelUser(path, user); },
        .setTunnelPassword = [&](const auto &path,
                                 const auto &password) { network.setTunnelPassword(path, password); },
        .removeTunnel = [&](const auto &path) { network.removeTunnel(path); },
        .addTunnel =
            [&] {
                chooseFile(window->window(), "VPN", "conf;ovpn", [&](const std::string &file) {
                    files.perform([&settings, file] {
                        performOnMainThread([&settings, problem = importTunnel(file)] {
                            settings->change([&](SettingsState &state) { state.tunnelProblem = problem; });
                        });
                    });
                });
            },
        .tellPlugin =
            [&](const PluginManifest &plugin, const std::string &setting, const std::string &text) {
                const std::string key = plugin.id + " " + setting;
                change([&](SettingsState &state) { state.pluginAnswers[key] = std::nullopt; });
                // It may take as long as what it downloads, and the files wait for no one.
                std::thread([&settings, plugin, setting, text, key] {
                    performOnMainThread([&settings, key, answer = tellPlugin(plugin, setting, text)] {
                        settings->change([&](SettingsState &state) { state.pluginAnswers[key] = answer; });
                    });
                }).detach();
            },
        .addPlugin =
            [&] {
                chooseFile(
                    window->window(),
                    tr("Plugin"),
                    "zip;tar;tar.gz;tgz;tar.xz;tar.zst;7z",
                    [&](const std::string &file) {
                        files.perform([&settings, file] {
                            performOnMainThread([&settings, offer = openPlugin(file)] {
                                settings->offerPlugin(offer);
                            });
                        });
                    }
                );
            },
        .installPlugin =
            [&, changeShell](const PluginManifest &offered) {
                files.perform([&, changeShell, offered] {
                    const auto problem = installPlugin(offered);
                    performOnMainThread([&, changeShell, offered, problem, all = discoverPlugins()] {
                        change([&](SettingsState &state) {
                            state.plugins = all;
                            state.pluginOffer = {.problem = problem};
                        });
                        if (problem.empty()) {
                            changeShell([&](ShellSettings &now) { now.plugins[offered.id] = true; });
                            shell.say("plugins");
                        }
                    });
                });
            },
        .removePlugin =
            [&, changeShell](const PluginManifest &plugin) {
                files.perform([&, changeShell, plugin] {
                    const auto problem = removePlugin(plugin);
                    performOnMainThread([&, changeShell, plugin, problem, all = discoverPlugins()] {
                        change([&](SettingsState &state) {
                            state.plugins = all;
                            state.pluginOffer = {.problem = problem};
                        });
                        if (problem.empty()) {
                            changeShell([&](ShellSettings &now) {
                                now.plugins.erase(plugin.id);
                                now.pluginValues.erase(plugin.id);
                            });
                            shell.say("plugins");
                        }
                    });
                });
            }
    };
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] {
        settings = std::make_shared<SettingsController>(std::move(actions), [&host] { host->close(); });
        settings->change([](SettingsState &state) {
            state.shell = keptShellSettings();
            state.computer = thisComputer();
            state.hasStorage = !programBeside("dewmorph-storage").empty();
            state.plugins = discoverPlugins();
        });
        root = SettingsController::create(settings);
        const auto view = root->view();
        frame.emplace(
            window->window(),
            SettingsController::leastSize,
            *view,
            MenuController::formBackground(),
            [&root](auto point) { return isGripOfColumns(*root, point); }
        );
        showBehindPlaces(*root, frame->isClear());
        frame->addButtons(*root->view());
        return root;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    audio = std::make_unique<AudioService>([&](const AudioState &now) {
        change([&](auto &state) { state.audio = now; });
    });
    const auto system = std::make_unique<SystemBus>(
        std::vector<SystemService *>{&battery, &network, &bluetooth, &brightness, &updates}
    );
    const auto session = std::make_unique<SystemBus>(
        std::vector<SystemService *>{&appearance, &keptWatch, &shell}, G_BUS_TYPE_SESSION
    );
    openPart(part);
    files.start([] { return true; }, [] {});
    files.perform([&settings, readDefaultPrograms, readLoginItems, silent = settings->state().shell.silent] {
        performOnMainThread(
            [&settings, keyboard = userKeyboard(), names = layoutNames(), screen = userScreen(), space = userWindowSpace()] {
                settings->change([&](SettingsState &state) {
                    state.keyboard = keyboard;
                    state.layoutNames = names;
                    state.screen = screen;
                    state.windowSpace = space;
                });
            }
        );
        readDefaultPrograms();
        readLoginItems();
        auto shortcuts = userShortcuts();
        auto programs = findPrograms(silent);
        performOnMainThread([&settings, shortcuts, programs] {
            settings->change([&](SettingsState &state) {
                state.shortcuts = shortcuts;
                state.programs = programs;
            });
        });
        auto wallpapers = allWallpapers();
        loadSmall(wallpapers, std::filesystem::path(g_get_user_cache_dir()) / "dewmorph" / "wallpapers");
        auto plugins = discoverPlugins();
        performOnMainThread([&settings, wallpapers, plugins] {
            settings->change([&](SettingsState &state) {
                state.wallpapers = wallpapers;
                state.plugins = plugins;
            });
        });
    });
    host->run();
    SDL_SetEventFilter(nullptr, nullptr);
    files.stop();
    applications.reset();
    packages.reset();
    audio.reset();
    if (userLanguage() != language) {
        // Everything is written again. What is open here goes, as its lock does.
        execl("/proc/self/exe", "dewmorph", "settings", "language", nullptr);
    }
    return EXIT_SUCCESS;
}

} // namespace dewmorph
