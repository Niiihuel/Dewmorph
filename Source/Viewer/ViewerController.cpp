//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Viewer/ViewerController.h"
#include "Files/FileInfo.h"
#include "Files/FilesParts.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;
using lightmorph::Size;

constexpr double zoomStep = 1.25;
constexpr double barHeight = 52;
constexpr double sideWidth = 205;
// A line is under the bar, over what scrolls.
constexpr double lineHeight = 0.5;
// How high a picture of a folder is for its width, where they are small.
constexpr double pictureShare = 0.75;
constexpr double paperWidth = 860;
constexpr double screenShare = 0.85;

// The least that a picture is seen before the next, whatever it says.
constexpr double leastDelay = 0.02;

std::shared_ptr<const Image> barImage(const char *name) {
    return Image::systemNamed(
        name, ImageSymbolConfiguration::withPointSize(barSymbolSize, ImageSymbolWeight::Medium)
    );
}

std::string nameOf(const std::string &file) {
    return std::filesystem::path(file).filename();
}

} // namespace

Size ViewerController::windowSize(const Document *document, Size screen, double density) {
    const Size room{screen.width * screenShare, screen.height * screenShare};
    if (!document || !document->isPicture()) {
        return {std::min(room.width, paperWidth + sideWidth), room.height};
    }
    const Size pixels = document->pages()[0];
    const Size size{pixels.width / density, pixels.height / density};
    const double scale = std::min({1.0, room.width / size.width, (room.height - barHeight) / size.height});
    return {
        std::max(leastSize.width, std::round(size.width * scale)),
        std::max(leastSize.height, std::round(size.height * scale) + barHeight)
    };
}

ViewerController::ViewerController(
    std::vector<std::string> files, size_t file, OpenedDocument first, ViewerActions actions
)
    : files_(std::move(files)), file_(file), first_(std::move(first)), actions_(std::move(actions)) {}

ViewerController::~ViewerController() {
    *isOpen_ = false;
    *isFinding_ = false;
}

std::shared_ptr<SplitViewController>
ViewerController::create(const std::shared_ptr<ViewerController> &viewer) {
    const auto window = std::make_shared<SplitViewController>();
    auto *self = viewer.get();
    self->window_ = window;
    self->thumbnails_ = ThumbnailsView::create(
        {.draw =
             [self](size_t index, const auto &done) {
                 const auto picture = std::make_shared<std::shared_ptr<const Image>>();
                 const auto finish = [picture, done] { done(*picture); };
                 if (self->document_ && !self->document_->isPicture()) {
                     const Size page = self->document_->pages()[index];
                     const double scale = 2 * ThumbnailsView::side /
                                          std::max(page.width, page.height / ThumbnailsView::mostShare);
                     self->actions_.perform(
                         ViewerQueue::Document,
                         [picture, document = self->document_, index, scale] {
                             *picture = document->draw(index, scale, 0);
                         },
                         finish,
                         0
                     );
                     return;
                 }
                 self->actions_.perform(
                     ViewerQueue::Thumbnails,
                     [picture, file = self->files_[index]] {
                         if (const auto opened = openDocument(file).document) {
                             *picture = shrunk(opened->draw(0, 1, 0), 2 * ThumbnailsView::side);
                         }
                     },
                     finish,
                     0
                 );
             },
         .name =
             [self](size_t index) {
                 return self->document_ && !self->document_->isPicture() ? std::to_string(index + 1)
                                                                         : nameOf(self->files_[index]);
             },
         .open =
             [self](size_t index) {
                 if (self->document_ && !self->document_->isPicture()) {
                     self->sheets_->go({index, {}});
                 } else {
                     self->open(index);
                 }
             }}
    );
    setColumns(window, self->thumbnails_, self->thumbnails_->scroll(), viewer, [self] {
        return self->viewMenu();
    });
    window->setColumnWidth(
        {.minimum = 150, .preferred = sideWidth, .maximum = 320}, SplitViewController::Column::Primary
    );
    window->setPreferredDisplayMode(SplitViewController::DisplayMode::SecondaryOnly);
    self->addKeys(*window);
    return window;
}

