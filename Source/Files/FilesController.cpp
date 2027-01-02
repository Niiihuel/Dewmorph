//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FilesController.h"
#include "Applications/ApplicationIcon.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <ranges>
#include <array>
#include <cmath>
#include <utility>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;

constexpr const char *computerFolder = "file:///";
constexpr double margin = 24;
// In pixels, for a screen of twice the points.
constexpr int iconPixels = 512;
constexpr int smallIconPixels = 36;
constexpr double pictureSide = 128;
// One that is seen as large as the window.

constexpr double columnWidth = 228;
constexpr double leastPreview = 260;
// Up to the foot of the window, or to the path. The files are in its middle.
constexpr double stripHeight = 83;
constexpr double stripTiles = 68;
constexpr double stripGap = 8;
constexpr double cardGap = 18;

// In the order of `FilesWay`.
constexpr std::array ways{
    Way{"view.icons", "Icons"},
    Way{"view.list", "List"},
    Way{"view.columns", "Columns"},
    Way{"view.gallery", "Gallery"}
};

// Those of the way back that its menu has.
constexpr size_t mostSteps = 12;

std::shared_ptr<const Image> symbol(const std::string &name, double size = barSymbolSize) {
    return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Medium));
}

} // namespace

// What nothing else takes of the keyboard is for the files.
class FilesController::Split final : public SplitViewController {
    public:
    explicit Split(FilesController &files) : files_(files) {}

    bool handleKeyEvent(const KeyEvent &event) override {
        // The arrows go from the place or the button that has the keyboard to the next one.
        const auto owner = view()->window();
        const bool isElsewhere = owner && owner->focusSystem().focusedView();
        return (!isElsewhere && !files_.isCovered() && files_.files() &&
                files_.files()->handleKeyEvent(event)) ||
               SplitViewController::handleKeyEvent(event);
    }

    private:
    FilesController &files_;
};

FilesController::FilesController(FilesActions actions, FilesLook look)
    : actions_(std::move(actions)), look_(look), panes_(1), usual_(usualFolders()) {}

std::shared_ptr<SplitViewController> FilesController::create(const std::shared_ptr<FilesController> &files) {
    const auto window = std::make_shared<Split>(*files);
    files->window_ = window;
    files->places_ = PlacesView::create(
        {.open =
             [self = files.get()](size_t index) {
                 const Row row = self->rows_[index];
                 if (row.drive.empty()) {
                     self->go(row.place.uri);
                 } else {
                     self->openedDrive_ = row.drive;
                     self->actions_.showDrive(row.drive);
                 }
             },
         .eject = [self = files.get()](size_t index) { self->actions_.ejectDrive(self->rows_[index].drive); },
         .propose =
             [self = files.get()](size_t index, const DragSession &session) {
                 const std::string &uri = self->rows_[index].place.uri;
                 return uri.empty() ? DropOperation::Cancel : self->propose(uri, session);
             },
         .drop = [self = files.get()](
                     size_t index, const DragSession &session
                 ) { self->drop(self->rows_[index].place.uri, session); }}
    );
    files->updatePlaces();
    setColumns(window, files->places_, files->places_->scroll(), files);
    files->addKeys(*window);
    return window;
}

bool FilesController::isCovered() const {
    const auto window = window_.lock();
    return presentedViewController() || (window && window->presentedViewController());
}

void FilesController::addKeys(ViewController &window) {
    const auto add = [&](KeyCommand key, std::function<void()> act) {
        key.handler = [this, act = std::move(act)] {
            if (!isCovered()) {
                act();
            }
        };
        window.addKeyCommand(std::move(key));
    };
    constexpr uint32_t primary = KeyCommand::Primary;
    add({.input = "w"}, [this] { closeTab(tab_); });
    add({.input = "w", .modifiers = primary | Shift}, actions_.close);
    add({.input = "q"}, actions_.close);
    add({.input = "t"}, [this] { openTab(folder().uri); });
    add({.key = Key::Tab}, [this] { chooseTab((tab_ + 1) % tabs_.size()); });
    add({.key = Key::Tab, .modifiers = primary | Shift},
        [this] { chooseTab((tab_ + tabs_.size() - 1) % tabs_.size()); });
    add({.input = "f"}, [this] { search_->setActive(true); });
    add({.key = Key::Escape, .modifiers = 0}, [this] {
        if (quickLook_) {
            leavePeek();
        } else if (pathBar_->endEditing()) {
            return;
        } else if (chooseButton_ && !search_->isActive()) {
            actions_.close();
        } else {
            search_->setActive(false);
        }
    });
    add({.input = "["}, [this] { goBack(); });
    add({.input = "]"}, [this] { goForward(); });
    add({.key = Key::Up}, [this] { goUp(); });
    add({.key = Key::Down}, [this] { openSelected(); });
    add({.input = "o"}, [this] { openSelected(); });
    for (size_t index = 0; index < ways.size(); ++index) {
        add({.input = std::to_string(index + 1)}, [this, index] { setWay(static_cast<FilesWay>(index)); });
    }
    add({.input = "h"},
        [this] { changeLook([](FilesLook &look) { look.showsHidden = !look.showsHidden; }); });
    add({.input = "n"}, [this] { actions_.openWindow(isTag() ? usual_.front().uri : folder().uri); });
    add({.input = "n", .modifiers = primary | Shift}, [this] { newFolder(); });
    add({.input = "i"}, [this] { showInfo(); });
    add({.input = "y"}, [this] { peek(); });
    add({.input = "z"}, [this] { undo(); });
    add({.input = "c"}, [this] { copySelected(false); });
    add({.input = "x"}, [this] { copySelected(true); });
    add({.input = "c", .modifiers = primary | Option}, [this] { copyPath(); });
    add({.input = "p", .modifiers = primary | Option}, [this] { togglePath(); });
    // As in the other desktops, and in a Mac.
    add({.input = "l"}, [this] { writePath(); });
    add({.input = "g", .modifiers = primary | Shift}, [this] { writePath(); });
    add({.input = "v"}, [this] { paste(false); });
    // As in a Mac, where what was copied can still be moved.
    add({.input = "v", .modifiers = primary | Option}, [this] { paste(true); });
    add({.input = "d"}, [this] { duplicate(); });
    add({.input = "a"}, [this] {
        std::vector<std::string> all;
        for (const FileEntry &entry : files()->entries()) {
            all.push_back(entry.uri);
        }
        files()->select(all);
    });
    add({.key = Key::Delete}, [this] { trashSelected(); });
    add({.key = Key::ForwardDelete, .modifiers = 0}, [this] { trashSelected(); });
    add({.key = Key::ForwardDelete, .modifiers = Shift}, [this] {
        deleteForGood(
            selectedUris(), tr("Delete ") + fileCountText(selectedUris().size()) + tr(" for good?")
        );
    });
}

