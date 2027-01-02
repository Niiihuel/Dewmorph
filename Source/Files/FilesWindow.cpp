//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FilesWindow.h"
#include "Appearance/Accent.h"
#include "Appearance/AppearanceService.h"
#include "Applications/ApplicationIcon.h"
#include "Files/Archives.h"
#include "Files/FileInfo.h"
#include "Files/FilesController.h"
#include "Files/FilesParts.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Window.h"
#include "MorphglassSDLHost.h"
#include "Services/Kept.h"
#include "Services/ServiceLoop.h"
#include "Services/SystemBus.h"
#include "Windows/BareWindow.h"
#include "Windows/DragSource.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <optional>

namespace dewmorph {
namespace {

// As it was called when there was only that other way.
constexpr const char *wayName = "files-list";
constexpr const char *hiddenName = "files-hidden";
constexpr const char *pathName = "files-path-away";
constexpr const char *orderName = "files-order";
constexpr const char *descendingName = "files-descending";

constexpr const char *listType = "text/uri-list";
constexpr const char *textType = "text/plain;charset=utf-8";

// How long changes gather before the folder is read again.
constexpr unsigned changesDelay = 200;

FilesLook keptLook() {
    FilesLook look{
        .showsHidden = kept(hiddenName) != 0,
        .isAscending = kept(descendingName) == 0,
        .showsPath = kept(pathName) == 0
    };
    if (const auto order = kept(orderName); order > 0 && order <= static_cast<int64_t>(FileOrder::Kind)) {
        look.order = static_cast<FileOrder>(order);
    }
    if (const auto way = kept(wayName); way > 0 && way <= static_cast<int64_t>(FilesWay::Gallery)) {
        look.way = static_cast<FilesWay>(way);
    }
    return look;
}

// What another program gets when it pastes: each kind as it is known by.
struct Copied {
    std::string files;
    std::string list;
};

void copy(const FileClip &clip) {
    if (clip.uris.empty()) {
        SDL_ClearClipboardData();
        return;
    }
    auto copied = std::make_unique<Copied>();
    copied->files = clip.text();
    for (const std::string &uri : clip.uris) {
        copied->list += uri + "\r\n";
    }
    std::array types{FileClip::type, listType, textType};
    const bool isDone = SDL_SetClipboardData(
        [](void *data, const char *type, size_t *size) -> const void * {
            const auto *own = static_cast<const Copied *>(data);
            const std::string &text = type && SDL_strcmp(type, FileClip::type) == 0 ? own->files : own->list;
            *size = text.size();
            return text.data();
        },
        [](void *data) { delete static_cast<Copied *>(data); },
        copied.get(),
        types.data(),
        types.size()
    );
    if (isDone) {
        // SDL deletes it once something else is copied.
        (void)copied.release();
    }
}

FileClip copied() {
    for (const char *type : {FileClip::type, listType}) {
        size_t size = 0;
        void *data = SDL_HasClipboardData(type) ? SDL_GetClipboardData(type, &size) : nullptr;
        const std::string text(data ? static_cast<const char *>(data) : "", data ? size : 0);
        SDL_free(data);
        if (auto clip = FileClip::parse(text); !clip.uris.empty()) {
            return clip;
        }
    }
    return {};
}

// Tells of what changes in the folders that are seen. All on the thread of its loop.
struct FolderWatch {
    ServiceLoop &loop;
    // On the main thread.
    std::function<void()> changed;
    std::map<std::string, GFileMonitor *> monitors{};
    bool isWaiting = false;

    void watch(const std::vector<std::string> &uris) {
        for (auto one = monitors.begin(); one != monitors.end();) {
            one = isAmong(uris, one->first) ? std::next(one) : stop(one);
        }
        for (const std::string &uri : uris) {
            if (!monitors.contains(uri)) {
                add(uri);
            }
        }
    }

    void add(const std::string &uri) {
        g_autoptr(GFile) folder = g_file_new_for_uri(uri.c_str());
        // Without one the folder is as it was when it was opened.
        GFileMonitor *monitor =
            g_file_monitor_directory(folder, G_FILE_MONITOR_WATCH_MOVES, nullptr, nullptr);
        if (!monitor) {
            return;
        }
        const auto handle = +[](GFileMonitor *, GFile *, GFile *, GFileMonitorEvent, FolderWatch *self) {
            if (!std::exchange(self->isWaiting, true)) {
                self->loop.perform(
                    [self] {
                        self->isWaiting = false;
                        performOnMainThread(self->changed);
                    },
                    changesDelay
                );
            }
        };
        g_signal_connect(monitor, "changed", G_CALLBACK(handle), this);
        monitors[uri] = monitor;
    }

