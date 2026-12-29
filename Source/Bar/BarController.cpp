//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Bar/BarController.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include <cstdio>

namespace dewmorph {
namespace {

constexpr double tallestScreen = 10000;
// The compositor has a frame without what is gone from the panel by then.
constexpr double laterDelay = 0.1;
// With the thumbnail and its shadow, at most.
constexpr double thumbnailRoom = 240;

} // namespace

void BarController::viewDidLoad() {
    ViewController::viewDidLoad();
    banners_ =
        BannersView::create(statusActions_.notifications, room_.picture, height, [this] { tellMoved(); });
    view()->addSubview(banners_);
    island_ = IslandView::create([this] { layoutIsland(); }, setVolume_, media_);
    view()->addSubview(island_);
    // A menu asks for the picture before it opens, and the panel is tall until it is gone.
    StatusBar::Room room = room_;
    room.picture = [this](lightmorph::Rect part) {
        const auto picture = banners_->cleared(room_.picture(part), part.origin);
        banners_->setHeld(true);
        return picture;
    };
    room.grow = [this](bool isTall) {
        hasMenu_ = isTall;
        updateHeight();
        if (!isTall) {
            banners_->setHeld(false);
            if (const auto wanted = std::exchange(afterMenu_, nullptr)) {
                wanted();
            }
        }
    };
    room.showsNotifications = [this] { return banners_->takenRect().size.width > 0; };
    room.seen = [this] { banners_->skip(); };
    statusActions_.setDoNotDisturb = [this, keep = statusActions_.setDoNotDisturb](Quiet quiet) {
        setDoNotDisturb(quiet);
        keep(quiet);
    };
    statusActions_.takeScreenshot = [this] { hear("screenshot"); };
    statusActions_.showApplications = [this] { hear("applications"); };
    status_ = StatusBar::create(
        statusActions_, std::move(room), std::static_pointer_cast<ViewController>(shared_from_this())
    );
    view()->addSubview(status_);
    // The popovers have their own.
    const auto addKey = [this](morphglass::Key key, std::function<void()> handler) {
        addKeyCommand({.key = key, .modifiers = 0, .handler = std::move(handler)});
    };
    addKey(morphglass::Key::Escape, [this] {
        if (markup_) {
            markup_->cancel();
        } else if (capture_ && !capture_->isWaiting()) {
            capture_->cancel();
        } else if (launcher_ && launcher_->isIn()) {
            launcher_->cancel();
        } else {
            status_->open({});
        }
    });
    addKey(morphglass::Key::Return, [this] {
        if (markup_) {
            markup_->finish();
        } else if (capture_) {
            capture_->take();
        }
    });
    addKey(morphglass::Key::Space, [this] {
        if (capture_) {
            capture_->changeCross();
        }
    });
    for (const auto key : {morphglass::Key::Delete, morphglass::Key::ForwardDelete}) {
        addKey(key, [this] {
            if (markup_) {
                markup_->removeChosen();
            }
        });
    }
    const auto addDrawingKey = [this](uint32_t modifiers, void (MarkupView::*act)()) {
        addKeyCommand({.input = "z", .modifiers = modifiers, .handler = [this, act] {
                           if (markup_) {
                               (markup_.get()->*act)();
                           }
                       }});
    };
    addDrawingKey(morphglass::KeyCommand::Primary, &MarkupView::undo);
    addDrawingKey(morphglass::KeyCommand::Primary | morphglass::InputModifier::Shift, &MarkupView::redo);
}

void BarController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    layoutIsland();
    // It does not grow with the panel.
    banners_->setFrame({0, 0, view()->bounds().size.width, panelHeight});
    status_->setFrame({0, 0, view()->bounds().size.width, height});
    if (const auto &center = status_->notificationCenter()) {
        center->setFrame(view()->bounds());
    }
    // It waits for the panel to reach its corner.
    if (thumbnail_ && !isThumbnailLeaving_ && view()->bounds().size.height > panelHeight) {
        thumbnail_->enter(view()->bounds().size);
        tellMoved();
    }
    if (capture_ && view()->bounds().size.height > panelHeight) {
        capture_->enter(view()->bounds().size);
    }
    if (launcher_ && view()->bounds().size.height > panelHeight) {
        launcher_->enter(view()->bounds().size);
    }
    if (markup_ && view()->bounds().size.height > panelHeight) {
        markup_->enter(view()->bounds().size, markupOrigin_);
    }
}

