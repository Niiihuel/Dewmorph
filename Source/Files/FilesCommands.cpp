//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/Archives.h"
#include "Appearance/AppearanceService.h"
#include "Files/FilesController.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <array>
#include <ranges>

// What the user does with the files, and the menus for it.
namespace dewmorph {
namespace {
using namespace morphglass;
using Elements = std::vector<std::shared_ptr<MenuElement>>;

constexpr size_t mostUndone = 50;
// Each one is a window.
constexpr size_t mostInfo = 10;

struct Order {
    FileOrder order;
    const char *title;
};

constexpr std::array orders{
    Order{FileOrder::Name, "Name"},
    Order{FileOrder::Kind, "Kind"},
    Order{FileOrder::Modified, "Date Modified"},
    Order{FileOrder::Size, "Size"}
};

std::shared_ptr<const Image> symbol(const std::string &name) {
    return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(14, ImageSymbolWeight::Medium));
}

// A part of a menu, with a line around it.
std::shared_ptr<Menu> part(Elements elements) {
    return Menu::create("", nullptr, "", MenuOptions::DisplayInline, std::move(elements));
}

std::shared_ptr<Action> action(const char *title, const char *image, std::function<void()> act) {
    return Action::create(title, symbol(image), "", [act = std::move(act)](Action &) { act(); });
}

std::shared_ptr<Action> destructive(const char *title, std::function<void()> act) {
    const auto made = action(title, "trash", std::move(act));
    made->setAttributes(MenuElementAttributes::Destructive);
    return made;
}

} // namespace

// MARK: Changes

std::vector<std::string> FilesController::selectedUris() const {
    std::vector<std::string> uris;
    for (const FileEntry &entry : files()->selected()) {
        uris.push_back(entry.uri);
    }
    return uris;
}

void FilesController::change(
    const std::string &title,
    const std::string &problem,
    const std::string &progress,
    std::function<FileOutcome(FileTask &)> work,
    bool selects,
    std::function<void()> lacksPassword
) {
    const auto job = std::make_shared<Job>();
    job->title = progress;
    job->task = std::make_shared<FileTask>([this, post = actions_.post, job = std::weak_ptr(job)] {
        post([this, job] {
            if (const auto own = job.lock()) {
                own->isLong = true;
                updateProgress();
            }
        });
    });
    jobs_.push_back(job);
    const auto outcome = std::make_shared<FileOutcome>();
    actions_.perform(
        FilesQueue::Change,
        [outcome, work = std::move(work), task = job->task] { *outcome = work(*task); },
        [this, outcome, job, title, problem, selects, lacksPassword, id = panes_[active_].id] {
            std::erase(jobs_, job);
            updateProgress();
            if (!outcome->change.places.empty() && !title.empty()) {
                undo_.push_back({title, outcome->change});
                if (undo_.size() > mostUndone) {
                    undo_.erase(undo_.begin());
                }
            }
            if (Pane *pane = findPane(id); pane && selects) {
                pane->wanted.clear();
                for (const FileChange::Place &place : outcome->change.places) {
                    pane->wanted.push_back(place.to);
                }
            }
            refresh();
            if (isSearching()) {
                search();
            }
            if (outcome->needsPassword && lacksPassword) {
                lacksPassword();
            } else if (!outcome->problem.empty()) {
                tell(problem, outcome->problem);
            }
        }
    );
}

void FilesController::updateProgress() {
    const bool isSeen = !jobs_.empty() && jobs_.front()->isLong && !jobs_.front()->title.empty();
    if (isSeen) {
        const Job &job = *jobs_.front();
        card_->show(job.title, job.task->done(), job.task->total());
    }
    if (isSeen == card_->isHidden()) {
        card_->setHidden(!isSeen);
    }
}