void FilesController::viewDidLoad() {
    ViewController::viewDidLoad();
    ground_ = ContentSheet::create();
    view()->addSubview(ground_);
    stack_.emplace(*this, *ground_);
    stack_->setTakeKeyboard([this] {
        if (!files()->selected().empty()) {
            files()->focus();
        }
    });
    columns_ = std::make_shared<ScrollView>();
    columns_->setAlwaysBounceHorizontal(true);
    columns_->setHidden(true);
    ground_->addSubview(columns_);
    const FilePreview::Actions actions{
        .markup = [this] { markUpSelected(); }, .info = [this] { showInfo(); }
    };
    preview_ = FilePreview::create(previewHandlers(), FilePreview::Facts::Beside, actions);
    preview_->setHidden(true);
    ground_->addSubview(preview_);
    columnPreview_ = FilePreview::create(previewHandlers(), FilePreview::Facts::Below, actions);
    columnPreview_->setHidden(true);
    columns_->addSubview(columnPreview_);
    panes_.front().id = ++lastPane_;
    panes_.front().files = makeFiles(lastPane_);
    nothing_ = std::make_shared<Label>();
    nothing_->setTextColor(Color::secondaryLabel());
    nothing_->setTextAlignment(TextAlignment::Center);
    nothing_->setNumberOfLines(0);
    nothing_->setHidden(true);
    ground_->addSubview(nothing_);
    strip_ = TabStrip::create(
        {.choose = [this](size_t index) { chooseTab(index); },
         .close = [this](size_t index) { closeTab(index); },
         .add = [this] { openTab(folder().uri); }}
    );
    strip_->setHidden(true);
    view()->addSubview(strip_);
    pathBar_ = PathBar::create(
        {.open = [this](const std::string &uri) { go(uri); },
         .menu = [this](const std::string &uri) { return pathMenu(uri); },
         .copy = [this] { copyPath(); },
         .go = [this](const std::string &text) { goTo(text); }}
    );
    ground_->addSubview(pathBar_);
    card_ = ProgressCard::create([this] {
        if (!jobs_.empty()) {
            jobs_.front()->task->cancel();
        }
    });
    card_->setHidden(true);
    ground_->addSubview(card_);
    addBar();
    showLook();
}

void FilesController::addBar() {
    const auto button = [](const char *image, const char *name, std::function<void()> act) {
        const auto item = std::make_shared<BarButtonItem>(name, std::move(act));
        item->setImage(symbol(image));
        return item;
    };
    backButton_ = button("chevron.backward", tr("Back"), [this] { goBack(); });
    forwardButton_ = button("chevron.forward", tr("Forward"), [this] { goForward(); });
    bar_.emplace(
        *this,
        window_.lock(),
        ContentBar::Groups{std::make_shared<BarButtonItemGroup>(std::vector{backButton_, forwardButton_})}
    );
    views_ = makeWays(ways, [this](size_t way) { setWay(static_cast<FilesWay>(way)); });
    const auto viewsItem = std::make_shared<BarButtonItem>(tr("View"), std::function<void()>());
    viewsItem->setCustomView(views_);
    // It stands for them where there is no room.
    viewsButton_ = button("view.icons", tr("View"), {});
    updateViewsButton();
    orderButton_ = button("view.group.menu", tr("Sort"), {});
    orderButton_->setImage(symbol("view.group.menu", 12));
    menuButton_ = button("ellipsis", tr("Actions"), {});
    tagsButton_ = button("tag", tr("Tags"), {});
    shareButton_ = button("square.and.arrow.up", tr("Share"), {});
    std::vector tools{shareButton_, tagsButton_, menuButton_};
    std::vector groups{std::make_shared<BarButtonItemGroup>(std::vector{viewsItem}, viewsButton_)};
    if (actions_.request) {
        filter_ = actions_.request->filter;
        name_ = actions_.request->name;
        tools = {menuButton_};
        if (actions_.request->filters.size() > 1) {
            filterButton_ = button("line.3.horizontal.decrease", tr("Kind of File"), {});
            updateFilters();
            tools.insert(tools.begin(), filterButton_);
        }
        if (actions_.request->kind != FileRequest::Kind::Open) {
            folderButton_ = button("folder.badge.plus", tr("New Folder"), [this] { newFolder(); });
            tools.insert(tools.begin(), folderButton_);
        }
        chooseButton_ = std::make_shared<BarButtonItem>(actions_.request->button, [this] { choose(); });
        chooseButton_->setProminent(true);
    }
    groups.push_back(std::make_shared<BarButtonItemGroup>(std::vector{orderButton_}));
    groups.push_back(std::make_shared<BarButtonItemGroup>(std::move(tools)));
    if (chooseButton_) {
        groups.push_back(std::make_shared<BarButtonItemGroup>(std::vector{chooseButton_}));
    }
    navigationItem()->setTrailingItemGroups(std::move(groups));
    search_ = SearchController::create();
    search_->setSearchResultsUpdater(std::static_pointer_cast<FilesController>(shared_from_this()));
    search_->setHidesNavigationBarDuringPresentation(false);
    search_->searchBar()->setPlaceholder(tr("Search"));
    navigationItem()->setSearchController(search_);
    navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::IntegratedButton);
    navigationItem()->setSearchBarPlacementAllowsToolbarIntegration(false);
}

