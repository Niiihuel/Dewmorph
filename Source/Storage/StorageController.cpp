//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Storage/StorageController.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <filesystem>
#include <glib.h>
#include <unistd.h>

namespace dewmorph {
namespace {
using namespace morphglass;
using PlaceKind = StoragePlace::Kind;

constexpr double margin = 24;
constexpr double ringShare = 0.5;
constexpr double mostRing = 460;

std::string parentOf(const std::string &path) {
    return std::filesystem::path(path).parent_path().string();
}

std::string nameOf(const std::string &path) {
    return std::filesystem::path(path).filename().string();
}

std::string uriOf(const std::string &path) {
    g_autofree char *uri = g_filename_to_uri(path.c_str(), nullptr, nullptr);
    return uri ? uri : "";
}

// The trash has the files, and beside them where each was.
std::vector<std::string> trashedUris(const std::string &files) {
    std::vector<std::string> uris;
    const auto trash = std::filesystem::path(files).parent_path();
    for (const auto &part : {trash / "files", trash / "info"}) {
        std::error_code error;
        for (auto entry = std::filesystem::directory_iterator(part, error);
             !error && entry != std::filesystem::directory_iterator();
             entry.increment(error)) {
            uris.push_back(uriOf(entry->path().string()));
        }
    }
    return uris;
}

std::string countText(uint64_t count) {
    std::string text = std::to_string(count);
    for (size_t place = text.size(); place > 3;) {
        place -= 3;
        text.insert(place, ",");
    }
    return text;
}

// A folder: what is in it, and beside it the ring.
class Content final : public View {
    public:
    Content(std::shared_ptr<StorageList> list, std::shared_ptr<StorageRing> ring)
        : list_(std::move(list)), ring_(std::move(ring)) {}

    void didMoveToWindow() override {
        View::didMoveToWindow();
        if (!list_->superview()) {
            addSubview(list_);
            addSubview(ring_);
        }
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto [width, height] = bounds().size;
        const double ring = std::min(width * ringShare, mostRing);
        list_->setFrame({0, 4, width - ring, std::max(0.0, height - 4)});
        ring_->setFrame({width - ring, 4, ring - margin, std::max(0.0, height - margin)});
    }

    private:
    const std::shared_ptr<StorageList> list_;
    const std::shared_ptr<StorageRing> ring_;
};

} // namespace

std::vector<StoragePlace> storagePlaces(const std::string &home) {
    std::vector<StoragePlace> places{
        {.title = tr("Home"), .symbol = "house", .path = home, .header = tr("Storage")},
        {.title = tr("Computer"), .symbol = "internaldrive", .path = "/"}
    };
    const auto add = [&](StoragePlace place) {
        std::error_code error;
        // The same place has one name, whatever shortcuts lead to it.
        place.path = std::filesystem::weakly_canonical(place.path, error).string();
        if (std::filesystem::is_directory(place.path, error) && place.path != home) {
            place.header = places.size() == 2 ? tr("Free Up Space") : "";
            places.push_back(std::move(place));
        }
    };
    const char *downloads = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);
    if (downloads) {
        add({.title = tr("Downloads"), .symbol = "arrow.down.circle", .path = downloads});
    }
    add({.title = tr("Caches"), .symbol = "square.stack", .path = g_get_user_cache_dir()});
    add(
        {.title = tr("Packages"),
         .symbol = "archivebox",
         .path = "/var/cache/pacman/pkg",
         .kind = PlaceKind::Packages}
    );
    add(
        {.title = tr("Trash"),
         .symbol = "trash",
         .path = storagePath(g_get_user_data_dir(), "Trash/files"),
         .kind = PlaceKind::Trash}
    );
    return places;
}