void FilesController::undo() {
    if (undo_.empty()) {
        return;
    }
    const Done last = undo_.back();
    undo_.pop_back();
    change("", tr("Not everything is as it was"), tr("Undoing…"), [change = last.change](FileTask &) {
        return undoChange(change);
    });
}

void FilesController::openSelected() {
    const auto selected = files()->selected();
    if (selected.size() == 1 && selected.front().isFolder) {
        if (shownWay() == FilesWay::Columns) {
            goAcross(panes_[active_].id, 1);
        } else {
            go(selected.front().uri);
        }
        return;
    }
    if (chooseButton_) {
        choose();
        return;
    }
    std::vector<std::string> uris;
    for (const FileEntry &entry : selected) {
        if (entry.isFolder) {
            actions_.openWindow(entry.uri);
        } else if (isArchive(entry.type) && !isTrash()) {
            extract(entry.uri, "");
        } else {
            uris.push_back(entry.uri);
        }
    }
    openEach(uris);
}

void FilesController::openEach(const std::vector<std::string> &uris, const std::string &program) {
    const auto problem = std::make_shared<std::string>();
    actions_.perform(
        FilesQueue::Read,
        [problem, uris, program] {
            if (!program.empty()) {
                *problem = openFilesWith(uris, program);
                return;
            }
            for (const std::string &uri : uris) {
                const std::string one = openFile(uri);
                *problem = problem->empty() ? one : *problem;
            }
        },
        [this, problem] {
            if (!problem->empty()) {
                tell(tr("It cannot be opened"), *problem);
            }
        }
    );
}

void FilesController::copySelected(bool isCut) {
    if (auto uris = selectedUris(); !uris.empty()) {
        actions_.copy({std::move(uris), isCut});
    }
}

std::vector<std::string> FilesController::pathUris() const {
    auto uris = selectedUris();
    if (uris.empty() && !isTag() && folder().uri != recentFolder) {
        uris.push_back(folder().uri);
    }
    return uris;
}

void FilesController::copyPath() {
    std::string text;
    for (const std::string &uri : pathUris()) {
        text += (text.empty() ? "" : "\n") + pathText(uri);
    }
    if (!text.empty()) {
        actions_.copyText(text);
    }
}

void FilesController::togglePath() {
    pathBar_->endEditing();
    changeLook([](FilesLook &look) { look.showsPath = !look.showsPath; });
}

void FilesController::writePath() {
    if (!look_.showsPath) {
        togglePath();
    }
    view()->layoutIfNeeded();
    pathBar_->beginEditing();
}

void FilesController::goTo(const std::string &text) {
    const auto found = std::make_shared<FoundPlace>();
    actions_.perform(
        FilesQueue::Read,
        [found, text, folder = folder().uri] { *found = findPlace(text, folder); },
        [this, found] {
            if (found->problem.empty()) {
                go(found->folder, found->file);
            } else {
                tell(tr("It is not there"), found->problem);
            }
        }
    );
}

bool FilesController::takesFiles() const {
    return !isTag() && !isTrash() && folder().uri != recentFolder;
}

void FilesController::put(
    const std::vector<std::string> &uris, const std::string &folder, bool isMoved, bool selects
) {
    change(
        isMoved ? tr("Move") : tr("Copy"),
        isMoved ? tr("Not everything was moved") : tr("Not everything was copied"),
        (isMoved ? tr("Moving ") : tr("Copying ")) + fileCountText(uris.size()),
        [uris, folder, isMoved](FileTask &task) { return copyFiles(uris, folder, isMoved, task); },
        selects
    );
}

void FilesController::paste(bool isMoved) {
    const FileClip clip = actions_.copied();
    if (clip.uris.empty() || !takesFiles()) {
        return;
    }
    const bool moves = isMoved || clip.isCut;
    if (moves) {
        // They are not there any longer to be pasted again.
        actions_.copy({});
    }
    put(clip.uris, folder().uri, moves, true);
}

