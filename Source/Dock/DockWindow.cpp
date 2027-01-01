//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Dock/DockWindow.h"
#include "Appearance/AppearanceService.h"
#include "Applications/ApplicationIcon.h"
#include "Dock/DockController.h"
#include "Files/FileChanges.h"
#include "Files/FilesWindow.h"
#include "Files/Folder.h"
#include "Images/ImageFile.h"
#include "MorphglassSDLHost.h"
#include "Services/SystemBus.h"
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

// One that falls as it starts would take all of the processor.
constexpr unsigned restartDelay = 5000;
constexpr std::chrono::milliseconds pictureTime{500};
// What a stack can have in view, and some more for those that are left to be counted.
constexpr size_t mostDownloads = 200;
constexpr int downloadPixels = 128;

LayerWindow::Place placeOf(DockEdge edge) {
    return edge == DockEdge::Bottom ? LayerWindow::Place::Bottom
           : edge == DockEdge::Left ? LayerWindow::Place::Left
                                    : LayerWindow::Place::Right;
}

std::string downloadsFolder() {
    const char *folder = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);
    g_autofree char *uri = g_filename_to_uri(folder ? folder : g_get_home_dir(), nullptr, nullptr);
    return uri;
}

std::vector<DockStackItem> findDownloads() {
    auto content = readFolder(downloadsFolder());
    std::erase_if(content.entries, [](const FileEntry &entry) { return entry.isHidden; });
    sortFiles(content.entries, FileOrder::Modified, false);
    std::vector<DockStackItem> items;
    std::map<std::string, std::shared_ptr<const Image>> icons;
    for (const FileEntry &entry : content.entries) {
        std::shared_ptr<const Image> image;
        // Those that come after these are only counted.
        if (items.size() < mostDownloads) {
            image = entry.picture.empty() ? nullptr : shrunk(loadImage(entry.picture), downloadPixels);
            for (const std::string &name : entry.icons) {
                if (image) {
                    break;
                }
                const auto [known, isNew] = icons.try_emplace(name);
                if (isNew) {
                    known->second = themeIcon(name, "", downloadPixels);
                }
                image = known->second;
            }
        }
        items.push_back({.identifier = entry.uri, .title = entry.name, .image = image});
    }
    return items;
}

// What the Dock has the first time: the browser of the user, what they opened last, and the programs of
// Dewmorph.
std::vector<std::string> usualApplications(const std::vector<Application> &all) {
    std::vector<std::string> wanted;
    if (g_autoptr(GAppInfo) browser = g_app_info_get_default_for_uri_scheme("https")) {
        const char *id = g_app_info_get_id(browser);
        wanted.emplace_back(id ? id : "");
    }
    constexpr size_t mostRecent = 4;
    const auto recent = keptRecent();
    wanted.insert(wanted.end(), recent.begin(), recent.begin() + std::min(recent.size(), mostRecent));
    for (const char *own : {"Editor", "Calculator", "Viewer", "Player", "Activity", "Settings"}) {
        wanted.push_back(std::string("io.github.niiihuel.Dewmorph.") + own + ".desktop");
    }
    std::vector<std::string> found;
    for (const std::string &id : wanted) {
        if (isAmong(all, id, &Application::id) && !isAmong(found, id)) {
            found.push_back(id);
        }
    }
    return found;
}

// shortcut: only the one of the disk of the user, and not those of others that are connected; follow
// "trash:///" if those are ever missed.
std::filesystem::path trashPath() {
    return std::filesystem::path(g_get_user_data_dir()) / "Trash" / "files";
}

} // namespace