void ViewerController::viewDidLoad() {
    ViewController::viewDidLoad();
    sheets_ = SheetsView::create(
        {.draw =
             [this](size_t page, double scale, int turns, const auto &isWanted, const auto &done) {
                 const auto picture = std::make_shared<std::shared_ptr<const Image>>();
                 actions_.perform(
                     ViewerQueue::Document,
                     [=, document = document_] {
                         if (*isWanted) {
                             *picture = document->draw(page, scale, turns);
                         }
                     },
                     [picture, done] { done(*picture); },
                     0
                 );
             },
         .select = [this](Spot from, Spot to, Document::Unit unit) { select(from, to, unit); },
         .press = [this](Spot spot) { press(spot); },
         .move =
             [this] {
                 updateTitle();
                 updateButtons();
             }}
    );
    ground_ = ContentSheet::create();
    ground_->setBar(0);
    view()->addSubview(ground_);
    ground_->addSubview(sheets_);
    line_ = std::make_shared<View>();
    line_->setBackgroundColor(windowLine());
    ground_->addSubview(line_);

    const auto item = [](const char *title, const char *symbol, std::function<void()> act) {
        auto made = std::make_shared<BarButtonItem>(title, std::move(act));
        made->setImage(barImage(symbol));
        return made;
    };
    bar_.emplace(*this, window_.lock(), ContentBar::Groups{}, [this] { return viewMenu(); });
    smaller_ = item(tr("Zoom Out"), "minus.magnifyingglass", [this] {
        sheets_->setZoom(sheets_->zoom() / zoomStep);
    });
    actual_ = item(tr("Actual Size"), "1.magnifyingglass", [this] { sheets_->setZoom(1); });
    larger_ =
        item(tr("Zoom In"), "plus.magnifyingglass", [this] { sheets_->setZoom(sheets_->zoom() * zoomStep); });
    turn_ = item(tr("Rotate"), "rotate.left", [this] { sheets_->turn(); });
    markup_ = item(tr("Markup"), "pencil.tip.circle", [this] { openInMarkup(file()); });
    info_ = item(tr("Info"), "info.letter", [this] { showInfo(); });
    share_ = item(tr("Share"), "square.and.arrow.up", {});
    share_->setMenu(shareMenu());
    navigationItem()->setTrailingItemGroups(
        {std::make_shared<BarButtonItemGroup>(std::vector{smaller_, actual_, larger_}),
         std::make_shared<BarButtonItemGroup>(std::vector{turn_}),
         std::make_shared<BarButtonItemGroup>(std::vector{markup_}),
         std::make_shared<BarButtonItemGroup>(std::vector{info_, share_})}
    );
    search_ = SearchController::create();
    search_->setSearchResultsUpdater(std::static_pointer_cast<ViewerController>(shared_from_this()));
    search_->setHidesNavigationBarDuringPresentation(false);
    search_->searchBar()->setPlaceholder(tr("Search"));
    show(std::move(first_));
}

void ViewerController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    bar_->update();
    ground_->place(*view());
    sheets_->setFrame(ground_->bounds());
    line_->setFrame({0, 0, ground_->bounds().size.width, lineHeight});
    divide(*smaller_);
    divide(*actual_);
}

std::shared_ptr<Menu> ViewerController::viewMenu() {
    const auto action = [](const char *title, std::function<void()> act) {
        return Action::create(title, [act = std::move(act)](Action &) { act(); });
    };
    return Menu::create(
        {action(tr("Sidebar"), [this] { togglePlaces(*window_.lock()); }),
         action(tr("Zoom to Fit"), [this] { sheets_->fit(); }),
         action(tr("Actual Size"), [this] { sheets_->setZoom(1); }),
         action(tr("Full Screen"), actions_.fillScreen)}
    );
}

std::shared_ptr<Menu> ViewerController::shareMenu() {
    std::vector<std::shared_ptr<MenuElement>> all;
    if (canMail()) {
        all.push_back(Action::create(tr("Mail"), barImage("envelope"), "", [this](Action &) {
            mail({std::filesystem::absolute(file()).string()});
        }));
    }
    all.push_back(Action::create(tr("Show in Files"), barImage("folder"), "", [this](Action &) {
        showInFolder(std::filesystem::absolute(file()).string());
    }));
    return Menu::create(std::move(all));
}

bool ViewerController::isGrip(Point point) const {
    return isGripOfColumns(*window_.lock(), point);
}

// MARK: Documents