void FilesController::updateViewsButton() {
    std::vector<std::shared_ptr<MenuElement>> all;
    for (size_t index = 0; index < ways.size(); ++index) {
        const auto way = static_cast<FilesWay>(index);
        all.push_back(
            Action::create(tr(ways[index].name), symbol(ways[index].symbol, 14), "", [this, way](Action &) {
                setWay(way);
            })
        );
        std::static_pointer_cast<Action>(all.back())
            ->setState(way == look_.way ? MenuElementState::On : MenuElementState::Off);
    }
    viewsButton_->setImage(symbol(ways[static_cast<size_t>(look_.way)].symbol));
    viewsButton_->setMenu(Menu::create(std::move(all)));
}

void FilesController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    bar_->update();
    divide(*backButton_);
    ground_->setBar(shownWay() == FilesWay::List ? std::optional(FilesView::headerHeight) : std::nullopt);
    stack_->setHead(shownWay() == FilesWay::List ? FilesView::headerHeight : 0);
    ground_->place(*view());
    const auto place = ground_->frame();
    strip_->setFrame({place.origin.x, place.origin.y - TabStrip::height, place.size.width, TabStrip::height});
    const double width = place.size.width;
    const double whole = place.size.height;
    const double height = pathBar_->isHidden() ? whole : std::max(0.0, whole - PathBar::height);
    columns_->setFrame({0, 0, width, height});
    const bool isGallery = shownWay() == FilesWay::Gallery;
    preview_->setFrame({0, 0, width, whole});
    preview_->setEdges(place.origin.y, whole - height + stripHeight + stripGap);
    // What is told of the file is beside them both.
    const double beside = isGallery ? width - preview_->paneWidth() : width;
    pathBar_->setFrame({0, height, beside, PathBar::height});
    switch (shownWay()) {
        case FilesWay::Columns:
            layoutColumns(height);
            break;
        case FilesWay::Gallery:
            stack_->place({0, height - stripHeight, beside, stripTiles});
            break;
        default:
            stack_->place({0, 0, width, height});
    }
    nothing_->setFrame({margin, 0, std::max(0.0, width - 2 * margin), height});
    const auto [cardWidth, cardHeight] = ProgressCard::usualSize;
    card_->setFrame(
        {std::max(0.0, width - cardWidth - cardGap), height - cardHeight - cardGap, cardWidth, cardHeight}
    );
    if (quickLook_) {
        quickLook_->setFrame(quickLook_->superview()->bounds());
    }
}

void FilesController::reveal(const View &column) {
    // Not with the scroll's own way there, which ends where it is when a row gets the keyboard meanwhile.
    View::animate(0.25, [&] { columns_->scrollRectToVisible(column.frame(), false); });
}

void FilesController::layoutColumns(double height) {
    const double hairline = 1 / std::max(1.0, traitCollection().displayScale);
    double start = 0;
    for (size_t index = 0; index < panes_.size(); ++index) {
        panes_[index].files->setFrame({start, 0, columnWidth, height});
        start += columnWidth;
        lines_[index]->setFrame({start - hairline, 0, hairline, height});
    }
    const double width = columns_->bounds().size.width;
    if (!columnPreview_->isHidden()) {
        const double rest = std::max(leastPreview, width - start);
        columnPreview_->setFrame({start, 0, rest, height});
        start += rest;
    }
    columns_->setContentSize({start, height});
}

bool FilesController::isGrip(Point point) const {
    return isGripOfColumns(*window_.lock(), point);
}

// MARK: Folders

FilesController::Pane *FilesController::findPane(size_t id) {
    const auto pane = std::ranges::find(panes_, id, &Pane::id);
    return pane == panes_.end() ? nullptr : &*pane;
}

std::shared_ptr<FilesView> FilesController::makeFiles(size_t id) {
    const auto files = FilesView::create(
        {.open = [this] { openSelected(); },
         .select = [this, id] { selectionChanged(id); },
         .sort = [this](FileOrder order) { sortBy(order); },
         .rename = [this](const FileEntry &entry, const std::string &name) { rename(entry, name); },
         .menu = [this] { return menu(); },
         .look = [this](const FileEntry &entry, bool isSmall) { return lookOf(entry, isSmall); },
         .activate = [this, id] { activate(id); },
         .across = [this, id](int step) { goAcross(id, step); },
         .peek = [this] { peek(); },
         .leave =
             [this] {
                 const bool isPeeking = quickLook_ != nullptr;
                 leavePeek();
                 if (chooseButton_ && !isPeeking) {
                     actions_.close();
                 }
                 return isPeeking || chooseButton_;
             },
         .enter =
             [this] {
                 if (chooseButton_) {
                     choose();
                 }
                 return chooseButton_ != nullptr;
             },
         .propose =
             [this, id](const std::string &folder, const DragSession &session) {
                 const Pane *pane = findPane(id);
                 return pane ? propose(folder.empty() ? pane->folder.uri : folder, session)
                             : DropOperation::Cancel;
             },
         .drop =
             [this, id](const std::string &folder, const DragSession &session) {
                 if (const Pane *pane = findPane(id)) {
                     drop(folder.empty() ? pane->folder.uri : folder, session);
                 }
             },
         .dragOut =
             [this](const std::vector<std::string> &uris) {
                 const FileEntry *entry = findEntry(uris.front());
                 actions_.dragOut(uris, entry ? lookOf(*entry, false) : nullptr);
             }}
    );
    files->setOrder(look_.order, look_.isAscending);
    return files;
}