    std::map<std::string, GFileMonitor *>::iterator
    stop(std::map<std::string, GFileMonitor *>::iterator one) {
        g_signal_handlers_disconnect_by_data(one->second, this);
        g_object_unref(one->second);
        return monitors.erase(one);
    }

    void stop() {
        for (auto one = monitors.begin(); one != monitors.end();) {
            one = stop(one);
        }
    }
};

// Where the window begins: a folder, or a file in its own.
struct Beginning {
    std::string folder;
    std::string file;
};

Beginning beginningOf(const char *word) {
    g_autoptr(GFile) place =
        word ? g_file_new_for_commandline_arg(word) : g_file_new_for_path(g_get_home_dir());
    g_autofree char *uri = g_file_get_uri(place);
    // One of the network may take long to answer.
    const bool isFile =
        g_file_is_native(place) &&
        g_file_query_file_type(place, G_FILE_QUERY_INFO_NONE, nullptr) != G_FILE_TYPE_DIRECTORY;
    g_autoptr(GFile) parent = isFile ? g_file_get_parent(place) : nullptr;
    if (!parent) {
        return {uri, ""};
    }
    g_autofree char *folder = g_file_get_uri(parent);
    return {folder, uri};
}

// In pixels, for a screen with two in each point.
constexpr int largeLook = 256;
constexpr int smallLook = 64;

std::shared_ptr<const morphglass::Image> lookOf(const FileEntry &entry, int side) {
    if (!entry.picture.empty()) {
        if (auto picture = shrunk(loadImage(entry.picture), side)) {
            return picture;
        }
    }
    for (const std::string &name : entry.icons) {
        if (auto icon = themeIcon(name, "", side)) {
            return icon;
        }
    }
    return morphglass::Image::systemNamed(entry.isFolder ? "folder.fill" : "doc");
}

} // namespace

int showFiles(const char *folder, const FileRequest *request, FileAnswer *answer) {
    SDL_SetHint(SDL_HINT_APP_ID, filesIdentifier);
    const auto window = BareWindow::create(
        request && !request->title.empty() ? request->title.c_str() : tr("Files"), 1, true, true
    );
    if (!window) {
        return EXIT_FAILURE;
    }
    const auto [width, height] = FilesController::usualSize;
    SDL_SetWindowSize(window->window(), static_cast<int>(width), static_cast<int>(height));

    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<morphglass::SplitViewController> root;
    std::shared_ptr<FilesController> files;
    std::optional<WindowFrame> frame;
    AppearanceService appearance([&](const Appearance &now) {
        setAccent(now.accent);
        root->view()->setTintColor(accentColor());
        root->view()->window()->setOverrideUserInterfaceStyle(styleOf(now));
    });
    DriveService drives(
        {.changed = [&](const std::vector<Drive> &all) { files->setDrives(all); },
         .opened =
             [&](const std::filesystem::path &place) {
                 g_autoptr(GFile) file = g_file_new_for_path(place.c_str());
                 g_autofree char *uri = g_file_get_uri(file);
                 files->go(uri);
             },
         .ejected =
             [&](bool isSafe) {
                 if (!isSafe) {
                     files->tell(tr("It is not ready to be unplugged"), tr("Something still uses it."));
                 }
             }}
    );
    std::array<ServiceLoop, filesQueueCount> loops;
    ServiceLoop &reading = loops[static_cast<size_t>(FilesQueue::Read)];
    FolderWatch watch{.loop = reading, .changed = [&] { files->refresh(); }};
    DragSource dragging(window->window(), {});
    FilesActions actions{
        .perform =
            [&](FilesQueue queue, std::function<void()> work, std::function<void()> done) {
                loops[static_cast<size_t>(queue)].perform([work = std::move(work), done = std::move(done)] {
                    work();
                    performOnMainThread(done);
                });
            },
        .post = performOnMainThread,
        .watch = [&](
                     const std::vector<std::string> &uris
                 ) { reading.perform([&watch, uris] { watch.watch(uris); }); },
        .copy = copy,
        .copied = copied,
        .copyText = [](const std::string &text) { SDL_SetClipboardText(text.c_str()); },
        .showDrive = [&](const std::string &drive) { drives.show(drive); },
        .ejectDrive = [&](const std::string &drive) { drives.eject(drive); },
        .keep =
            [](const FilesLook &look) {
                keep(
                    {{wayName, static_cast<int64_t>(look.way)},
                     {hiddenName, look.showsHidden},
                     {pathName, !look.showsPath},
                     {orderName, static_cast<int64_t>(look.order)},
                     {descendingName, !look.isAscending}}
                );
            },
        .openWindow =
            [&files, request](const std::string &uri) {
                // There is one to choose in.
                request ? files->go(uri) : openOwnWindow(uri.c_str());
            },
        .openInfo = [](const std::string &uri) { openOwnWindow(infoWord, uri.c_str()); },
        .dragOut =
            [&](const std::vector<std::string> &uris, std::shared_ptr<const morphglass::Image> picture) {
                if (dragging.begin({.uris = uris}, picture)) {
                    // The compositor has the pointer from now on, and no one tells SDL that it was let go of.
                    performOnMainThread([&host] { host->windowScene()->cancelAllPointers(); });
                }
            },
        .isCopying = [] { return (SDL_GetModState() & SDL_KMOD_CTRL) != 0; },
        .close = [&] { host->close(); },
        .request = request ? std::optional(*request) : std::nullopt,
        .answer =
            [&](FileAnswer chosen) {
                *answer = std::move(chosen);
                host->close();
            }
    };
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] {
        files = std::make_shared<FilesController>(std::move(actions), keptLook());
        root = FilesController::create(files);
        frame.emplace(
            window->window(),
            FilesController::leastSize,
            *root->view(),
            MenuController::formBackground(),
            [&files](auto point) { return files->isGrip(point); }
        );
        showBehindPlaces(*root, frame->isClear());
        frame->addButtons(*root->view());
        return root;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    const auto session =
        std::make_unique<SystemBus>(std::vector<SystemService *>{&appearance}, G_BUS_TYPE_SESSION);
    const auto system = std::make_unique<SystemBus>(std::vector<SystemService *>{&drives});
    for (ServiceLoop &loop : loops) {
        loop.start(
            [] { return true; },
            [&loop, &reading, &watch] {
                if (&loop == &reading) {
                    watch.stop();
                }
            }
        );
    }
    const Beginning beginning = beginningOf(folder);
    files->go(beginning.folder, beginning.file);
    if (!beginning.file.empty() && !request) {
        // Opened by another program, for which this is the one that extracts.
        g_autofree char *type = g_content_type_guess(beginning.file.c_str(), nullptr, 0, nullptr);
        if (isArchive(type)) {
            files->extract(beginning.file);
        }
    }
    host->run();
    // What is being copied is finished first, without a window that does not answer.
    SDL_HideWindow(window->window());
    for (ServiceLoop &loop : loops) {
        loop.stop();
    }
    return EXIT_SUCCESS;
}

int showFileInfo(const char *uri) {
    SDL_SetHint(SDL_HINT_APP_ID, filesIdentifier);
    const auto window = BareWindow::create(tr("Info"), 1, true, true);
    if (!window) {
        return EXIT_FAILURE;
    }
    std::shared_ptr<morphglass::SDLHost> host;
    std::shared_ptr<FileInfo> info;
    std::optional<WindowFrame> frame;
    AppearanceService appearance([&](const Appearance &now) {
        setAccent(now.accent);
        info->view()->setTintColor(accentColor());
        info->view()->window()->setOverrideUserInterfaceStyle(styleOf(now));
    });
    // What may take long is apart from what the user waits for.
    std::array<ServiceLoop, 3> loops;
    auto &[reading, drawing, adding] = loops;
    const auto perform = [](ServiceLoop &loop, std::function<void()> work, std::function<void()> done) {
        loop.perform([work = std::move(work), done = std::move(done)] {
            work();
            performOnMainThread(done);
        });
    };
    std::string place = uri;
    // The large one and the small one.
    std::array<std::shared_ptr<const morphglass::Image>, 2> looks;
    const std::function<void()> read = [&] {
        const auto details = std::make_shared<FileDetails>();
        perform(
            reading,
            [details, place] { *details = readDetails(place); },
            [&, details] {
                if (!details->problem.empty()) {
                    info->tell(tr("There is no information"), details->problem);
                    return;
                }
                const auto drawn = std::make_shared<decltype(looks)>();
                perform(
                    drawing,
                    [drawn, entry = details->entry] {
                        *drawn = {lookOf(entry, largeLook), lookOf(entry, smallLook)};
                    },
                    [&, drawn] {
                        looks = *drawn;
                        info->updateLook();
                    }
                );
                SDL_SetWindowTitle(window->window(), tr("%1 Info", {details->entry.name}).c_str());
                info->setDetails(std::move(*details));
            }
        );
    };
    const auto change = [&](std::function<std::string()> work, const char *title) {
        const auto problem = std::make_shared<std::string>();
        perform(
            reading,
            [problem, work = std::move(work)] { *problem = work(); },
            [&, problem, title] {
                if (!problem->empty()) {
                    info->tell(title, *problem);
                }
                read();
            }
        );
    };
    FileInfo::Actions actions{
        .setTags =
            [&](const std::vector<std::string> &tags) {
                change([place, tags] { return setTags(place, tags); }, tr("Not everything has the tag"));
            },
        .setProgram =
            [&](const std::string &program) {
                change(
                    [place, program] { return setUsualProgram(readDetails(place).entry.type, program); },
                    tr("It stays with the one before")
                );
            },
        .rename =
            [&](const std::string &name) {
                const auto outcome = std::make_shared<FileOutcome>();
                perform(
                    reading,
                    [outcome, place, name] { *outcome = renameFile(place, name); },
                    [&, outcome] {
                        if (outcome->problem.empty()) {
                            place = outcome->change.places.front().to;
                        } else {
                            info->tell(tr("It keeps its name"), outcome->problem);
                        }
                        read();
                    }
                );
            },
        .setComment =
            [&](const std::string &comment) {
                change(
                    [place, comment] { return setComment(place, comment); }, tr("The comment is not kept")
                );
            },
        .resize =
            [&](double height) {
                // It is of this size and no other, so the compositors that put windows side by side leave it.
                const int width = static_cast<int>(FileInfo::width);
                SDL_SetWindowMinimumSize(window->window(), width, static_cast<int>(height));
                SDL_SetWindowMaximumSize(window->window(), width, static_cast<int>(height));
                SDL_SetWindowSize(window->window(), width, static_cast<int>(height));
            },
        .close = [&] { host->close(); }
    };
    const lightmorph::Size size{FileInfo::width, 520};
    SDL_SetWindowSize(window->window(), static_cast<int>(size.width), static_cast<int>(size.height));
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] {
        info = std::make_shared<FileInfo>(
            std::move(actions),
            FilePreview::Handlers{
                .load =
                    [&](const FileEntry &entry, auto done) {
                        const auto content = std::make_shared<FilePreview::Content>();
                        perform(
                            drawing,
                            [content, entry] {
                                *content = entry.isFolder ? *content : FilePreview::read(entry);
                            },
                            [content, done = std::move(done)] { done(std::move(*content)); }
                        );
                    },
                .look = [&](const FileEntry &, bool isSmall) { return looks[isSmall ? 1 : 0]; }
            }
        );
        frame.emplace(
            window->window(),
            size,
            *info->view(),
            windowContent(),
            [&](auto point) { return info->isGrip(point); },
            true
        );
        frame->addButtons(*info->view(), morphglass::WindowButtons::besideTitle, false);
        return info;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    const auto session =
        std::make_unique<SystemBus>(std::vector<SystemService *>{&appearance}, G_BUS_TYPE_SESSION);
    for (ServiceLoop &loop : loops) {
        loop.start([] { return true; }, [] {});
    }
    read();
    const auto programs = std::make_shared<std::vector<FileProgram>>();
    const auto measure = std::make_shared<std::optional<FileMeasure>>();
    FileTask task;
    perform(
        adding,
        [&task, programs, measure, place] {
            const auto entry = readDetails(place).entry;
            if (entry.isFolder) {
                *measure = measureFiles({place}, task);
            } else {
                *programs = programsFor(entry.type);
            }
        },
        [&, programs, measure] {
            if (*measure) {
                info->setMeasure(**measure);
            } else {
                info->setPrograms(std::move(*programs));
            }
        }
    );
    host->run();
    SDL_HideWindow(window->window());
    task.cancel();
    for (ServiceLoop &loop : loops) {
        loop.stop();
    }
    return EXIT_SUCCESS;
}

} // namespace dewmorph