void BarController::updateHeight() {
    room_.grow(hasMenu_ || thumbnail_ || capture_ || launcher_ || markup_);
}

void BarController::performLater(std::function<void()> work) {
    laterTimer_ = morphglass::Timer::create(laterDelay, false, [this, work = std::move(work)](auto &) {
        // It goes with its timer.
        const auto now = work;
        laterTimer_.reset();
        now();
    });
    view()->window()->eventDispatcher()->addTimer(laterTimer_);
}

void BarController::hear(const std::string &word) {
    if (word == "lock") {
        statusActions_.session(SessionAction::Lock);
        return;
    }
    // What is being drawn is not left for another thing.
    if (markup_) {
        return;
    }
    if (const bool browses = word == "applications"; browses || word == "search") {
        if (launcher_) {
            closeLauncher(true);
        } else if (hasMenu_) {
            afterMenu_ = [this, browses] { performLater([this, browses] { openLauncher(browses); }); };
            status_->open({});
        } else if (!capture_ && !laterTimer_) {
            openLauncher(browses);
        }
        return;
    }
    using Kind = CaptureView::Kind;
    const auto kind = word == "screenshot"        ? std::optional(Kind::Bar)
                      : word == "screenshot-part" ? std::optional(Kind::Cross)
                                                  : std::nullopt;
    // A key that repeats asks for it again before it is there.
    if (capture_ || laterTimer_ || !(kind || word == "screenshot-screen")) {
        return;
    }
    if (!kind) {
        // With the menu that is open, as on a Mac.
        take({}, false);
    } else if (hasMenu_) {
        afterMenu_ = [this, kind] { openCapture(*kind); };
        status_->open({});
    } else {
        closeLauncher(false);
        openCapture(*kind);
    }
}

void BarController::setApplications(std::vector<Application> applications) {
    applications_ = std::move(applications);
    if (launcher_) {
        launcher_->setApplications(applications_, recent_);
    }
}

void BarController::openLauncher(bool browses) {
    // With what the notifications hide, as for a menu.
    const lightmorph::Rect whole{0, 0, view()->bounds().size.width, tallestScreen};
    const auto picture = banners_->cleared(room_.picture(whole), whole.origin);
    banners_->setHeld(true);
    launcher_ = LauncherView::create(
        picture,
        view(),
        {.open =
             [this](const std::string &id) {
                 std::erase(recent_, id);
                 recent_.insert(recent_.begin(), id);
                 recent_.resize(std::min(recent_.size(), LauncherView::columns));
                 statusActions_.keepRecent(recent_);
                 // The windows have the keyboard again first, for the new one to take it.
                 closeLauncher(true);
                 statusActions_.openApplication(id);
             },
         .close = [this] { closeLauncher(true); }}
    );
    launcher_->setApplications(applications_, recent_);
    if (browses) {
        launcher_->browse();
    }
    view()->addSubview(launcher_);
    room_.capture(true);
    updateHeight();
    view()->setNeedsLayout();
}

void BarController::closeLauncher(bool isSlow) {
    if (!launcher_ || (isSlow && !launcher_->isIn())) {
        return;
    }
    room_.capture(false);
    const auto remove = [this, leaving = std::weak_ptr(launcher_)] {
        if (launcher_ && launcher_ == leaving.lock()) {
            launcher_->removeFromSuperview();
            launcher_.reset();
            banners_->setHeld(false);
            updateHeight();
        }
    };
    if (isSlow) {
        launcher_->leave(remove);
    } else {
        remove();
    }
}