void FilesController::duplicate() {
    if (const auto uris = selectedUris(); !uris.empty() && takesFiles()) {
        put(uris, folder().uri, false, true);
    }
}

void FilesController::makeAlias() {
    if (const auto uris = selectedUris(); !uris.empty() && takesFiles()) {
        change(
            tr("Make Alias"),
            tr("Not every alias was made"),
            "",
            [uris, folder = folder().uri](FileTask &) { return linkFiles(uris, folder); },
            true
        );
    }
}

void FilesController::newFolder() {
    if (!takesFiles()) {
        return;
    }
    panes_[active_].renamesWanted = true;
    change(
        tr("New Folder"),
        tr("There is no new folder"),
        "",
        [folder = folder().uri](FileTask &) { return makeFolder(folder); },
        true
    );
}

void FilesController::compressSelected() {
    const auto uris = selectedUris();
    if (uris.empty() || !takesFiles() || isSearching()) {
        return;
    }
    change(
        tr("Compress"),
        tr("It cannot be compressed"),
        tr("Compressing ") + fileCountText(uris.size()),
        [uris](FileTask &task) { return compressFiles(uris, task); },
        true
    );
}

void FilesController::extract(const std::string &uri) {
    extract(uri, "");
}

void FilesController::extract(const std::string &uri, const std::string &password) {
    const std::string name = pathOf(uri).back().title;
    const auto ask = [this, uri, name, isWrong = !password.empty()] {
        const auto alert = AlertController::create(
            "“" + name + tr("” has a password"),
            isWrong ? tr("That was not it.") : tr("It is needed to extract what is in it.")
        );
        const auto field = alert->addTextField([](const std::shared_ptr<TextField> &field) {
            field->setPlaceholder(tr("Password"));
            field->setSecureTextEntry(true);
        });
        alert->addAction(AlertAction::create(tr("Cancel"), AlertAction::Style::Cancel));
        const auto go = AlertAction::create(
            tr("Extract"), AlertAction::Style::Default, [this, uri, field](AlertAction &) {
                extract(uri, field->text());
            }
        );
        alert->addAction(go);
        alert->setPreferredAction(go);
        present(alert);
    };
    change(
        tr("Extract"),
        "“" + name + tr("” cannot be extracted"),
        tr("Extracting “") + name + "”",
        [uri, password](FileTask &task) { return extractArchive(uri, password, task); },
        true,
        ask
    );
}

void FilesController::rename(const FileEntry &entry, const std::string &name) {
    change(
        tr("Rename"),
        "“" + entry.name + tr("” keeps its name"),
        "",
        [uri = entry.uri, name](FileTask &) { return renameFile(uri, name); },
        true
    );
}

void FilesController::trashSelected() {
    const auto uris = selectedUris();
    if (uris.empty()) {
        return;
    }
    if (isTrash()) {
        deleteForGood(uris, tr("Delete ") + fileCountText(uris.size()) + tr(" for good?"));
        return;
    }
    change(tr("Move to Trash"), tr("Not everything is in the trash"), "", [uris](FileTask &) {
        return trashFiles(uris);
    });
}

void FilesController::turnSelected() {
    change(tr("Rotate"), tr("Not every picture was rotated"), "", [uris = selectedUris()](FileTask &) {
        return turnPictures(uris, true);
    });
}

void FilesController::toggleTag(const std::string &tag) {
    const auto selected = files()->selected();
    // As in the Finder: all of them get it, unless they all have it.
    const bool isAdded =
        !std::ranges::all_of(selected, [&](const FileEntry &entry) { return isAmong(entry.tags, tag); });
    change("", tr("Not everything has the tag"), "", [selected, tag, isAdded](FileTask &) {
        FileOutcome outcome;
        for (const FileEntry &entry : selected) {
            auto tags = entry.tags;
            std::erase(tags, tag);
            if (isAdded) {
                tags.push_back(tag);
            }
            const std::string problem = setTags(entry.uri, tags);
            outcome.problem = outcome.problem.empty() ? problem : outcome.problem;
        }
        return outcome;
    });
}