void ViewerController::show(OpenedDocument opened) {
    *isOpen_ = false;
    *isFinding_ = false;
    isOpen_ = std::make_shared<std::atomic<bool>>(true);
    const bool wasPicture = document_ && document_->isPicture();
    document_ = std::move(opened.document);
    selected_.clear();
    searched_.clear();
    found_.clear();
    current_ = 0;
    actions_.rename(nameOf(file()));
    const bool isPicture = document_ && document_->isPicture();
    sheets_->show(document_ ? document_->pages() : std::vector<Size>{}, isPicture);
    // The small ones of a folder stay from one picture to the next.
    if (!isPicture || !wasPicture) {
        if (isPicture || !document_) {
            thumbnails_->setCount(files_.size(), pictureShare);
        } else {
            const Size page = document_->pages().empty() ? Size{1, 1} : document_->pages().front();
            thumbnails_->setCount(document_->pages().size(), page.height / std::max(1.0, page.width));
        }
    }
    thumbnails_->select(isPicture || !document_ ? file_ : 0);
    navigationItem()->setSearchController(document_ && !isPicture ? search_ : nullptr);
    navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::IntegratedButton);
    navigationItem()->setSearchBarPlacementAllowsToolbarIntegration(false);
    // Those of a folder are as the user left them.
    if (!isPicture) {
        setShowsThumbnails(document_ && document_->pages().size() > 1);
    }
    updateTitle();
    updateButtons();
    needsPassword_ = opened.needsPassword;
    problem_ = std::move(opened.problem);
    if (isPicture) {
        animate(document_->delay());
    } else if (!document_) {
        // Once the window is seen, since it is told over it.
        actions_.perform(
            ViewerQueue::Document,
            [] {},
            [this, isWanted = isOpen_] {
                if (*isWanted) {
                    showProblem();
                }
            },
            0
        );
    }
}

void ViewerController::showProblem() {
    if (needsPassword_) {
        askForPassword(false);
    } else {
        tell("“" + nameOf(file()) + tr("” cannot be opened"), problem_);
    }
}

void ViewerController::open(size_t index) {
    if (index >= files_.size() || index == file_) {
        return;
    }
    file_ = index;
    *isOpen_ = false;
    isOpen_ = std::make_shared<std::atomic<bool>>(true);
    const auto opened = std::make_shared<OpenedDocument>();
    actions_.perform(
        ViewerQueue::Document,
        // Those that were gone past with a key that was held are not read.
        [opened, isWanted = isOpen_, file = files_[index]] {
            if (*isWanted) {
                *opened = openDocument(file);
            }
        },
        [this, opened, isWanted = isOpen_] {
            if (*isWanted) {
                show(std::move(*opened));
            }
        },
        0
    );
}

void ViewerController::askForPassword(bool isWrong) {
    const auto alert = AlertController::create(
        "“" + nameOf(file()) + tr("” needs a password"), isWrong ? tr("That is not the password.") : ""
    );
    const auto field = alert->addTextField([](const std::shared_ptr<TextField> &field) {
        field->setPlaceholder(tr("Password"));
        field->setSecureTextEntry(true);
    });
    const auto open =
        AlertAction::create(tr("Open"), AlertAction::Style::Default, [this, field](AlertAction &) {
            const auto opened = std::make_shared<OpenedDocument>();
            actions_.perform(
                ViewerQueue::Document,
                [opened, file = file(), password = field->text()] { *opened = openDocument(file, password); },
                [this, opened, isWanted = isOpen_] {
                    if (!*isWanted) {
                        return;
                    }
                    if (opened->needsPassword) {
                        askForPassword(true);
                    } else {
                        show(std::move(*opened));
                    }
                },
                0
            );
        });
    alert->addAction(open);
    alert->setPreferredAction(open);
    alert->addAction(AlertAction::create(tr("Cancel"), AlertAction::Style::Cancel, [this](AlertAction &) {
        actions_.close();
    }));
    present(alert);
}

void ViewerController::tell(const std::string &title, const std::string &problem) {
    const auto alert = AlertController::create(title, problem);
    const auto okay = AlertAction::create("OK", AlertAction::Style::Cancel);
    alert->addAction(okay);
    alert->setPreferredAction(okay);
    present(alert);
}

void ViewerController::animate(double delay) {
    if (delay <= 0) {
        return;
    }

    struct Next {
        std::shared_ptr<const Image> image;
        double delay = 0;
    };

    const auto next = std::make_shared<Next>();
    // shortcut: the time that it takes to read each one is added to its own; take it off when one looks slow.
    actions_.perform(
        ViewerQueue::Document,
        [next, document = document_, isWanted = isOpen_, turns = sheets_->turns()] {
            if (*isWanted) {
                document->advance();
                *next = {document->draw(0, 1, turns), document->delay()};
            }
        },
        [this, next, isWanted = isOpen_, turns = sheets_->turns()] {
            if (*isWanted) {
                if (turns == sheets_->turns()) {
                    sheets_->setPicture(next->image);
                }
                animate(next->delay);
            }
        },
        static_cast<unsigned>(std::max(leastDelay, delay) * 1000)
    );
}

// MARK: The bar

void ViewerController::setShowsThumbnails(bool shows) {
    if (const auto window = window_.lock()) {
        window->setPreferredDisplayMode(
            shows ? SplitViewController::DisplayMode::OneBesideSecondary
                  : SplitViewController::DisplayMode::SecondaryOnly,
            view()->window() != nullptr
        );
    }
}