void BarController::openCapture(CaptureView::Kind kind) {
    removeThumbnail(false);
    performLater([this, kind] {
        const auto &actions = statusActions_.capture;
        const lightmorph::Rect whole{0, 0, view()->bounds().size.width, tallestScreen};
        capture_ = CaptureView::create(
            kind,
            captureOptions_,
            actions,
            actions.record && !isRecording_,
            status_->audio().inputs,
            kind == CaptureView::Kind::Bar ? room_.picture(whole) : nullptr,
            std::static_pointer_cast<ViewController>(shared_from_this()),
            {.changed =
                 [this](const CaptureOptions &options) {
                     captureOptions_ = options;
                     statusActions_.capture.keep(options);
                 },
             .chooseFolder =
                 [this] {
                     closeCapture();
                     statusActions_.capture.chooseFolder([this](const std::filesystem::path &folder) {
                         if (!folder.empty()) {
                             captureOptions_.folder = folder;
                             captureOptions_.goesToClipboard = false;
                             statusActions_.capture.keep(captureOptions_);
                         }
                         hear("screenshot");
                     });
                 },
             .end =
                 [this](const std::optional<CaptureTarget> &target) {
                     const bool records = capture_->options().records;
                     closeCapture();
                     if (target) {
                         take(*target, records);
                     }
                 },
             .moved =
                 [this] {
                     // The rest of the screen is the user's again, for what is going to be taken.
                     if (!hasMenu_) {
                         room_.capture(false);
                     }
                     tellMoved();
                 }}
        );
        view()->addSubview(capture_);
        room_.capture(true);
        updateHeight();
        view()->setNeedsLayout();
    });
}

void BarController::closeCapture() {
    // A menu that was opened while it waited has them.
    if (!hasMenu_) {
        room_.capture(false);
    }
    statusActions_.capture.point(Pointer::Arrow);
    capture_->removeFromSuperview();
    capture_.reset();
    updateHeight();
    tellMoved();
}

void BarController::take(const CaptureTarget &target, bool records) {
    removeThumbnail(false);
    performLater([this, target, records] {
        const auto &actions = statusActions_.capture;
        if (records) {
            isRecording_ = true;
            status_->setRecording(true);
            actions.record(target, captureOptions_, [this](const auto &file, const auto &thumbnail) {
                isRecording_ = false;
                status_->setRecording(false);
                showThumbnail(file, thumbnail);
            });
            return;
        }
        const auto picture = actions.picture(target, captureOptions_.showsPointer);
        if (!picture) {
            std::fprintf(stderr, "Dewmorph: the compositor gives no picture of the screen\n");
            return;
        }
        const bool isWindow = target.mode == CaptureMode::Window;
        actions.save(
            {.picture = picture,
             .cornerRadius = isWindow ? std::optional(target.cornerRadius) : std::nullopt,
             .hasShadow = isWindow && target.hasShadow,
             .folder = captureOptions_.folder,
             .goesToClipboard = captureOptions_.goesToClipboard},
            [this](const auto &file, const auto &thumbnail) { showThumbnail(file, thumbnail); }
        );
    });
}

// shortcut: a menu that opens while the thumbnail is there has it behind its glass, in that corner; clear it
// from the picture as the notifications are if one ever reaches there.
void BarController::showThumbnail(
    const std::filesystem::path &file, const std::shared_ptr<const morphglass::Image> &thumbnail
) {
    if (!thumbnail) {
        removeThumbnail(true);
        return;
    }
    removeThumbnail(false);
    if (!captureOptions_.showsThumbnail || capture_) {
        return;
    }
    const auto &actions = statusActions_.capture;
    const bool canDraw = file.extension() == ".png";
    if (canDraw) {
        const lightmorph::Rect edge{
            view()->bounds().size.width - thumbnailRoom, 0, thumbnailRoom, tallestScreen
        };
        behindThumbnail_ = banners_->cleared(room_.picture(edge), edge.origin);
    }
    std::vector<ThumbnailView::Tool> tools;
    // One that was only copied is nowhere.
    if (!file.empty()) {
        if (canDraw) {
            tools.push_back({"pencil", "Edit", [this, file] { openMarkup(file); }});
        }
        tools.push_back({"folder", "Show in Folder", [show = actions.showInFolder, file] { show(file); }});
        tools.push_back({"trash", "Delete", [remove = actions.remove, file] { remove(file); }});
    }
    thumbnail_ = ThumbnailView::create(
        thumbnail,
        [this, file, canDraw] {
            if (canDraw) {
                openMarkup(file);
            } else if (!file.empty()) {
                statusActions_.capture.open(file);
            }
        },
        tools,
        [this] { removeThumbnail(true); }
    );
    view()->addSubview(thumbnail_);
    updateHeight();
    view()->setNeedsLayout();
}