void FilesController::addPane(const std::string &uri) {
    const size_t id = ++lastPane_;
    panes_.push_back({.id = id, .folder = {.uri = uri}, .files = makeFiles(id)});
    panes_.back().files->setActive(false);
    read(panes_.back());
}

void FilesController::keepPanes(size_t count) {
    while (panes_.size() > count) {
        panes_.back().files->removeFromSuperview();
        panes_.pop_back();
    }
    if (active_ >= panes_.size()) {
        active_ = panes_.size() - 1;
        files()->setActive(true);
    }
}

void FilesController::leaveOnePane() {
    keepPanes(active_ + 1);
    for (size_t index = 0; index < active_; ++index) {
        panes_[index].files->removeFromSuperview();
    }
    panes_.erase(panes_.begin(), panes_.begin() + static_cast<ptrdiff_t>(active_));
    active_ = 0;
}

void FilesController::activate(size_t id) {
    const Pane *pane = findPane(id);
    const auto index = pane ? static_cast<size_t>(pane - panes_.data()) : active_;
    if (index == active_) {
        return;
    }
    files()->endRenaming(true);
    files()->setActive(false);
    active_ = index;
    files()->setActive(true);
    showName();
    updatePlaces();
    updateBar();
}

void FilesController::selectionChanged(size_t id) {
    const Pane *pane = findPane(id);
    // One that is being made tells of it too.
    if (!pane || !search_) {
        return;
    }
    if (shownWay() == FilesWay::Columns) {
        const auto index = static_cast<size_t>(pane - panes_.data());
        const auto selected = pane->files->selected();
        const std::string next =
            selected.size() == 1 && selected.front().isFolder ? selected.front().uri : "";
        const std::string now = index + 1 < panes_.size() ? panes_[index + 1].folder.uri : "";
        if (next != now) {
            keepPanes(index + 1);
            if (!next.empty()) {
                addPane(next);
            }
            placeViews();
            watch();
        }
    }
    if (isSaving()) {
        // To write over it, or for one with nearly the same name.
        const auto selected = files()->selected();
        if (selected.size() == 1 && !selected.front().isFolder) {
            name_ = selected.front().name;
        }
    }
    updateBar();
    updatePreview();
}

void FilesController::goAcross(size_t id, int step) {
    const Pane *pane = findPane(id);
    const auto index = pane ? static_cast<ptrdiff_t>(pane - panes_.data()) + step : -1;
    if (index < 0 || index >= static_cast<ptrdiff_t>(panes_.size())) {
        return;
    }
    // An empty folder has nothing to be at.
    if (step > 0 && panes_[index].files->entries().empty()) {
        return;
    }
    if (step < 0) {
        panes_[index + 1].files->select({});
    }
    activate(panes_[index].id);
    // The one that is at then may be seen beside it, which is what matters the most.
    reveal(*files());
    files()->focus();
}

void FilesController::go(const std::string &uri, const std::string &selected, PageWay way) {
    if (!openedDrive_.empty()) {
        driveFolders_[openedDrive_] = uri;
        openedDrive_.clear();
        updatePlaces();
    }
    std::vector<std::string> wanted;
    if (!selected.empty()) {
        wanted.push_back(selected);
    }
    if (uri == folder().uri && searched_.empty()) {
        panes_[active_].wanted = std::move(wanted);
        refresh();
        return;
    }
    if (!folder().uri.empty()) {
        back_.push_back(folder().uri);
    }
    forward_.clear();
    way_ = folder().uri.empty() ? PageWay::AtOnce : way;
    open(uri, std::move(wanted));
}

void FilesController::goAlong(std::vector<std::string> &from, std::vector<std::string> &to, size_t steps) {
    if (steps == 0 || steps > from.size()) {
        return;
    }
    const std::string left = folder().uri;
    std::string uri = left;
    for (size_t step = 0; step < steps; ++step) {
        to.push_back(std::exchange(uri, from.back()));
        from.pop_back();
    }
    way_ = &from == &back_ ? PageWay::Back : PageWay::Forward;
    open(uri, &from == &back_ ? std::vector{left} : std::vector<std::string>{});
}

void FilesController::goBack() {
    goAlong(back_, forward_, 1);
}

void FilesController::goForward() {
    goAlong(forward_, back_, 1);
}

std::shared_ptr<Menu>
FilesController::stepsMenu(std::vector<std::string> &from, std::vector<std::string> &to) {
    std::vector<std::shared_ptr<MenuElement>> all;
    for (size_t steps = 1; steps <= std::min(from.size(), mostSteps); ++steps) {
        const std::string &uri = from[from.size() - steps];
        const bool isOfTag = uri.starts_with(tagScheme);
        const FolderPlace place = isOfTag
                                      ? FolderPlace{tr(uri.substr(std::string_view(tagScheme).size())), "tag"}
                                      : pathOf(uri).back();
        all.push_back(
            Action::create(place.title, symbol(place.symbol, 14), "", [this, &from, &to, steps](Action &) {
                goAlong(from, to, steps);
            })
        );
    }
    return all.empty() ? nullptr : Menu::create(std::move(all));
}