std::shared_ptr<SplitViewController>
StorageController::create(const std::shared_ptr<StorageController> &storage) {
    const auto window = std::make_shared<SplitViewController>();
    auto *self = storage.get();
    self->window_ = window;
    self->places_ = PlacesView::create({.open = [self](size_t index) { self->open(self->all_[index]); }});
    setColumns(window, self->places_, self->places_->scroll(), storage);
    const auto add = [&](KeyCommand key, std::function<void()> act) {
        key.handler = [self, act = std::move(act)] {
            if (!self->isCovered()) {
                act();
            }
        };
        window->addKeyCommand(std::move(key));
    };
    for (const char *input : {"w", "q"}) {
        add({.input = input}, self->actions_.close);
    }
    add({.input = "z"}, [self] { self->undo(); });
    add({.input = "r"}, [self] { self->refresh(self->path_); });
    add({.key = Key::Up}, [self] { self->leave(); });
    add({.key = Key::Left, .modifiers = Option}, [self] { self->goBack(); });
    add({.key = Key::Escape, .modifiers = 0}, [self] { self->list_->select(""); });
    for (size_t index = 0; index < self->all_.size(); ++index) {
        add({.input = std::to_string(index + 1)}, [self, index] { self->open(self->all_[index]); });
    }
    for (const Key key : {Key::Delete, Key::ForwardDelete}) {
        add({.key = key, .modifiers = 0}, [self] { self->trashSelected(); });
    }
    return window;
}

StorageController::StorageController(
    StorageActions actions, std::vector<StoragePlace> places, std::string home
)
    : actions_(std::move(actions)), all_(std::move(places)), home_(std::move(home)) {}

void StorageController::stop() {
    stop_.request_stop();
}

void StorageController::viewDidLoad() {
    ViewController::viewDidLoad();
    ground_ = ContentSheet::create();
    view()->addSubview(ground_);
    stack_.emplace(*this, *ground_);
    stack_->setTakeKeyboard([this] { list_->takeKeyboard(); });
    makeContent();
    back_ = std::make_shared<BarButtonItem>(tr("Back"), [this] { goBack(); });
    back_->setImage(
        Image::systemNamed(
            "chevron.backward",
            ImageSymbolConfiguration::withPointSize(barSymbolSize, ImageSymbolWeight::Medium)
        )
    );
    bar_.emplace(
        *this, window_.lock(), ContentBar::Groups{std::make_shared<BarButtonItemGroup>(std::vector{back_})}
    );
    button_ = std::make_shared<BarButtonItem>(tr("Move to Trash"), [this] { clean(); });
    // The disk only when it is asked for, since it takes the longest.
    for (const StoragePlace &place : all_) {
        if (place.path != "/") {
            measure(rootOf(place));
        }
    }
    open(all_.front());
}

void StorageController::makeContent() {
    const auto point = [this](const View *from, const std::string &name) {
        // The pointer may be in one of them before it leaves the other.
        if (name.empty() && from != pointedIn_) {
            return;
        }
        pointedIn_ = from;
        pointed_ = name;
        list_->setPointed(name);
        updateText();
    };
    const auto enter = [this](const std::string &name) {
        if (const auto *item = shown()) {
            const auto child = std::ranges::find(item->children, name, &StorageItem::name);
            if (child != item->children.end() && child->kind == StorageItem::Kind::Folder) {
                visit(root_, storagePath(path_, name));
                list_->takeKeyboard();
            }
        }
    };
    ring_ = StorageRing::create(
        {.point = [this, point](const std::string &name) { point(ring_.get(), name); },
         .press =
             [this, enter](const std::string &name) {
                 // The first press tells which one it is, and the next goes in.
                 list_->selected() == name ? enter(name) : list_->select(name);
             },
         .leave = [this] { leave(); }}
    );
    list_ = StorageList::create(
        {.select = [this] { updateText(); },
         .point = [this, point](const std::string &name) { point(list_.get(), name); },
         .open = enter,
         .leave = [this] { leave(); },
         .showInFolder = [this](const std::string &name) { actions_.showInFolder(storagePath(path_, name)); },
         .trash = [this] { trashSelected(); },
         .canTrash = [this](const std::string &name) { return canTrash(name); }}
    );
    left_ = std::exchange(content_, std::make_shared<Content>(list_, ring_));
}

void StorageController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    bar_->update();
    ground_->place(*view());
    stack_->place(ground_->bounds());
}

