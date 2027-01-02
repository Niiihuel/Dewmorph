//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Wallpaper/DesktopWallpaper.h"
#include "Appearance/AppearanceService.h"
#include "Images/ImageFile.h"
#include "Morphglass/Controllers/ViewController.h"
#include "MorphglassSDLHost.h"
#include "Wallpaper/WallpaperView.h"
#include "Windows/LayerWindow.h"
#include <cstdio>
#include <cstdlib>
#include <format>
#include <iostream>
#include <sstream>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace dewmorph {
namespace {
using namespace morphglass;

// In seconds.
constexpr double comingTime = 0.8;
// How much larger one comes, of its size.
constexpr double comingScale = 1.05;
// One that falls as it starts would take all of the processor.
constexpr unsigned restartDelay = 5000;

// The first one comes little by little.
constexpr const char *showWord = "show";
constexpr const char *putWord = "put";
constexpr const char *prepareWord = "prepare";
constexpr const char *playWord = "play";
constexpr const char *pauseWord = "pause";

// The wallpaper that there is, and the next one as it comes over it.
class DesktopView final : public View {
    public:
    void
    show(const std::shared_ptr<const Image> &picture, const std::filesystem::path &video, bool isAtOnce) {
        // The one that was still coming is under this one.
        finish();
        next_ = WallpaperView::create(picture, playerOf(video));
        addSubview(next_);
        start_.reset();
        if (!now_ || isAtOnce) {
            finish();
        } else {
            come(0);
            setNeedsAnimationUpdate();
        }
    }

    void setPlaying(bool isPlaying) {
        isPlaying_ = isPlaying;
        if (now_) {
            isPlaying ? now_->play() : now_->pause();
        }
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        if (now_) {
            now_->setFrame(bounds());
        }
    }

    bool advanceAnimations(double timestamp) override {
        const bool pending = View::advanceAnimations(timestamp);
        if (!next_) {
            return pending;
        }
        start_ = start_.value_or(timestamp);
        const double passed = (timestamp - *start_) / comingTime;
        if (passed >= 1) {
            finish();
            return pending;
        }
        come(passed);
        return true;
    }

    private:
    void come(double passed) {
        static const auto curve = AnimationOptions().withTimingCurve({0.3, 0.9, 0.25, 1});
        const double part = curve.progress(passed);
        const auto size = bounds().size;
        const double scale =
            traitCollection().accessibilityReduceMotion ? 1 : std::lerp(comingScale, 1, part);
        next_->setAlpha(part);
        next_->setFrame(
            {size.width * (1 - scale) / 2,
             size.height * (1 - scale) / 2,
             size.width * scale,
             size.height * scale}
        );
    }

    void finish() {
        if (!next_) {
            return;
        }
        if (now_) {
            now_->removeFromSuperview();
        }
        now_ = std::exchange(next_, nullptr);
        now_->setAlpha(1);
        now_->setFrame(bounds());
        setPlaying(isPlaying_);
    }

    std::shared_ptr<WallpaperView> now_;
    std::shared_ptr<WallpaperView> next_;
    bool isPlaying_ = true;
    std::optional<double> start_;
};

// The pictures are read here, for what moves not to stop meanwhile.
void listen(const std::shared_ptr<DesktopView> &view) {
    std::filesystem::path ready;
    std::shared_ptr<const Image> picture;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string word;
        words >> word;
        if (word == playWord || word == pauseWord) {
            performOnMainThread([view, plays = word == playWord] { view->setPlaying(plays); });
            continue;
        }
        std::string file;
        std::getline(words >> std::ws, file);
        if (file != ready) {
            ready = file;
            picture = loadImage(ready);
        }
        if (word != prepareWord && picture) {
            performOnMainThread([view, picture, video = videoOf(ready), isAtOnce = word == putWord] {
                view->show(picture, video, isAtOnce);
            });
            // It is not kept twice.
            ready.clear();
            picture.reset();
        }
    }
}

} // namespace