void FilesController::goUp() {
    if (!folder().parent.empty()) {
        go(std::string(folder().parent), std::string(folder().uri), PageWay::Back);
    }
}

void FilesController::open(const std::string &uri, std::vector<std::string> selected) {
    leavePeek();
    leaveOnePane();
    endSearch();
    // Those of a folder that was left are not worth their room.
    pictures_.clear();
    // What is done until it is there is for it, and not for the one before.
    Pane &pane = panes_.front();
    pane.folder = {.uri = uri};
    pane.isOther = true;
    pane.wanted = std::move(selected);
    pane.renamesWanted = false;
    if (isTag()) {
        pane.folder.title = tr(uri.substr(std::string_view(tagScheme).size()));
        pane.isOther = false;
        way_ = PageWay::AtOnce;
        pane.files->setEntries({}, true);
        showName();
        updatePlaces();
        updateTabs();
        search();
    } else {
        read(pane);
    }
    showLook();
    watch();
}

void FilesController::refresh() {
    // What is read may add columns, or take some away.
    std::vector<size_t> ids;
    for (const Pane &pane : panes_) {
        ids.push_back(pane.id);
    }
    for (const size_t id : ids) {
        if (Pane *pane = findPane(id); pane && !pane->folder.uri.starts_with(tagScheme)) {
            read(*pane);
        }
    }
}

void FilesController::watch() {
    std::vector<std::string> uris;
    for (const Pane &pane : panes_) {
        if (!pane.folder.uri.starts_with(tagScheme)) {
            uris.push_back(pane.folder.uri);
        }
    }
    actions_.watch(uris);
}

void FilesController::read(Pane &pane) {
    const auto content = std::make_shared<FolderContent>();
    pane.reading = ++reading_;
    actions_.perform(
        FilesQueue::Read,
        [content, uri = pane.folder.uri] { *content = readFolder(uri); },
        [this, content, id = pane.id, number = pane.reading] {
            Pane *pane = findPane(id);
            if (pane && number == pane->reading) {
                show(*pane, std::move(*content));
            }
        }
    );
}

void FilesController::show(Pane &pane, FolderContent folder) {
    const size_t id = pane.id;
    const bool isOther = std::exchange(pane.isOther, false);
    pane.folder = std::move(folder);
    if (isOther && id == panes_[active_].id) {
        showName();
        updatePlaces();
        updateTabs();
    }
    if (isOther) {
        turnPage(pane);
    }
    const auto files = pane.files;
    const auto wanted = std::exchange(pane.wanted, {});
    const bool renames = std::exchange(pane.renamesWanted, false);
    // From here on what is selected may add columns, and `pane` be elsewhere.
    update(pane, isOther);
    if (!wanted.empty()) {
        files->select(wanted);
        if (renames) {
            files->beginRenaming();
        }
    } else if (isOther && shownWay() == FilesWay::Gallery && files->selected().empty()) {
        // There is always one that is seen.
        files->focus();
    }
    askNameAtFirst();
}

void FilesController::turnPage(Pane &pane) {
    const PageWay way = std::exchange(way_, PageWay::AtOnce);
    // The columns go along by themselves, and under a large picture there is only a strip.
    const bool isPage = shownWay() == FilesWay::Icons || shownWay() == FilesWay::List;
    if (way == PageWay::AtOnce || !isPage || panes_.size() > 1 || pane.files != paged_) {
        return;
    }
    left_ = std::exchange(pane.files, makeFiles(pane.id));
    paged_ = pane.files;
    // As large as it is going to be, for its first rows to be there when it comes.
    paged_->setFrame(left_->frame());
    paged_->setWay(shownWay());
    update(pane, true);
    stack_->show(paged_, way);
}

void FilesController::showName() {
    bar_->setTitle(folder().title);
    // As in the Finder, where else it can be looked for.
    const bool isHome = isTag() || folder().uri == usual_.front().uri;
    const auto &bar = search_->searchBar();
    bar->setScopeButtonTitles(
        isHome ? std::vector<std::string>{} : std::vector{"“" + folder().title + "”", usual_.front().title}
    );
}

void FilesController::update(Pane &pane, bool isOther) {
    if (!search_) {
        return;
    }
    const bool isActive = pane.id == panes_[active_].id;
    const bool isFound = isActive && isSearching();
    std::vector<FileEntry> entries;
    std::ranges::copy_if(
        isFound ? found_ : pane.folder.entries, std::back_inserter(entries), [this](const FileEntry &entry) {
            return (look_.showsHidden || !entry.isHidden) && isOffered(entry);
        }
    );
    // Those used lately come as they were used.
    const bool isRecent = pane.folder.uri == recentFolder && look_.order == FileOrder::Name;
    sortFiles(entries, isRecent ? FileOrder::Modified : look_.order, look_.isAscending != isRecent);
    if (isActive) {
        nothing_->setText(
            isFound                        ? searching_ ? tr("Searching…") : tr("No Results")
            : !pane.folder.problem.empty() ? pane.folder.problem
                                           : ""
        );
        nothing_->setHidden(!entries.empty());
    }
    // The view stays while others may be added.
    const auto files = pane.files;
    files->setEntries(std::move(entries), isOther);
}

void FilesController::updateAll() {
    std::vector<size_t> ids;
    for (const Pane &pane : panes_) {
        ids.push_back(pane.id);
    }
    // Some may go away with one before them.
    for (const size_t id : ids) {
        if (Pane *pane = findPane(id)) {
            update(*pane, false);
        }
    }
}