const std::string &StorageController::rootOf(const StoragePlace &place) const {
    return place.path != "/" && isInStorage(place.path, home_) ? home_ : place.path;
}

const StorageItem *StorageController::shown() const {
    const auto tree = trees_.find(root_);
    return tree == trees_.end() ? nullptr : tree->second.find(path_);
}

const StoragePlace *StorageController::placeAt(const std::string &path) const {
    const auto found = std::ranges::find(all_, path, &StoragePlace::path);
    return found == all_.end() ? nullptr : &*found;
}

const StoragePlace *StorageController::placeOf(PlaceKind kind) const {
    const auto found = std::ranges::find(all_, kind, &StoragePlace::kind);
    return found == all_.end() ? nullptr : &*found;
}

bool StorageController::canTrash(const std::string &name) const {
    const std::string path = storagePath(path_, name);
    const auto *trash = placeOf(PlaceKind::Trash);
    // Not what the trash is in either, nor the folder of the user.
    return !name.empty() && !(trash && (isInStorage(trash->path, path) || isInStorage(path, trash->path))) &&
           !isInStorage(home_, path) && access(path_.c_str(), W_OK) == 0;
}

void StorageController::measure(const std::string &root) {
    if (!asked_.insert(root).second) {
        return;
    }
    // shortcut: one that is large is measured again only with Control+R; watch the folders if that is missed.
    const auto found = std::make_shared<std::optional<StorageItem>>();
    const auto space = std::make_shared<std::filesystem::space_info>();
    actions_.perform(
        root == "/" || root == home_ ? StorageQueue::Measure : StorageQueue::Refresh,
        [this, root, found, space, stop = stop_.get_token()] {
            std::error_code error;
            *space = std::filesystem::space(home_, error);
            *found = scanStorage(root, stop, [this, root](StorageItem item) {
                actions_.post([this, root, item = std::move(item)] {
                    trees_[root] = {root, item};
                    if (root == root_ && path_ == root_) {
                        update();
                    }
                });
            });
        },
        [this, root, found, space] {
            if (!*found) {
                return;
            }
            free_ = space->available;
            measured_.insert(root);
            trees_[root] = {root, std::move(**found)};
            updatePlaces();
            if (root == root_) {
                update();
            }
        }
    );
}

void StorageController::refresh(const std::string &path) {
    const auto found = std::make_shared<std::optional<StorageItem>>();
    const auto space = std::make_shared<std::filesystem::space_info>();
    actions_.perform(
        StorageQueue::Refresh,
        [this, path, found, space, stop = stop_.get_token()] {
            std::error_code error;
            *space = std::filesystem::space(home_, error);
            *found = scanStorage(path, stop);
        },
        [this, path, found, space] {
            free_ = space->available;
            if (*found) {
                replace(path, *found);
            }
        }
    );
}

void StorageController::replace(const std::string &path, const std::optional<StorageItem> &item) {
    for (auto &[root, tree] : trees_) {
        // One that is still being measured finds it by itself.
        if (measured_.contains(root)) {
            tree.replace(path, item);
        }
    }
    updatePlaces();
    update();
}

void StorageController::open(const StoragePlace &place) {
    visit(rootOf(place), place.path);
}

void StorageController::visit(const std::string &root, const std::string &path, PageWay way) {
    if (root == root_ && path == path_) {
        return;
    }
    if (!path_.empty()) {
        past_.emplace_back(root_, path_);
    }
    show(root, path, path_.empty() ? PageWay::AtOnce : way);
}

void StorageController::goBack() {
    if (past_.empty()) {
        return;
    }
    const auto [root, path] = past_.back();
    past_.pop_back();
    show(root, path, PageWay::Back);
}

void StorageController::leave() {
    if (path_ != root_) {
        const std::string from = nameOf(path_);
        visit(root_, parentOf(path_), PageWay::Back);
        // Where it was, for the arrows to go on from there.
        list_->select(from);
    }
}