int showDock(const std::string &screen) {
    ShellSettings settings = keptShellSettings();
    const auto layer =
        LayerWindow::create("dewmorph-dock", placeOf(settings.dock.edge), screen, DockController::depth, 0);
    if (!layer) {
        return EXIT_FAILURE;
    }
    SDL_Window *window = layer->window();
    SDL_Rect whole{};
    SDL_GetDisplayBounds(SDL_GetDisplayForWindow(window), &whole);
    const std::string name = screen.empty() ? SDL_GetDisplayName(SDL_GetDisplayForWindow(window)) : screen;

    std::shared_ptr<DockController> dock;
    std::unique_ptr<CompositorService> compositor;
    std::unique_ptr<ApplicationService> applications;
    // What reads the disk or waits for the compositor.
    ServiceLoop work;
    GFileMonitor *trash = nullptr;
    const auto readTrash = [&dock] {
        std::error_code error;
        const bool isFull =
            std::filesystem::directory_iterator(trashPath(), error) != std::filesystem::directory_iterator();
        performOnMainThread([&dock, isFull] { dock->setTrashFull(isFull); });
    };
    const auto apply = [&](const ShellSettings &now) {
        if (now.dock.edge != settings.dock.edge) {
            layer->move(placeOf(now.dock.edge));
        }
        settings = now;
        dock->setSettings(settings.dock);
    };
    const auto keepDock = [&](const std::function<void(DockSettings &)> &change) {
        auto now = settings;
        change(now.dock);
        keep(now, settings);
        apply(now);
    };
    const auto openLater = [&work](std::string uri) {
        work.perform([uri = std::move(uri)] {
            if (const auto problem = openFile(uri); !problem.empty()) {
                std::fprintf(stderr, "Dewmorph: %s\n", problem.c_str());
            }
        });
    };
    dock = std::make_shared<DockController>(
        DockActions{
            .open = [&](const std::string &application) { applications->open(application); },
            .focus = [&](const std::string &id) { compositor->focusWindow(id); },
            .close = [&](const std::string &id) { compositor->closeWindow(id); },
            .takePicture =
                [&](const std::string &id, auto found) {
                    auto source = std::make_shared<ScreenSource>(window, PictureSubject{.window = id});
                    work.perform([source = std::move(source), found = std::move(found)]() mutable {
                        const auto answer = source->take(pictureTime);
                        auto picture = answer == ScreenSource::Answer::Taken ? source->image() : nullptr;
                        performOnMainThread([source = std::move(source), found, picture] { found(picture); });
                    });
                },
            .findDownloads =
                [&](auto found) {
                    work.perform([found = std::move(found)] {
                        performOnMainThread([found, all = dewmorph::findDownloads()] { found(all); });
                    });
                },
            .openDownload = [&](const std::string &uri) { openLater(uri.empty() ? downloadsFolder() : uri); },
            .openTrash = [&] { openLater(trashFolder); },
            .emptyTrash =
                [&] {
                    work.perform([] {
                        std::vector<std::string> all;
                        for (const FileEntry &entry : readFolder(trashFolder).entries) {
                            all.push_back(entry.uri);
                        }
                        FileTask task;
                        if (const auto done = deleteFiles(all, task); !done.problem.empty()) {
                            std::fprintf(stderr, "Dewmorph: %s\n", done.problem.c_str());
                        }
                    });
                },
            .tell =
                [](const std::string &word) {
                    const std::string line = word + "\n";
                    (void)send(STDIN_FILENO, line.data(), line.size(), MSG_NOSIGNAL);
                },
            .keep = keepDock,
            .grow = [&](bool isTall) { layer->setTall(isTall); },
            .capture = [&](bool isCapturing) { layer->setCapturing(isCapturing); },
            .take =
                [&](const std::vector<lightmorph::Rect> &taken) {
                    std::vector<SDL_FRect> rects;
                    for (const lightmorph::Rect &rect : taken) {
                        rects.push_back(
                            {static_cast<float>(rect.origin.x),
                             static_cast<float>(rect.origin.y),
                             static_cast<float>(rect.size.width),
                             static_cast<float>(rect.size.height)}
                        );
                    }
                    layer->setInputRects(std::move(rects));
                },
            .reserve = [&](int depth) { layer->setEdge(depth, 0); },
            .picture =
                [&](lightmorph::Rect part) {
                    return pictureOf(
                        layer->window(),
                        {.part = {
                             static_cast<int>(part.origin.x),
                             static_cast<int>(part.origin.y),
                             static_cast<int>(part.size.width),
                             static_cast<int>(part.size.height)
                         }}
                    );
                },
            .place = [&](
                         const std::vector<DockPlace> &places
                     ) { compositor->placeDock(requestForDock(name, settings.dock.edge, places)); }
        },
        settings.dock,
        lightmorph::Size{static_cast<double>(whole.w), static_cast<double>(whole.h)}
    );
    layer->setAnswered([&dock](int width, int height) {
        dock->setGiven({static_cast<double>(width), static_cast<double>(height)});
    });
    // Before the views, which tell where they are as soon as they are there.
    compositor = std::make_unique<CompositorService>(
        [](const ApplicationState &, const std::vector<Workspace> &) {},
        [](const std::string &, const std::string &) {},
        screen
    );
    SDLHost::Options options;
    options.window = window;
    const auto host = SDLHost::create(options, [&] { return dock; });
    if (!host) {
        return EXIT_FAILURE;
    }
    work.start(
        [&] {
            g_autoptr(GFile) folder = g_file_new_for_path(trashPath().c_str());
            trash = g_file_monitor_directory(folder, G_FILE_MONITOR_WATCH_MOVES, nullptr, nullptr);
            if (trash) {
                const auto changed = +[](GFileMonitor *, GFile *, GFile *, GFileMonitorEvent, gpointer read) {
                    (*static_cast<decltype(readTrash) *>(read))();
                };
                g_signal_connect(
                    trash,
                    "changed",
                    G_CALLBACK(changed),
                    const_cast<void *>(static_cast<const void *>(&readTrash))
                );
            }
            readTrash();
            return true;
        },
        [&] { g_clear_object(&trash); }
    );
    applications = std::make_unique<ApplicationService>([&](const std::vector<Application> &all) {
        if (!settings.dock.applications) {
            keepDock([&](DockSettings &now) { now.applications = usualApplications(all); });
        }
        dock->setApplications(all);
    });
    compositor->followWindows([&dock](const std::vector<OpenWindow> &all) { dock->setWindows(all); });
    AppearanceService appearance([&, shown = std::filesystem::path()](const Appearance &now) mutable {
        dock->view()->window()->setOverrideUserInterfaceStyle(styleOf(now));
        if (std::exchange(shown, now.wallpaper) != now.wallpaper) {
            work.perform([&dock, file = now.wallpaper] {
                performOnMainThread([&dock, picture = file.empty() ? nullptr : loadImage(file)] {
                    dock->setWallpaper(picture);
                });
            });
        }
    });
    KeptWatch watch([&] {
        if (const auto now = keptShellSettings(); now.dock != settings.dock) {
            apply(now);
        }
    });
    SystemBus session({&appearance, &watch}, G_BUS_TYPE_SESSION);
    std::thread([host] {
        for (std::string line; std::getline(std::cin, line);) {
        }
        performOnMainThread([host] { host->close(); });
    }).detach();
    host->run();
    // Without waiting for the thread, which may be reading.
    std::fflush(stderr);
    std::_Exit(EXIT_SUCCESS);
}