void FilesController::updateBar() {
    backButton_->setEnabled(!back_.empty());
    forwardButton_->setEnabled(!forward_.empty());
    // Of a long press, or of the other button of the mouse.
    backButton_->setMenu(stepsMenu(back_, forward_));
    forwardButton_->setMenu(stepsMenu(forward_, back_));
    menuButton_->setMenu(menu());
    preview_->setMenu(menu());
    columnPreview_->setMenu(menu());
    const auto selected = files()->selected();
    shareButton_->setEnabled(!selected.empty() && !isTrash());
    shareButton_->setMenu(shareMenu(selected));
    tagsButton_->setEnabled(takesFiles() && !selected.empty());
    tagsButton_->setMenu(tagMenu(selected));
    updatePath();
    updateChooser();
}

void FilesController::updatePath() {
    const auto uris = pathUris();
    const std::string uri = uris.size() == 1 ? uris.front() : folder().uri;
    const bool isPlace = !uri.empty() && !uri.starts_with(tagScheme);
    auto path = isPlace ? pathOf(uri) : std::vector<FolderPlace>{};
    const auto selected = files()->selected();
    if (!path.empty() && selected.size() == 1 && selected.front().uri == uri && !selected.front().isFolder) {
        path.back().symbol = "doc.fill";
    }
    pathBar_->show(std::move(path), isPlace && !uris.empty() ? pathText(uri) : "");
}

void FilesController::updatePreview() {
    const auto selected = files()->selected();
    const bool isFile = selected.size() == 1 && !selected.front().isFolder;
    const FilesWay way = shownWay();
    if (way == FilesWay::Gallery) {
        if (selected.empty()) {
            preview_->clear();
        } else {
            preview_->show(selected.front());
        }
    }
    const bool hasColumn = way == FilesWay::Columns && isFile;
    if (hasColumn) {
        columnPreview_->show(selected.front());
    }
    if (hasColumn == columnPreview_->isHidden()) {
        columnPreview_->setHidden(!hasColumn);
        view()->setNeedsLayout();
        view()->layoutIfNeeded();
        if (hasColumn) {
            reveal(*columnPreview_);
        }
    }
    if (quickLook_ && !selected.empty()) {
        quickLook_->show(selected.front());
    }
}

void FilesController::changeLook(const std::function<void(FilesLook &)> &edit) {
    edit(look_);
    actions_.keep(look_);
    showLook();
}

void FilesController::showLook() {
    views_->setSelectedSegmentIndex(static_cast<size_t>(look_.way), true);
    updateViewsButton();
    if (pathBar_->isHidden() == look_.showsPath) {
        pathBar_->setHidden(!look_.showsPath);
        view()->setNeedsLayout();
    }
    orderButton_->setMenu(orderMenu());
    if (shownWay() != FilesWay::Columns) {
        leaveOnePane();
    }
    for (const Pane &pane : panes_) {
        pane.files->setOrder(look_.order, look_.isAscending);
    }
    placeViews();
    updateAll();
    if (shownWay() == FilesWay::Gallery && files()->selected().empty()) {
        files()->focus();
    }
    selectionChanged(panes_[active_].id);
}

void FilesController::placeViews() {
    const FilesWay way = shownWay();
    const bool isColumns = way == FilesWay::Columns;
    columns_->setHidden(!isColumns);
    preview_->setHidden(way != FilesWay::Gallery);
    const size_t before = lines_.size();
    while (lines_.size() < panes_.size()) {
        lines_.push_back(std::make_shared<View>());
        lines_.back()->setBackgroundColor(Color::separator());
        columns_->addSubview(lines_.back());
    }
    for (size_t index = 0; index < lines_.size(); ++index) {
        lines_[index]->setHidden(index >= panes_.size());
    }
    stack_->setHidden(isColumns);
    if (!isColumns && paged_ != files()) {
        files()->removeFromSuperview();
        paged_ = files();
        stack_->show(paged_, PageWay::AtOnce);
    }
    for (const Pane &pane : panes_) {
        if (isColumns && pane.files->superview() != columns_) {
            pane.files->removeFromSuperview();
            // What is over them stays so.
            columns_->insertSubview(pane.files, 0);
        }
    }
    if (isColumns) {
        paged_.reset();
    }
    view()->setNeedsLayout();
    view()->layoutIfNeeded();
    for (const Pane &pane : panes_) {
        pane.files->setWay(way);
    }
    if (isColumns && lines_.size() >= before) {
        reveal(*panes_.back().files);
    }
}

void FilesController::sortBy(FileOrder order) {
    changeLook([order](FilesLook &look) {
        // Names begin at the first one, and dates and sizes at the last.
        const bool isUp = order == FileOrder::Name || order == FileOrder::Kind;
        look.isAscending = look.order == order ? !look.isAscending : isUp;
        look.order = order;
    });
}

void FilesController::setWay(FilesWay way) {
    changeLook([way](FilesLook &look) { look.way = way; });
}

// MARK: Search

void FilesController::updateSearchResults(SearchController &) {
    bar_->update();
    const std::string text(search_->searchBar()->text());
    const bool isEverywhere = search_->searchBar()->selectedScopeButtonIndex() > 0;
    if ((text == searched_ && isEverywhere == searchesEverywhere_) || isTag()) {
        return;
    }
    searchesEverywhere_ = isEverywhere;
    const bool wasSearching = isSearching();
    if (!wasSearching) {
        // What is found is of the folder that the keyboard is in.
        leaveOnePane();
    }
    searched_ = text;
    if (isSearching() != wasSearching) {
        showLook();
    }
    search();
}