void FilesController::showInfo() {
    auto uris = selectedUris();
    if (uris.empty() && takesFiles()) {
        uris.push_back(folder().uri);
    }
    for (const std::string &uri : uris | std::views::take(mostInfo)) {
        actions_.openInfo(uri);
    }
}

// MARK: Choosing

bool FilesController::isOffered(const FileEntry &entry) const {
    const auto &request = actions_.request;
    if (!request || entry.isFolder) {
        return true;
    }
    return request->kind != FileRequest::Kind::Folder &&
           (request->filters.empty() || request->filters[filter_].has(entry));
}

void FilesController::updateFilters() {
    std::vector<std::shared_ptr<MenuElement>> all;
    const auto &filters = actions_.request->filters;
    for (size_t index = 0; index < filters.size(); ++index) {
        const auto each = Action::create(filters[index].name, [this, index](Action &) {
            filter_ = index;
            updateFilters();
            updateAll();
        });
        each->setState(index == filter_ ? MenuElementState::On : MenuElementState::Off);
        all.push_back(each);
    }
    filterButton_->setMenu(Menu::create(std::move(all)));
}

void FilesController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    askNameAtFirst();
}

void FilesController::askNameAtFirst() {
    if (!isNameAsked_ && isSaving() && view()->window() && !folder().title.empty() && takesFiles()) {
        isNameAsked_ = true;
        askName();
    }
}

bool FilesController::isSaving() const {
    return actions_.request && actions_.request->kind == FileRequest::Kind::Save;
}

void FilesController::askName() {
    const auto alert = AlertController::create(tr("Save in “") + folder().title + "”", "");
    const auto field = alert->addTextField([this](const std::shared_ptr<TextField> &field) {
        field->setPlaceholder(tr("Name"));
        field->setAccessibilityLabel(tr("Name"));
        field->setText(name_);
    });
    const auto save =
        AlertAction::create(actions_.request->button, AlertAction::Style::Default, [this](AlertAction &) {
            chooseName(name_);
        });
    save->setEnabled(!name_.empty());
    field->addAction(
        [this, save = std::weak_ptr(save), field = field.get()](const auto &) {
            name_ = field->text();
            if (const auto button = save.lock()) {
                button->setEnabled(!name_.empty());
            }
        },
        ControlEvent::EditingChanged
    );
    alert->addAction(save);
    alert->setPreferredAction(save);
    // The window is under it, to go to another one and save there.
    alert->addAction(AlertAction::create(tr("Choose Another Folder"), AlertAction::Style::Default));
    alert->addAction(AlertAction::create(tr("Cancel"), AlertAction::Style::Cancel, [this](AlertAction &) {
        actions_.close();
    }));
    present(alert, true, [field](bool) {
        // All of it but for what tells its kind.
        const std::string text = field->text();
        const size_t dot = text.rfind('.');
        field->setSelectedTextRange({0, dot == std::string::npos || dot == 0 ? text.size() : dot});
    });
}

void FilesController::updateChooser() {
    if (!chooseButton_) {
        return;
    }
    const FileRequest &request = *actions_.request;
    const auto selected = files()->selected();
    const auto folders = static_cast<size_t>(std::ranges::count(selected, true, &FileEntry::isFolder));
    const bool isOne = selected.size() == 1;
    bool canChoose = false;
    switch (request.kind) {
        case FileRequest::Kind::Open:
            // Or to go into one.
            canChoose = isOne || (request.isMultiple && !selected.empty() && folders == 0);
            break;
        case FileRequest::Kind::Folder:
            canChoose = selected.empty() ? takesFiles() : isOne || request.isMultiple;
            break;
        case FileRequest::Kind::Save:
            canChoose = takesFiles();
    }
    chooseButton_->setEnabled(canChoose);
    // Its words are not read on the blue while it is disabled.
    chooseButton_->setProminent(canChoose);
    if (folderButton_) {
        folderButton_->setEnabled(takesFiles());
    }
}