void StorageController::show(const std::string &root, const std::string &path, PageWay way) {
    if (way != PageWay::AtOnce) {
        makeContent();
        pointedIn_ = nullptr;
    }
    root_ = root;
    path_ = path;
    pointed_.clear();
    colors_.clear();
    list_->select("");
    list_->setPointed("");
    measure(root_);
    updatePlaces();
    update(true);
    stack_->show(content_, way);
}

void StorageController::update(bool isOther) {
    static const StorageItem nothing;
    const auto *item = shown();
    const StorageItem &folder = item ? *item : nothing;
    colors_ = storageColors(folder, colors_);
    list_->show(folder.children, colors_);
    ring_->show(folder, colors_, isOther);
    updateText();
}

void StorageController::updateText() {
    const auto *place = placeAt(path_);
    const std::string title = place ? place->title : storageTitle({.name = nameOf(path_)});
    const bool isMeasured = measured_.contains(root_);
    bar_->setTitle(
        title,
        !isMeasured ? tr("Measuring…")
        : free_     ? fileSizeText(*free_) + tr(" available")
                    : ""
    );
    const auto *item = shown();
    const std::string &named = pointed_.empty() ? list_->selected() : pointed_;
    const StorageItem *one = nullptr;
    if (item && !named.empty()) {
        const auto child = std::ranges::find(item->children, named, &StorageItem::name);
        one = child == item->children.end() ? nullptr : &*child;
    }
    ring_->setHighlighted(one ? named : "");
    std::string note;
    if (const StorageItem *told = one ? one : item; told && isMeasured) {
        note = countText(told->count) + (told->count == 1 ? tr(" file") : tr(" files"));
        if (told->unread) {
            note += " · " + countText(told->unread) +
                    (told->unread == 1 ? tr(" protected folder") : tr(" protected folders"));
        }
    }
    const bool isEmpty = isMeasured && (!item || item->size == 0);
    ring_->setText(
        one       ? fileSizeText(one->size)
        : isEmpty ? tr("Empty")
        : item    ? fileSizeText(item->size)
                  : "",
        one ? storageTitle(*one) : title,
        isEmpty ? "" : note
    );
    back_->setEnabled(!past_.empty());
    const auto kind = place ? place->kind : PlaceKind::Folder;
    button_->setTitle(
        kind == PlaceKind::Trash      ? tr("Empty Trash")
        : kind == PlaceKind::Packages ? tr("Clean Up")
                                      : tr("Move to Trash")
    );
    button_->setEnabled(!isCleaning_ && (kind == PlaceKind::Folder ? canTrash(list_->selected()) : !isEmpty));
    showUsable(*navigationItem(), {button_});
}

void StorageController::updatePlaces() {
    std::vector<PlaceRow> rows;
    for (const StoragePlace &place : all_) {
        const std::string &root = rootOf(place);
        const auto tree = trees_.find(root);
        const auto *item =
            tree != trees_.end() && measured_.contains(root) ? tree->second.find(place.path) : nullptr;
        rows.push_back(
            {.title = place.title,
             .symbol = place.symbol,
             .header = place.header,
             .detail = item ? fileSizeText(item->size) : "",
             .isTinted = true,
             .isSelected = place.path == path_}
        );
    }
    places_->setRows(std::move(rows));
}

void StorageController::trashSelected() {
    const std::string name = list_->selected();
    if (!canTrash(name)) {
        return;
    }
    // What begins with a dot is how the programs keep what they need, but for what they can make again.
    const std::string path = storagePath(path_, name);
    const auto isKept = [&] {
        const auto own = std::filesystem::path(path).lexically_relative(home_);
        const std::string caches = g_get_user_cache_dir();
        return !(path != caches && isInStorage(path, caches)) &&
               std::ranges::any_of(own, [](const auto &part) {
                   return part.string().starts_with(".") && part != "..";
               });
    };
    if (isInStorage(path, home_) && isKept()) {
        ask(tr("Move “") + storageTitle({.name = name}) + tr("” to the trash?"),
            tr("A program may keep its settings or your data there. It can come back until the trash is "
               "emptied."),
            tr("Move to Trash"),
            [this, path] { trash(path); });
        return;
    }
    trash(path);
}