DockService::DockService(std::string screen, std::function<void(const std::string &word)> told)
    : screen_(std::move(screen)),
      handler_(std::make_shared<std::function<void(const std::string &word)>>(std::move(told))) {
    loop_.start([] { return true; }, [this] { hangUp(); });
}

DockService::~DockService() {
    loop_.stop();
}

void DockService::setShown(bool isShown) {
    loop_.perform([this, isShown] {
        if (std::exchange(isShown_, isShown) != isShown) {
            isShown ? start() : hangUp();
        }
    });
}

void DockService::start() {
    int ends[2];
    if (program_ || socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends) != 0) {
        return;
    }
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE);
    g_subprocess_launcher_take_stdin_fd(launcher, ends[1]);
    g_autoptr(GSocket) socket = g_socket_new_from_fd(ends[0], nullptr);
    line_ = g_socket_connection_factory_create_connection(socket);
    words_ = g_data_input_stream_new(g_io_stream_get_input_stream(G_IO_STREAM(line_)));
    ending_ = g_cancellable_new();
    program_ =
        g_subprocess_launcher_spawn(launcher, &error, "/proc/self/exe", "dock", screen_.c_str(), nullptr);
    if (!program_) {
        std::fprintf(stderr, "Dewmorph: the Dock cannot be shown: %s\n", error->message);
        hangUp();
        return;
    }
    listen();
    g_subprocess_wait_async(
        program_,
        nullptr,
        [](GObject *program, GAsyncResult *, gpointer data) {
            auto *self = static_cast<DockService *>(data);
            // Not one that was told to end.
            if (G_SUBPROCESS(program) != self->program_) {
                return;
            }
            self->hangUp();
            self->loop_.perform(
                [self] {
                    if (self->isShown_) {
                        self->start();
                    }
                },
                restartDelay
            );
        },
        this
    );
}

void DockService::listen() {
    g_data_input_stream_read_line_async(
        words_,
        G_PRIORITY_DEFAULT,
        ending_,
        [](GObject *input, GAsyncResult *result, gpointer data) {
            g_autoptr(GError) error = nullptr;
            g_autofree char *line =
                g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(input), result, nullptr, &error);
            // It ended, and this may have too.
            if (!line) {
                return;
            }
            auto *self = static_cast<DockService *>(data);
            performOnMainThread([handler = std::weak_ptr(self->handler_), word = std::string(line)] {
                if (const auto told = handler.lock()) {
                    (*told)(word);
                }
            });
            self->listen();
        },
        this
    );
}

void DockService::hangUp() {
    if (ending_) {
        g_cancellable_cancel(ending_);
    }
    g_clear_object(&ending_);
    g_clear_object(&program_);
    g_clear_object(&words_);
    if (line_) {
        g_io_stream_close(G_IO_STREAM(line_), nullptr, nullptr);
    }
    g_clear_object(&line_);
}

} // namespace dewmorph