void ViewerController::updateTitle() {
    std::string about;
    if (!document_ || document_->isPicture()) {
        // Only its name, as in a Mac.
    } else if (!searched_.empty()) {
        about = found_.empty() ? (*isFinding_ ? tr("Searching…") : tr("Not found"))
                               : tr("Match ") + std::to_string(current_ + 1) + tr(" of ") +
                                     std::to_string(found_.size());
    } else {
        about = tr("Page ") + std::to_string(sheets_->page() + 1) + tr(" of ") +
                std::to_string(document_->pages().size());
    }
    bar_->setTitle(nameOf(file()), about);
    if (document_ && !document_->isPicture()) {
        thumbnails_->select(sheets_->page());
    }
}

void ViewerController::updateButtons() {
    const bool isThere = document_ != nullptr;
    smaller_->setEnabled(isThere && sheets_->zoom() > sheets_->scroll()->minimumZoomScale());
    larger_->setEnabled(isThere && sheets_->zoom() < sheets_->scroll()->maximumZoomScale());
    actual_->setEnabled(isThere);
    turn_->setEnabled(isThere);
    markup_->setEnabled(isThere && document_->isPicture());
    share_->setEnabled(isThere);
    info_->setEnabled(isThere);
}

void ViewerController::showInfo() {
    if (!document_) {
        return;
    }
    const auto info = std::make_shared<InfoSheet>(
        nameOf(file()),
        document_->isPicture() ? tr("Picture") : "PDF document",
        Image::systemNamed(
            document_->isPicture() ? "photo" : "doc", ImageSymbolConfiguration::withPointSize(26)
        )
    );
    FormSection general{.header = tr("General")};
    for (const auto &[title, value] : document_->facts()) {
        general.rows.push_back(FormRow::labeled(title, value));
    }
    general.rows.push_back(
        FormRow::labeled(tr("Where"), std::filesystem::absolute(file()).parent_path().string())
    );
    info->setSections({std::move(general)});
    const auto sheet = InfoSheet::withBar(info);
    sheet_ = sheet;
    if (const auto owner = view()->window()) {
        owner->focusSystem().focus(nullptr);
    }
    present(sheet);
}

// MARK: The keyboard

bool ViewerController::isCovered() const {
    const auto window = window_.lock();
    return presentedViewController() || (window && window->presentedViewController());
}

void ViewerController::step(int by) {
    const bool isPicture = !document_ || document_->isPicture();
    const auto next = static_cast<ptrdiff_t>(isPicture ? file_ : sheets_->page()) + by;
    if (next < 0) {
        return;
    }
    if (isPicture) {
        open(static_cast<size_t>(next));
    } else {
        sheets_->go({static_cast<size_t>(next), {}});
    }
}

void ViewerController::addKeys(ViewController &window) {
    const auto add = [&](KeyCommand key, std::function<void()> act) {
        const bool isLeaving = key.key == Key::Escape || key.input == "w";
        key.handler = [this, isLeaving, act = std::move(act)] {
            if (!isCovered()) {
                act();
            } else if (const auto sheet = sheet_.lock(); sheet && isLeaving) {
                sheet->dismiss();
            }
        };
        window.addKeyCommand(std::move(key));
    };
    for (const char *input : {"w", "q"}) {
        add({.input = input}, actions_.close);
    }
    add({.input = "o"}, actions_.choose);
    add({.input = "i"}, [this] { showInfo(); });
    add({.input = "r"}, [this] { sheets_->turn(); });
    add({.input = "b"}, [this] { togglePlaces(*window_.lock()); });
    for (const char *input : {"+", "="}) {
        for (const uint32_t shift : {0U, static_cast<uint32_t>(Shift)}) {
            add({.input = input, .modifiers = KeyCommand::Primary | shift},
                [this] { sheets_->setZoom(sheets_->zoom() * zoomStep); });
        }
    }
    add({.input = "-"}, [this] { sheets_->setZoom(sheets_->zoom() / zoomStep); });
    add({.input = "0"}, [this] { sheets_->setZoom(1); });
    add({.input = "9"}, [this] { sheets_->fit(); });
    add({.input = "f"}, [this] {
        if (document_ && !document_->isPicture()) {
            search_->setActive(true);
        }
    });
    add({.input = "f", .modifiers = 0}, actions_.fillScreen);
    add({.input = "g"}, [this] { goToFound(1); });
    add({.input = "g", .modifiers = KeyCommand::Primary | Shift}, [this] { goToFound(-1); });
    add({.input = "c"}, [this] {
        if (!selected_.empty()) {
            actions_.copy(selected_);
        }
    });
    add({.input = "a"}, [this] {
        if (document_ && !document_->isPicture()) {
            select({}, {document_->pages().size() - 1, {}}, Document::Unit::Everything);
        }
    });
    add({.key = Key::Escape, .modifiers = 0}, [this] { search_->setActive(false); });
    add({.key = Key::Left, .modifiers = 0}, [this] { step(-1); });
    add({.key = Key::Right, .modifiers = 0}, [this] { step(1); });
    add({.key = Key::Up, .modifiers = 0}, [this] { sheets_->scroll(-0.15); });
    add({.key = Key::Down, .modifiers = 0}, [this] { sheets_->scroll(0.15); });
    add({.key = Key::PageUp, .modifiers = 0}, [this] { sheets_->scroll(-0.9); });
    add({.key = Key::PageDown, .modifiers = 0}, [this] { sheets_->scroll(0.9); });
    add({.key = Key::Space, .modifiers = 0}, [this] { sheets_->scroll(0.9); });
    add({.key = Key::Home, .modifiers = 0}, [this] { sheets_->go({}); });
    add({.key = Key::End, .modifiers = 0}, [this] {
        if (document_) {
            sheets_->go({document_->pages().size() - 1, {0, document_->pages().back().height}});
        }
    });
}