int drawWallpaper(const std::string &screen) {
    const auto window = LayerWindow::create("dewmorph-wallpaper", LayerWindow::Place::Desktop, screen, 1);
    if (!window) {
        return EXIT_FAILURE;
    }
    const auto view = std::make_shared<DesktopView>();
    SDLHost::Options options;
    options.window = window->window();
    options.pipelines = SDLHost::Pipelines::OnDemand;
    const auto host = SDLHost::create(options, [&] {
        const auto controller = std::make_shared<ViewController>();
        controller->setView(view);
        return controller;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    std::thread([view, host] {
        listen(view);
        performOnMainThread([host] { host->close(); });
    }).detach();
    host->run();
    // Without waiting for the thread, which may be reading.
    std::_Exit(EXIT_SUCCESS);
}

WallpaperService::WallpaperService(std::string screen) : screen_(std::move(screen)) {
    loop_.start(
        [this] {
            chosen_ = chosenWallpaper();
            if (!chosen_.empty()) {
                start();
            }
            return true;
        },
        [this] { hangUp(); }
    );
}

WallpaperService::~WallpaperService() {
    loop_.stop();
}

void WallpaperService::find(WallpaperActions::Found found) {
    loop_.perform([this, found = std::move(found)] {
        auto all = allWallpapers();
        loadSmall(all, std::filesystem::path(g_get_user_cache_dir()) / "dewmorph" / "wallpapers");
        performOnMainThread([found, all = std::move(all), chosen = chosen_] { found(all, chosen); });
    });
}

void WallpaperService::prepare(const std::filesystem::path &file) {
    loop_.perform([this, file] { say(std::format("{} {}", prepareWord, file.string())); });
}

void WallpaperService::load(const std::filesystem::path &file, double side, WallpaperActions::Loaded loaded) {
    loop_.perform([file, side, loaded = std::move(loaded)] {
        const auto whole = loadImage(file);
        performOnMainThread([loaded, picture = whole ? shrunk(whole, side) : nullptr] { loaded(picture); });
    });
}

void WallpaperService::show(const std::filesystem::path &file) {
    loop_.perform([this, file] {
        say(std::format("{} {}", putWord, file.string()));
        chosen_ = file;
        chooseWallpaper(file);
    });
}

void WallpaperService::follow(const std::filesystem::path &file) {
    loop_.perform([this, file] {
        if (file.empty() || file == chosen_) {
            return;
        }
        chosen_ = file;
        if (program_) {
            say(std::format("{} {}", showWord, file.string()));
        } else {
            start();
        }
    });
}

void WallpaperService::end() {
    loop_.perform([this] {
        if (chosen_.empty()) {
            hangUp();
        }
    });
}

void WallpaperService::setPlaying(bool isPlaying) {
    loop_.perform([this, isPlaying] {
        if (std::exchange(isPlaying_, isPlaying) != isPlaying && program_) {
            say(isPlaying ? playWord : pauseWord);
        }
    });
}

void WallpaperService::say(const std::string &line) {
    if (!program_) {
        start();
    }
    const std::string whole = line + "\n";
    // It may have ended, which is told apart: a pipe would end this too.
    (void)send(line_, whole.data(), whole.size(), MSG_NOSIGNAL);
}

void WallpaperService::start() {
    int ends[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends) != 0) {
        return;
    }
    line_ = ends[0];
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE);
    g_subprocess_launcher_take_stdin_fd(launcher, ends[1]);
    program_ = g_subprocess_launcher_spawn(
        launcher, &error, "/proc/self/exe", "wallpaper", screen_.c_str(), nullptr
    );
    if (!program_) {
        std::fprintf(stderr, "Dewmorph: the wallpaper cannot be drawn: %s\n", error->message);
        hangUp();
        return;
    }
    g_subprocess_wait_async(
        program_,
        nullptr,
        [](GObject *program, GAsyncResult *, gpointer data) {
            auto *self = static_cast<WallpaperService *>(data);
            // Not one that was told to end.
            if (G_SUBPROCESS(program) == self->program_) {
                self->hangUp();
                self->loop_.perform(
                    [self] {
                        if (!self->program_ && !self->chosen_.empty()) {
                            self->start();
                        }
                    },
                    restartDelay
                );
            }
        },
        this
    );
    say(isPlaying_ ? playWord : pauseWord);
    if (!chosen_.empty()) {
        say(std::format("{} {}", showWord, chosen_.string()));
    }
}

void WallpaperService::hangUp() {
    g_clear_object(&program_);
    if (line_ >= 0) {
        close(std::exchange(line_, -1));
    }
}

} // namespace dewmorph