void StorageController::trash(const std::string &path) {
    const auto outcome = std::make_shared<FileOutcome>();
    actions_.perform(
        StorageQueue::Change,
        [path, outcome] { *outcome = trashFiles({uriOf(path)}); },
        [this, path, outcome] {
            if (outcome->change.places.empty()) {
                tell(tr("It is not in the trash"), outcome->problem);
                return;
            }
            undo_.push_back(outcome->change);
            // The next one is selected, to go on.
            const auto *item = path_ == parentOf(path) ? shown() : nullptr;
            std::string next;
            if (item && list_->selected() == nameOf(path)) {
                const auto child = std::ranges::find(item->children, nameOf(path), &StorageItem::name);
                if (child != item->children.end() && std::next(child) != item->children.end()) {
                    next = std::next(child)->name;
                }
            }
            replace(path, std::nullopt);
            if (!next.empty()) {
                list_->select(next);
            }
            if (const auto *trash = placeOf(PlaceKind::Trash)) {
                refresh(trash->path);
            }
        }
    );
}

void StorageController::undo() {
    if (undo_.empty()) {
        return;
    }
    const FileChange change = undo_.back();
    undo_.pop_back();
    const auto outcome = std::make_shared<FileOutcome>();
    actions_.perform(
        StorageQueue::Change,
        [change, outcome] { *outcome = undoChange(change); },
        [this, change, outcome] {
            if (!outcome->problem.empty()) {
                tell(tr("It is not back"), outcome->problem);
            }
            for (const FileChange::Place &place : change.places) {
                g_autofree char *path = g_filename_from_uri(place.from.c_str(), nullptr, nullptr);
                if (path) {
                    refresh(path);
                }
            }
            if (const auto *trash = placeOf(PlaceKind::Trash)) {
                refresh(trash->path);
            }
        }
    );
}

void StorageController::clean() {
    const auto *place = placeAt(path_);
    if (!place || place->kind == PlaceKind::Folder) {
        trashSelected();
        return;
    }
    const bool isTrash = place->kind == PlaceKind::Trash;
    const auto act = [this, isTrash, path = place->path] {
        const auto problem = std::make_shared<std::string>();
        isCleaning_ = true;
        updateText();
        actions_.perform(
            StorageQueue::Change,
            [this, isTrash, path, problem] {
                FileTask task;
                *problem = isTrash ? deleteFiles(trashedUris(path), task).problem : actions_.cleanPackages();
            },
            [this, isTrash, path, problem] {
                isCleaning_ = false;
                if (isTrash) {
                    undo_.clear();
                }
                if (!problem->empty()) {
                    tell(
                        isTrash ? tr("Not everything was deleted") : tr("The packages are still there"),
                        *problem
                    );
                }
                updateText();
                refresh(path);
            }
        );
    };
    if (isTrash) {
        ask(tr("Empty the trash?"), tr("You can’t undo this action."), tr("Empty Trash"), act);
    } else {
        ask(tr("Clean up the packages?"),
            tr("The last version of each one stays. To go back to an older one it has to be downloaded "
               "again."),
            tr("Clean Up"),
            act);
    }
}

void StorageController::ask(
    const std::string &title, const std::string &message, const std::string &button, std::function<void()> act
) {
    const auto alert = AlertController::create(title, message);
    alert->addAction(AlertAction::create(tr("Cancel"), AlertAction::Style::Cancel));
    alert->addAction(
        AlertAction::create(button, AlertAction::Style::Destructive, [act = std::move(act)](AlertAction &) {
            act();
        })
    );
    present(alert);
}

void StorageController::tell(const std::string &title, const std::string &problem) {
    const auto alert = AlertController::create(title, problem);
    alert->addAction(AlertAction::create("OK", AlertAction::Style::Cancel));
    present(alert);
}

bool StorageController::isCovered() const {
    const auto window = window_.lock();
    return presentedViewController() || (window && window->presentedViewController());
}

} // namespace dewmorph