void FilesController::endSearch() {
    if (searching_) {
        searching_->cancel();
        searching_.reset();
    }
    found_.clear();
    searched_.clear();
    if (search_ && !search_->searchBar()->text().empty()) {
        search_->searchBar()->setText("");
    }
    if (search_ && search_->isActive()) {
        search_->setActive(false);
    }
}

void FilesController::search() {
    if (searching_) {
        searching_->cancel();
        searching_.reset();
    }
    if (!isSearching()) {
        found_.clear();
        update(panes_.front(), false);
        return;
    }
    FileQuery query{.folder = folder().uri, .text = searched_, .includesHidden = look_.showsHidden};
    if (searchesEverywhere_) {
        query.folder = usual_.front().uri;
    }
    if (isTag()) {
        query.folder = usual_.front().uri;
        query.text.clear();
        query.tag = folder().uri.substr(std::string_view(tagScheme).size());
    }
    const auto task = std::make_shared<FileTask>();
    searching_ = task;
    // Those of the letters before stay until there are others.
    const auto isFirst = std::make_shared<bool>(true);
    const auto add = [this, task, isFirst](std::vector<FileEntry> entries) {
        if (searching_ != task) {
            return;
        }
        if (std::exchange(*isFirst, false)) {
            found_.clear();
        }
        std::ranges::move(entries, std::back_inserter(found_));
        update(panes_.front(), false);
    };
    actions_.perform(
        FilesQueue::Search,
        [post = actions_.post, query, task, add] {
            searchFiles(query, *task, [&](std::vector<FileEntry> entries) {
                post([add, entries = std::move(entries)] { add(entries); });
            });
        },
        [this, task, add] {
            if (searching_ == task) {
                add({});
                searching_.reset();
                update(panes_.front(), false);
            }
        }
    );
}

// MARK: Tabs

void FilesController::keepTab() {
    tabs_[tab_] = {folder().uri, folder().title, back_, forward_, selectedUris()};
}

void FilesController::showTab() {
    const Tab tab = tabs_[tab_];
    back_ = tab.back;
    forward_ = tab.forward;
    open(tab.uri, tab.selected);
    updateTabs();
}

void FilesController::updateTabs() {
    if (!folder().title.empty()) {
        tabs_[tab_].title = folder().title;
    }
    std::vector<std::string> titles;
    for (const Tab &tab : tabs_) {
        titles.push_back(tab.title);
    }
    strip_->setTabs(titles, tab_);
    const bool isSeen = tabs_.size() > 1;
    if (isSeen == strip_->isHidden()) {
        strip_->setHidden(!isSeen);
        setAdditionalSafeAreaInsets({isSeen ? TabStrip::height : 0, 0, 0, 0});
    }
}

void FilesController::openTab(const std::string &uri) {
    keepTab();
    tabs_.insert(tabs_.begin() + static_cast<ptrdiff_t>(++tab_), {.uri = uri});
    showTab();
}

void FilesController::closeTab(size_t index) {
    if (tabs_.size() < 2) {
        actions_.close();
        return;
    }
    keepTab();
    const bool isSeen = index == tab_;
    tabs_.erase(tabs_.begin() + static_cast<ptrdiff_t>(index));
    if (index < tab_ || tab_ == tabs_.size()) {
        --tab_;
    }
    if (isSeen) {
        showTab();
    } else {
        updateTabs();
    }
}

void FilesController::chooseTab(size_t index) {
    if (index != tab_) {
        keepTab();
        tab_ = index;
        showTab();
    }
}

// MARK: Places

void FilesController::setDrives(std::vector<Drive> drives) {
    drives_ = std::move(drives);
    updatePlaces();
}

void FilesController::updatePlaces() {
    rows_ = {{{tr("Recents"), "clock", recentFolder}, ""}};
    const size_t favorites = rows_.size();
    // The first one is the home, which the Finder has among the disks.
    for (const FolderPlace &place : usual_ | std::views::drop(1)) {
        rows_.push_back({place, ""});
    }
    const size_t locations = rows_.size();
    rows_.push_back({usual_.front(), ""});
    rows_.push_back({{tr("Computer"), "laptopcomputer", computerFolder}, ""});
    for (const Drive &drive : drives_) {
        const auto folder = driveFolders_.find(drive.path);
        rows_.push_back(
            {{drive.name, "internaldrive", folder == driveFolders_.end() ? "" : folder->second}, drive.path}
        );
    }
    rows_.push_back({{tr("Trash"), "trash", trashFolder}, ""});
    const size_t tags = rows_.size();
    for (const char *tag : fileTags) {
        rows_.push_back({{tr(tag), "", std::string(tagScheme) + tag}, ""});
    }
    std::vector<PlaceRow> rows;
    for (size_t index = 0; index < rows_.size(); ++index) {
        const Row &row = rows_[index];
        rows.push_back(
            {.title = row.place.title,
             .symbol = row.place.symbol,
             .header = index == favorites   ? tr("Favorites")
                       : index == locations ? tr("Locations")
                       : index == tags      ? tr("Tags")
                                            : "",
             .tag = index < tags ? "" : fileTags[index - tags],
             .isTinted = index < locations,
             .isSelected = !row.place.uri.empty() && row.place.uri == folder().uri,
             .canEject = !row.drive.empty(),
             .isEjecting = std::ranges::any_of(
                 drives_, [&](const Drive &drive) { return drive.path == row.drive && drive.isEjecting; }
             )}
        );
    }
    places_->setRows(std::move(rows));
}

// MARK: Icons