void FilesController::choose() {
    if (!chooseButton_->isEnabled()) {
        return;
    }
    const FileRequest &request = *actions_.request;
    const auto selected = files()->selected();
    if (isSaving()) {
        askName();
    } else if (request.kind == FileRequest::Kind::Open && selected.front().isFolder) {
        openSelected();
    } else {
        actions_.answer({selected.empty() ? std::vector{folder().uri} : selectedUris(), filter_});
    }
}

void FilesController::chooseName(const std::string &name) {
    if (name.find('/') != std::string::npos || name == "." || name == "..") {
        tell(
            "“" + name + tr("” cannot be its name"),
            tr("A name has no slashes, and is not only dots."),
            [this] { askName(); }
        );
        return;
    }

    struct Found {
        std::string uri;
        bool isThere = false;
        bool isFolder = false;
    };

    const auto found = std::make_shared<Found>();
    actions_.perform(
        FilesQueue::Read,
        [found, name, folder = folder().uri] {
            g_autoptr(GFile) parent = g_file_new_for_uri(folder.c_str());
            g_autoptr(GFile) file = g_file_get_child(parent, name.c_str());
            g_autofree char *uri = g_file_get_uri(file);
            found->uri = uri;
            const GFileType type = g_file_query_file_type(file, G_FILE_QUERY_INFO_NONE, nullptr);
            found->isThere = type != G_FILE_TYPE_UNKNOWN;
            found->isFolder = type == G_FILE_TYPE_DIRECTORY;
        },
        [this, found, name] {
            if (found->isFolder) {
                go(found->uri);
                return;
            }
            const auto answer = [this, found] { actions_.answer({{found->uri}, filter_}); };
            if (!found->isThere) {
                answer();
                return;
            }
            const auto alert = AlertController::create(
                "“" + name + tr("” is already there. Do you want to replace it?"),
                tr("What it has now will be lost.")
            );
            alert->addAction(
                AlertAction::create(tr("Cancel"), AlertAction::Style::Cancel, [this](AlertAction &) {
                    askName();
                })
            );
            alert->addAction(
                AlertAction::create(tr("Replace"), AlertAction::Style::Destructive, [answer](AlertAction &) {
                    answer();
                })
            );
            present(alert);
        }
    );
}

// MARK: Dragging

const FileEntry *FilesController::findEntry(const std::string &uri) const {
    for (const Pane &pane : panes_) {
        const auto &entries = pane.files->entries();
        if (const auto found = std::ranges::find(entries, uri, &FileEntry::uri); found != entries.end()) {
            return &*found;
        }
    }
    return nullptr;
}

DropOperation FilesController::propose(const std::string &to, const DragSession &session) {
    if (to == recentFolder || to.starts_with(tagScheme)) {
        return DropOperation::Cancel;
    }
    // Those of another program may be known only once they are let go of. They stay where they are.
    if (!session.isLocal() && chooseButton_) {
        return DropOperation::Cancel;
    }
    if (!session.isLocal()) {
        return to == trashFolder ? DropOperation::Cancel : DropOperation::Copy;
    }
    if (isTrash()) {
        return DropOperation::Cancel;
    }
    if (to == trashFolder) {
        return DropOperation::Move;
    }
    std::string disk;
    if (const auto pane = std::ranges::find(panes_, to, [](const Pane &pane) { return pane.folder.uri; });
        pane != panes_.end()) {
        disk = pane->folder.disk;
    } else if (const FileEntry *entry = findEntry(to)) {
        disk = entry->disk;
    } else if (const auto place = std::ranges::find(usual_, to, &FolderPlace::uri); place != usual_.end()) {
        disk = place->disk;
    }
    bool isThere = true;
    bool isMoved = !disk.empty() && !actions_.isCopying();
    for (const DragItem &item : session.items()) {
        const std::string &uri = item.item.url;
        if (uri == to) {
            return DropOperation::Cancel;
        }
        isThere = isThere && uri.starts_with(to) && uri.rfind('/') == to.size() - (to.ends_with('/') ? 1 : 0);
        const FileEntry *entry = findEntry(uri);
        // To another disk it is a copy, as in the Finder.
        isMoved = isMoved && entry && entry->disk == disk;
    }
    return isThere && isMoved ? DropOperation::Cancel : isMoved ? DropOperation::Move : DropOperation::Copy;
}