// MARK: Text

void ViewerController::press(Spot spot) {
    const auto link = std::make_shared<std::optional<DocumentLink>>();
    actions_.perform(
        ViewerQueue::Document,
        [link, document = document_, spot] { *link = document->linkAt(spot); },
        [this, link, isWanted = isOpen_] {
            if (!*isWanted || !*link) {
                return;
            }
            const std::string &address = (*link)->address;
            if ((*link)->spot) {
                sheets_->go(*(*link)->spot);
            } else if (
                address.starts_with("https://") || address.starts_with("http://") ||
                address.starts_with("mailto:")
            ) {
                // Not files nor programs: who wrote the document is not who reads it.
                actions_.openAddress(address);
            }
        },
        0
    );
}

void ViewerController::select(Spot from, Spot to, Document::Unit unit) {
    const auto selected = std::make_shared<SelectedText>();
    // Of all the places where the pointer has been only the last one matters.
    const auto turn = ++selecting_;
    actions_.perform(
        ViewerQueue::Document,
        [=, document = document_] { *selected = document->select(from, to, unit); },
        [this, selected, turn, isWanted = isOpen_] {
            if (*isWanted && turn == selecting_) {
                selected_ = std::move(selected->text);
                sheets_->setSelection(std::move(selected->marks));
            }
        },
        0
    );
}

void ViewerController::updateSearchResults(SearchController &) {
    bar_->update();
    const std::string text(search_->searchBar()->text());
    if (text == searched_ || !document_) {
        return;
    }
    searched_ = text;
    found_.clear();
    current_ = 0;
    *isFinding_ = false;
    isFinding_ = std::make_shared<std::atomic<bool>>(!text.empty());
    sheets_->setFound({}, 0);
    updateTitle();
    if (!text.empty()) {
        find(0);
    }
}

void ViewerController::find(size_t page) {
    if (page >= document_->pages().size()) {
        *isFinding_ = false;
        updateTitle();
        return;
    }
    const auto places = std::make_shared<std::vector<lightmorph::Rect>>();
    actions_.perform(
        ViewerQueue::Document,
        [places, document = document_, isWanted = isFinding_, text = searched_, page] {
            if (*isWanted) {
                *places = document->find(page, text);
            }
        },
        [this, places, isWanted = isFinding_, page] {
            if (!*isWanted) {
                return;
            }
            const bool isFirst = found_.empty();
            for (const auto &place : *places) {
                found_.push_back({page, {place}});
            }
            if (!places->empty()) {
                sheets_->setFound(found_, current_);
                if (isFirst) {
                    goToFound(0);
                }
                updateTitle();
            }
            find(page + 1);
        },
        0
    );
}

void ViewerController::goToFound(int by) {
    if (found_.empty()) {
        return;
    }
    const auto count = static_cast<ptrdiff_t>(found_.size());
    current_ = static_cast<size_t>((static_cast<ptrdiff_t>(current_) + by + count) % count);
    sheets_->setFound(found_, current_);
    const Mark &mark = found_[current_];
    // With some of what is before it.
    constexpr double before = 120;
    sheets_->go({mark.page, {0, std::max(0.0, mark.places[0].origin.y - before)}});
    updateTitle();
}

} // namespace dewmorph