std::shared_ptr<const Image> FilesController::lookOf(const FileEntry &entry, bool isSmall) {
    // Another one takes its place once the file changes.
    const std::string picture =
        entry.picture.empty() ? "" : entry.picture + "|" + std::to_string(entry.modified);
    if (!picture.empty()) {
        const auto [found, isNew] = pictures_.try_emplace(picture);
        if (found->second) {
            return found->second;
        }
        if (isNew) {
            const auto image = std::make_shared<std::shared_ptr<const Image>>();
            // Those of a folder that was left are not worth their room.
            const auto isNeeded = [this, picture] { return pictures_.contains(picture); };
            actions_.perform(
                FilesQueue::Draw,
                [image, path = entry.picture] { *image = shrunk(loadImage(path), pictureSide); },
                [this, image, picture, isNeeded] {
                    if (*image && isNeeded()) {
                        pictures_[picture] = *image;
                        updateLooks();
                    }
                }
            );
        }
    }
    const int side = isSmall ? smallIconPixels : iconPixels;
    std::string names = std::to_string(side);
    for (const std::string &name : entry.icons) {
        names += "|" + name;
    }
    const auto [found, isNew] = icons_.try_emplace(names);
    if (isNew) {
        const auto image = std::make_shared<std::shared_ptr<const Image>>();
        actions_.perform(
            FilesQueue::Draw,
            [image, side, icons = entry.icons] {
                for (const std::string &name : icons) {
                    if ((*image = themeIcon(name, "", side))) {
                        return;
                    }
                }
            },
            [this, image, names, isFolder = entry.isFolder, isSmall] {
                icons_[names] = *image ? *image : symbol(isFolder ? "folder.fill" : "doc", isSmall ? 14 : 48);
                updateLooks();
            }
        );
        return icons_[names];
    }
    return found->second;
}

void FilesController::updateLooks() {
    for (const Pane &pane : panes_) {
        pane.files->updateLooks();
    }
    preview_->updateLook();
    columnPreview_->updateLook();
    if (quickLook_) {
        quickLook_->updateLook();
    }
}

FilePreview::Handlers FilesController::previewHandlers() {
    return {
        .load = [this](const FileEntry &entry, auto done) { loadPreview(entry, std::move(done)); },
        .look = [this](const FileEntry &entry, bool isSmall) { return lookOf(entry, isSmall); }
    };
}

void FilesController::loadPreview(
    const FileEntry &entry, std::function<void(FilePreview::Content content)> done
) {
    if (entry.isFolder) {
        done({});
        return;
    }
    const auto content = std::make_shared<FilePreview::Content>();
    actions_.perform(
        FilesQueue::Draw,
        [content, entry] { *content = FilePreview::read(entry); },
        [content, done = std::move(done)] { done(std::move(*content)); }
    );
}

lightmorph::Rect FilesController::selectedFrame() const {
    const auto selected = files()->selected();
    const auto window = window_.lock()->view();
    for (size_t index = 0; index < files()->entries().size() && !selected.empty(); ++index) {
        const auto cell =
            files()->entries()[index].uri == selected.front().uri ? files()->cell(index) : nullptr;
        const auto origin = cell ? cell->convertPointToView({0, 0}, window) : std::nullopt;
        if (origin) {
            return {origin->x, origin->y, cell->bounds().size.width, cell->bounds().size.height};
        }
    }
    const auto size = window->bounds().size;
    return {size.width / 2 - 50, size.height / 2 - 50, 100, 100};
}

void FilesController::peek() {
    if (quickLook_) {
        leavePeek();
        return;
    }
    const auto selected = files()->selected();
    if (selected.empty()) {
        return;
    }
    const auto window = window_.lock()->view();
    quickLook_ = QuickLook::create(
        previewHandlers(),
        {.open =
             [this] {
                 leavePeek();
                 openSelected();
             },
         .close = [this] { leavePeek(); },
         .markup = [this] { markUpSelected(); },
         .turn = [this] { turnSelected(); },
         .share = [this] { return shareMenu(files()->selected()); },
         .program =
             [this](const FileEntry &entry) {
                 const auto &all = programs(entry.type);
                 return all.empty() ? std::string() : all.front().name;
             },
         .measure = [this](const FileEntry &entry, auto done) { measureFolder(entry, std::move(done)); }}
    );
    quickLook_->setFrame(window->bounds());
    window->addSubview(quickLook_);
    quickLook_->show(selected.front());
    quickLook_->appear(selectedFrame());
}

void FilesController::measureFolder(
    const FileEntry &entry, std::function<void(const std::string &text)> done
) {
    if (measuring_) {
        measuring_->cancel();
    }
    measuring_.reset();
    if (!entry.isFolder) {
        return;
    }
    measuring_ = std::make_shared<FileTask>();
    const auto measure = std::make_shared<FileMeasure>();
    actions_.perform(
        FilesQueue::Search,
        [task = measuring_, measure, uri = entry.uri] { *measure = measureFiles({uri}, *task); },
        [task = measuring_, measure, done = std::move(done)] {
            if (!task->isCancelled()) {
                done(fileSizeText(measure->size) + ", " + fileCountText(measure->count));
            }
        }
    );
}

void FilesController::markUpSelected() {
    if (const auto selected = files()->selected(); !selected.empty()) {
        openInMarkup(pathText(selected.front().uri));
    }
}

void FilesController::leavePeek() {
    if (measuring_) {
        measuring_->cancel();
    }
    if (const auto look = std::exchange(quickLook_, nullptr)) {
        look->disappear(selectedFrame(), [look] { look->removeFromSuperview(); });
    }
}

} // namespace dewmorph