void FilesController::drop(const std::string &to, const DragSession &session) {
    const DropOperation operation = propose(to, session);
    std::vector<std::string> uris;
    for (const DragItem &item : session.items()) {
        // Another program may give words, which are not files.
        for (const std::string &uri : FileClip::parse(item.item.url).uris) {
            uris.push_back(uri);
        }
    }
    if (operation == DropOperation::Cancel || uris.empty()) {
        return;
    }
    if (to == trashFolder) {
        change(tr("Move to Trash"), tr("Not everything is in the trash"), "", [uris](FileTask &) {
            return trashFiles(uris);
        });
        return;
    }
    put(uris, to, operation == DropOperation::Move, to == folder().uri);
}

void FilesController::deleteForGood(std::vector<std::string> uris, const std::string &question) {
    if (uris.empty()) {
        return;
    }
    const auto alert = AlertController::create(question, tr("You can’t undo this action."));
    alert->addAction(AlertAction::create(tr("Cancel"), AlertAction::Style::Cancel));
    alert->addAction(
        AlertAction::create(
            tr("Delete"), AlertAction::Style::Destructive, [this, uris = std::move(uris)](AlertAction &) {
                change(
                    "",
                    tr("Not everything was deleted"),
                    tr("Deleting ") + fileCountText(uris.size()),
                    [uris](FileTask &task) { return deleteFiles(uris, task); }
                );
            }
        )
    );
    present(alert);
}

void FilesController::tell(const std::string &title, const std::string &problem, std::function<void()> then) {
    const auto alert = AlertController::create(title, problem);
    alert->addAction(AlertAction::create("OK", AlertAction::Style::Cancel, [then](AlertAction &) {
        if (then) {
            then();
        }
    }));
    present(alert);
}

// MARK: Menus

std::shared_ptr<Menu> FilesController::orderMenu() {
    std::vector<std::shared_ptr<MenuElement>> all;
    for (const Order &each : orders) {
        const auto action =
            Action::create(tr(each.title), [this, order = each.order](Action &) { sortBy(order); });
        action->setState(each.order == look_.order ? MenuElementState::On : MenuElementState::Off);
        all.push_back(action);
    }
    return Menu::create(std::move(all));
}

const std::vector<FileProgram> &FilesController::programs(const std::string &type) {
    const auto [found, isNew] = programs_.try_emplace(type);
    if (isNew) {
        // Of the lists that GIO has in memory. A menu cannot wait for another thread.
        found->second = programsFor(type);
    }
    return found->second;
}

std::shared_ptr<Menu> FilesController::programMenu(const FileEntry &entry) {
    Elements all;
    for (const FileProgram &program : programs(entry.type)) {
        const bool isUsual = all.empty();
        all.push_back(
            Action::create(
                program.name + (isUsual ? tr(" (default)") : ""),
                [this, id = program.id](Action &) { openEach(selectedUris(), id); }
            )
        );
    }
    return Menu::create(tr("Open With"), symbol("square.on.square"), "", MenuOptions::None, std::move(all));
}