void BarController::openMarkup(const std::filesystem::path &file) {
    isMarkupComing_ = true;
    const double scale = view()->traitCollection().displayScale;
    statusActions_.capture.load(file, scale, [this, file](const auto &picture) {
        isMarkupComing_ = false;
        // Something else may be open by now.
        if (!picture || hasMenu_ || capture_ || launcher_ || markup_ || laterTimer_) {
            removeThumbnail(true);
            return;
        }
        const lightmorph::Rect whole{0, 0, view()->bounds().size.width, tallestScreen};
        const auto screen = banners_->cleared(room_.picture(whole), whole.origin);
        banners_->setHeld(true);
        markup_ = MarkupView::create(
            picture,
            screen,
            behindThumbnail_,
            std::static_pointer_cast<ViewController>(shared_from_this()),
            {.point = statusActions_.capture.point,
             .done =
                 [this, file, picture](Markup markup) {
                     closeMarkup();
                     if (markup != Markup{}) {
                         statusActions_.capture.draw(file, picture, std::move(markup));
                     }
                 },
             .remove =
                 [this, file] {
                     closeMarkup();
                     statusActions_.capture.remove(file);
                 },
             .close = [this] { closeMarkup(); },
             .share = [this, file, picture](
                          Markup markup, Sharing sharing
                      ) { statusActions_.capture.share(file, picture, std::move(markup), sharing); },
             .canMail = statusActions_.capture.canMail,
             .signatures = statusActions_.capture.signatures,
             .keepSignatures = statusActions_.capture.keepSignatures}
        );
        markupOrigin_ = thumbnail_ ? thumbnail_->takenRect() : lightmorph::Rect{};
        view()->addSubview(markup_);
        removeThumbnail(false);
        room_.capture(true);
        updateHeight();
        view()->setNeedsLayout();
    });
}

void BarController::closeMarkup() {
    room_.capture(false);
    markup_->leave([this, leaving = std::weak_ptr(markup_)] {
        if (markup_ && markup_ == leaving.lock()) {
            markup_->removeFromSuperview();
            markup_.reset();
            banners_->setHeld(false);
            updateHeight();
        }
    });
}

void BarController::removeThumbnail(bool isSlow) {
    if (!thumbnail_ || (isSlow && isMarkupComing_)) {
        return;
    }
    if (isSlow) {
        isThumbnailLeaving_ = true;
        thumbnail_->leave([this, leaving = std::weak_ptr(thumbnail_)] {
            if (thumbnail_ == leaving.lock()) {
                removeThumbnail(false);
            }
        });
        return;
    }
    isThumbnailLeaving_ = false;
    behindThumbnail_.reset();
    thumbnail_->removeFromSuperview();
    thumbnail_.reset();
    updateHeight();
    tellMoved();
}

void BarController::setDoNotDisturb(const Quiet &quiet) {
    banners_->setQuiet(quiet.has_value());
    status_->setDoNotDisturb(quiet);
}

void BarController::layoutIsland() {
    // It opens downward, from where it rests in the middle of the bar.
    static constexpr double top = 4;
    static_assert(top + IslandView::largestSize.height <= panelHeight);
    const lightmorph::Size size = island_->size();
    const lightmorph::Rect frame{
        (view()->bounds().size.width - size.width) / 2, top, size.width, size.height
    };
    island_->setFrame(frame);
    islandFrame_ = frame;
    tellMoved();
}

void BarController::tellMoved() const {
    moved_(
        {islandFrame_,
         banners_->takenRect(),
         thumbnail_ ? thumbnail_->takenRect() : lightmorph::Rect{},
         capture_ ? capture_->takenRect() : lightmorph::Rect{}}
    );
}

} // namespace dewmorph