std::shared_ptr<Menu> FilesController::tagMenu(const std::vector<FileEntry> &entries) {
    Elements all;
    for (const char *tag : fileTags) {
        const auto image = symbol("circle.fill")->withTintColor(tagColor(tag));
        const auto one = Action::create(tr(tag), image, "", [this, tag](Action &) { toggleTag(tag); });
        const bool isOn =
            std::ranges::all_of(entries, [&](const FileEntry &entry) { return isAmong(entry.tags, tag); });
        one->setState(isOn ? MenuElementState::On : MenuElementState::Off);
        all.push_back(one);
    }
    return Menu::create(tr("Tags"), symbol("tag"), "", MenuOptions::None, std::move(all));
}

std::shared_ptr<Menu> FilesController::shareMenu(const std::vector<FileEntry> &entries) {
    Elements all;
    const bool areFiles = std::ranges::all_of(entries, [](const FileEntry &entry) {
        return !entry.isFolder && entry.uri.starts_with("file:");
    });
    if (areFiles && canMail()) {
        all.push_back(action(tr("Mail"), "envelope", [this] {
            std::vector<std::string> paths;
            for (const std::string &uri : selectedUris()) {
                paths.push_back(pathText(uri));
            }
            mail(paths);
        }));
    }
    all.push_back(action(tr("Copy"), "doc.on.doc", [this] { copySelected(false); }));
    return Menu::create(std::move(all));
}

std::shared_ptr<Menu> FilesController::trashMenu() {
    if (files()->selected().empty()) {
        const auto empty = destructive(tr("Empty Trash"), [this] {
            std::vector<std::string> all;
            for (const FileEntry &entry : folder().entries) {
                all.push_back(entry.uri);
            }
            deleteForGood(all, tr("Empty the trash?"));
        });
        empty->setAttributes(
            folder().entries.empty() ? MenuElementAttributes::Disabled : MenuElementAttributes::Destructive
        );
        return Menu::create(Elements{empty});
    }
    return Menu::create(
        Elements{
            action(
                tr("Put Back"),
                "arrow.uturn.backward",
                [this] {
                    change(
                        tr("Put Back"),
                        tr("Not everything is back"),
                        "",
                        [uris = selectedUris()](FileTask &) { return putBackFiles(uris); }
                    );
                }
            ),
            destructive(tr("Delete Immediately"), [this] { trashSelected(); })
        }
    );
}

std::shared_ptr<Menu> FilesController::folderMenu() {
    const auto hidden = action(tr("Show Hidden Files"), "folder", [this] {
        changeLook([](FilesLook &look) { look.showsHidden = !look.showsHidden; });
    });
    hidden->setState(look_.showsHidden ? MenuElementState::On : MenuElementState::Off);
    Elements all;
    if (takesFiles()) {
        all.push_back(part({action(tr("New Folder"), "folder.badge.plus", [this] { newFolder(); })}));
        all.push_back(part({action(tr("Get Info"), "info.circle", [this] { showInfo(); })}));
        all.push_back(part({action(tr("Paste"), "doc.on.clipboard", [this] { paste(false); })}));
    }
    if (!undo_.empty()) {
        const std::string title = tr("Undo ") + undo_.back().title;
        all.push_back(part({action(title.c_str(), "arrow.uturn.backward", [this] { undo(); })}));
    }
    const auto order = orderMenu();
    all.push_back(
        part({Menu::create(tr("Sort By"), symbol("arrow.up.arrow.down"), "", MenuOptions::None, order->children())})
    );
    const auto path = action(tr("Show Path Bar"), "chevron.right", [this] { togglePath(); });
    path->setState(look_.showsPath ? MenuElementState::On : MenuElementState::Off);
    if (!pathUris().empty()) {
        all.push_back(part({action(tr("Copy Path"), "link", [this] { copyPath(); })}));
    }
    all.push_back(part({action(tr("New Tab"), "plus", [this] { openTab(folder().uri); }), hidden, path}));
    return Menu::create(std::move(all));
}

std::shared_ptr<Menu> FilesController::pathMenu(const std::string &uri) {
    Elements all;
    // The last one may be a file.
    if (const FileEntry *entry = findEntry(uri); !entry || entry->isFolder) {
        all.push_back(action(tr("Open in New Tab"), "plus", [this, uri] { openTab(uri); }));
        all.push_back(action(tr("Open in New Window"), "plus.square.on.square", [this, uri] {
            actions_.openWindow(uri);
        }));
    }
    all.push_back(action(tr("Copy Path"), "link", [this, uri] { actions_.copyText(pathText(uri)); }));
    return Menu::create(std::move(all));
}

std::shared_ptr<Menu> FilesController::menu() {
    const auto selected = files()->selected();
    if (isTrash()) {
        return trashMenu();
    }
    if (selected.empty()) {
        return folderMenu();
    }
    const bool isOne = selected.size() == 1;
    const FileEntry &first = selected.front();
    const bool isPacked =
        std::ranges::all_of(selected, [](const FileEntry &entry) { return isArchive(entry.type); });
    Elements opening{
        action(isPacked ? tr("Extract") : tr("Open"), "arrow.up.left.and.arrow.down.right", [this] {
            openSelected();
        })
    };
    if (isOne && first.isFolder) {
        opening.push_back(action(tr("Open in New Tab"), "plus", [this, uri = first.uri] { openTab(uri); }));
        opening.push_back(action(tr("Open in New Window"), "plus.square.on.square", [this, uri = first.uri] {
            actions_.openWindow(uri);
        }));
    } else if (
        std::ranges::all_of(selected, [&](const FileEntry &entry) { return entry.type == first.type; }) &&
        !programs(first.type).empty()
    ) {
        opening.push_back(programMenu(first));
    }
    if (isOne && !takesFiles()) {
        opening.push_back(action(tr("Show in Its Folder"), "folder", [this, uri = first.uri] {
            go(uri.substr(0, uri.rfind('/')), uri);
        }));
    }
    Elements seeing{
        action(tr("Get Info"), "info.circle", [this] { showInfo(); }),
        action(tr("Quick Look"), "magnifyingglass", [this] { peek(); })
    };
    Elements changing;
    if (isOne && first.canRename && shownWay() != FilesWay::Gallery) {
        changing.push_back(action(tr("Rename"), "pencil", [this] { files()->beginRenaming(); }));
    }
    if (std::ranges::all_of(selected, [](const FileEntry &entry) { return canTurn(entry.type); })) {
        changing.push_back(action(tr("Rotate Left"), "rotate.left", [this] { turnSelected(); }));
    }
    if (takesFiles()) {
        changing.push_back(action(tr("Duplicate"), "plus.square.on.square", [this] { duplicate(); }));
        changing.push_back(action(tr("Make Alias"), "arrowshape.turn.up.right", [this] { makeAlias(); }));
    }
    if (takesFiles() && !isSearching()) {
        const std::string title = tr("Compress ") + (isOne ? "“" + first.name + "”"
                                                           : std::to_string(selected.size()) + tr(" Items"));
        changing.push_back(action(title.c_str(), "archivebox", [this] { compressSelected(); }));
    }
    changing.push_back(tagMenu(selected));
    if (isOne && first.type.starts_with("image/") && first.uri.starts_with("file:")) {
        changing.push_back(action(tr("Set Desktop Picture"), "photo", [uri = first.uri] {
            chooseWallpaper(pathText(uri));
        }));
    }
    return Menu::create(
        Elements{
            part(std::move(opening)),
            part(std::move(seeing)),
            part(std::move(changing)),
            part(
                {action(tr("Cut"), "scissors", [this] { copySelected(true); }),
                 action(tr("Copy"), "doc.on.doc", [this] { copySelected(false); }),
                 action(tr("Copy Path"), "link", [this] { copyPath(); })}
            ),
            part({destructive(tr("Move to Trash"), [this] { trashSelected(); })})
        }
    );
}

} // namespace dewmorph
