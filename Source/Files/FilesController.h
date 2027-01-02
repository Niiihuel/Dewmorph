//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Drives/DriveService.h"
#include "Files/FilePreview.h"
#include "Files/FileRequest.h"
#include "Files/FilesParts.h"
#include "Files/FilesView.h"
#include "Files/Folder.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Windows/PageStack.h"
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class ScrollView;
class SegmentedControl;
} // namespace morphglass

namespace dewmorph {

// Each has a thread of its own: a long copy does not keep a folder from opening.
enum class FilesQueue { Read, Change, Draw, Search };

inline constexpr size_t filesQueueCount = 4;

// How the folders are shown, which is kept.
struct FilesLook {
    FilesWay way = FilesWay::Icons;
    bool showsHidden = false;
    FileOrder order = FileOrder::Name;
    bool isAscending = true;
    // At the foot of the window.
    bool showsPath = true;
};

struct FilesActions {
    // Does the work away from the main thread, and then `done` on it.
    std::function<void(FilesQueue queue, std::function<void()> work, std::function<void()> done)> perform;
    // From any thread, later on the main one.
    std::function<void(std::function<void()> act)> post;
    // To call `refresh` when what is in one of the folders changes.
    std::function<void(const std::vector<std::string> &uris)> watch;
    std::function<void(const FileClip &clip)> copy;
    std::function<FileClip()> copied;
    std::function<void(const std::string &text)> copyText;
    // Its folder comes later, for `go`.
    std::function<void(const std::string &drive)> showDrive;
    std::function<void(const std::string &drive)> ejectDrive;
    std::function<void(const FilesLook &look)> keep;
    std::function<void(const std::string &uri)> openWindow;
    // What there is to know of it, in one.
    std::function<void(const std::string &uri)> openInfo;
    // To other programs, with a picture that goes with the pointer.
    std::function<
        void(const std::vector<std::string> &uris, std::shared_ptr<const morphglass::Image> picture)>
        dragOut;
    // Whether the key is held with which what is dragged is copied.
    std::function<bool()> isCopying;
    std::function<void()> close;
    // What another program wants the user to choose here, and what they chose.
    std::optional<FileRequest> request{};
    std::function<void(FileAnswer answer)> answer{};
};

// The address of what has a tag, wherever it is.
inline constexpr const char *tagScheme = "tag:";

// The files of the user, as in the Finder: the places at the side, and a folder with its bar.
class FilesController final : public morphglass::ViewController, public morphglass::SearchResultsUpdating {
    public:
    static constexpr lightmorph::Size usualSize{920, 560};
    static constexpr lightmorph::Size leastSize{700, 340};

    // The window: the controller with the places at its side.
    static std::shared_ptr<morphglass::SplitViewController>
    create(const std::shared_ptr<FilesController> &files);

    FilesController(FilesActions actions, FilesLook look);

    // To another folder, with the way back, and one of its files.
    void go(const std::string &uri, const std::string &selected = "", PageWay way = PageWay::Forward);

    // Beside where it is, an archive that was opened.
    void extract(const std::string &uri);

    // What there is now in the same one.
    void refresh();

    void setDrives(std::vector<Drive> drives);

    // Something that could not be done.
    void tell(const std::string &title, const std::string &problem, std::function<void()> then = {});

    // Whether a drag there moves the window.
    bool isGrip(lightmorph::Point point) const;

    void goBack();

    void goForward();

    // To the folder that this one is in.
    void goUp();

    void setWay(FilesWay way);

    // Of the folder that is seen, or without one of the user's own.
    void openTab(const std::string &uri);

    void closeTab(size_t index);

    void chooseTab(size_t index);

    size_t tabCount() const {
        return tabs_.size();
    }

    const std::shared_ptr<TabStrip> &tabStrip() const {
        return strip_;
    }

    // What the last change did, the other way around.
    void undo();

    // Those that the keyboard is for.
    const FolderContent &folder() const {
        return panes_[active_].folder;
    }

    const std::shared_ptr<FilesView> &files() const {
        return panes_[active_].files;
    }

    // As columns there is one for each folder of the path.
    size_t paneCount() const {
        return panes_.size();
    }

    const std::shared_ptr<FilesView> &pane(size_t index) const {
        return panes_[index].files;
    }

    // Null while nothing is seen so.
    const std::shared_ptr<QuickLook> &quickLook() const {
        return quickLook_;
    }

    const std::shared_ptr<ProgressCard> &progress() const {
        return card_;
    }

    const std::shared_ptr<FilePreview> &preview() const {
        return preview_;
    }

    const std::shared_ptr<PlacesView> &places() const {
        return places_;
    }

    const std::shared_ptr<PathBar> &pathBar() const {
        return pathBar_;
    }

    // Null when there is nothing to choose.
    const std::shared_ptr<morphglass::BarButtonItem> &chooseButton() const {
        return chooseButton_;
    }

    const std::shared_ptr<morphglass::SegmentedControl> &views() const {
        return views_;
    }

    const std::shared_ptr<morphglass::SearchController> &search() const {
        return search_;
    }

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    void viewDidAppear(bool animated) override;

    void updateSearchResults(morphglass::SearchController &search) override;

    private:
    class Split;

    // One at the side of the window.
    struct Row {
        FolderPlace place;
        // Of a disk, which may not have a folder yet.
        std::string drive;
    };

    // A folder that is seen.
    struct Pane {
        size_t id = 0;
        FolderContent folder{};
        std::shared_ptr<FilesView> files{};
        // The last one that was asked for, since the answers of others may still come.
        size_t reading = 0;
        // It was not seen yet.
        bool isOther = true;
        // What is to be selected once it is seen, and to be given a name.
        std::vector<std::string> wanted{};
        bool renamesWanted = false;
    };

    struct Tab {
        std::string uri;
        std::string title{};
        std::vector<std::string> back{};
        std::vector<std::string> forward{};
        std::vector<std::string> selected{};
    };

    // What was done, by its name.
    struct Done {
        std::string title;
        FileChange change;
    };

    struct Job {
        std::string title;
        std::shared_ptr<FileTask> task;
        bool isLong = false;
    };

    void addKeys(morphglass::ViewController &window);

    void addBar();

    // MARK: Folders

    Pane *findPane(size_t id);

    std::shared_ptr<FilesView> makeFiles(size_t id);

    // One more column.
    void addPane(const std::string &uri);

    // Only the first ones.
    void keepPanes(size_t count);

    // The one that the keyboard is for is the only one.
    void leaveOnePane();

    void activate(size_t id);

    void selectionChanged(size_t id);

    void goAcross(size_t id, int step);

    // To a folder, whose way back is not touched.
    void open(const std::string &uri, std::vector<std::string> selected);

    void read(Pane &pane);

    void show(Pane &pane, FolderContent folder);

    // The files of another folder, in views of their own, for it to come over the one before.
    void turnPage(Pane &pane);

    void watch();

    // With what the user hides and sorts by.
    void update(Pane &pane, bool isOther);

    void updateAll();

    void updateBar();

    void updateViewsButton();

    void updatePath();

    // Some of the way back, or forward, whose folders go to the other.
    void goAlong(std::vector<std::string> &from, std::vector<std::string> &to, size_t steps);

    std::shared_ptr<morphglass::Menu> stepsMenu(std::vector<std::string> &from, std::vector<std::string> &to);

    void showName();

    void updatePlaces();

    void updatePreview();

    void showLook();

    // The views of the way that it is seen now, in their order.
    void placeViews();

    // By the one that it already is, the other way around.
    void sortBy(FileOrder order);

    void changeLook(const std::function<void(FilesLook &look)> &edit);

    void layoutColumns(double height);

    // To where a column is seen.
    void reveal(const morphglass::View &column);

    // MARK: Search

    bool isTag() const {
        return folder().uri.starts_with(tagScheme);
    }

    // What is seen was found, and is not of one folder.
    bool isSearching() const {
        return isTag() || !searched_.empty();
    }

    // What is found comes in the same way, but for the columns, which are of folders.
    FilesWay shownWay() const {
        return isSearching() && look_.way == FilesWay::Columns ? FilesWay::List : look_.way;
    }

    void search();

    void endSearch();

    // MARK: Choosing

    // Folders are always there, to go into them.
    bool isOffered(const FileEntry &entry) const;

    void updateFilters();

    bool isSaving() const;

    // Of what is to be written, in a dialog over the folder.
    void askName();

    // As the window opens, once the folder is known.
    void askNameAtFirst();

    void updateChooser();

    // What the button does, or Return: what is selected is the answer, or the folder that is seen.
    void choose();

    // With this name in the folder, once the user knows that there is one.
    void chooseName(const std::string &name);

    // MARK: Tabs

    void keepTab();

    void showTab();

    void updateTabs();

    // MARK: Icons

    std::shared_ptr<const morphglass::Image> lookOf(const FileEntry &entry, bool isSmall);

    void updateLooks();

    void loadPreview(const FileEntry &entry, std::function<void(FilePreview::Content content)> done);

    FilePreview::Handlers previewHandlers();

    void peek();

    void leavePeek();

    // Of the one that is selected, in the window.
    lightmorph::Rect selectedFrame() const;

    // MARK: Changes (FilesCommands.cpp)

    // Does it, tells what went wrong, and shows what there is then. What it did can be undone by its title.
    void change(
        const std::string &title,
        const std::string &problem,
        const std::string &progress,
        std::function<FileOutcome(FileTask &task)> work,
        bool selects = false,
        std::function<void()> lacksPassword = {}
    );

    void updateProgress();

    void openSelected();

    void openEach(const std::vector<std::string> &uris, const std::string &program = "");

    void copySelected(bool isCut);

    void paste(bool isMoved);

    // Of what is selected, or else of the folder. Empty where there is no folder.
    std::vector<std::string> pathUris() const;

    void copyPath();

    void togglePath();

    // At the foot of the window, which is there from then on.
    void writePath();

    // To what the user wrote.
    void goTo(const std::string &text);

    void put(const std::vector<std::string> &uris, const std::string &folder, bool isMoved, bool selects);

    void duplicate();

    void makeAlias();

    void newFolder();

    void compressSelected();

    // Asks for the password of one that has another.
    void extract(const std::string &uri, const std::string &password);

    void rename(const FileEntry &entry, const std::string &name);

    void trashSelected();

    void turnSelected();

    void markUpSelected();

    // All that is in a folder, for the quick look.
    void measureFolder(const FileEntry &entry, std::function<void(const std::string &text)> done);

    // Asks first.
    void deleteForGood(std::vector<std::string> uris, const std::string &question);

    void toggleTag(const std::string &tag);

    void showInfo();

    // By a question, or by what there is to know of a file, which the keys are for then.
    bool isCovered() const;

    morphglass::DropOperation propose(const std::string &folder, const morphglass::DragSession &session);

    void drop(const std::string &folder, const morphglass::DragSession &session);

    const FileEntry *findEntry(const std::string &uri) const;

    const std::vector<FileProgram> &programs(const std::string &type);

    std::shared_ptr<morphglass::Menu> menu();

    std::shared_ptr<morphglass::Menu> trashMenu();

    std::shared_ptr<morphglass::Menu> folderMenu();

    std::shared_ptr<morphglass::Menu> pathMenu(const std::string &uri);

    std::shared_ptr<morphglass::Menu> programMenu(const FileEntry &entry);

    std::shared_ptr<morphglass::Menu> tagMenu(const std::vector<FileEntry> &entries);

    std::shared_ptr<morphglass::Menu> shareMenu(const std::vector<FileEntry> &entries);

    std::shared_ptr<morphglass::Menu> orderMenu();

    bool isTrash() const {
        return folder().uri == trashFolder;
    }

    // Whether files can be put in the one that is seen.
    bool takesFiles() const;

    std::vector<std::string> selectedUris() const;

    FilesActions actions_;
    FilesLook look_;
    // Never empty.
    std::vector<Pane> panes_;
    size_t active_ = 0;
    size_t lastPane_ = 0;
    size_t reading_ = 0;
    std::vector<std::string> back_;
    std::vector<std::string> forward_;
    std::vector<Tab> tabs_{1};
    size_t tab_ = 0;
    std::string searched_;
    // In all that the user has, and not only in the folder.
    bool searchesEverywhere_ = false;
    std::vector<FileEntry> found_;
    // Null once all of it was looked through.
    std::shared_ptr<FileTask> searching_;
    std::vector<Done> undo_;
    std::vector<std::shared_ptr<Job>> jobs_;
    std::map<std::string, std::vector<FileProgram>> programs_;
    std::shared_ptr<FileTask> measuring_;
    std::vector<Drive> drives_;
    // Where the disks that were opened are.
    std::map<std::string, std::string> driveFolders_;
    std::string openedDrive_;
    std::vector<FolderPlace> usual_;
    std::vector<Row> rows_;
    // The icons by their names, and the pictures of this folder. Null for those that are looked for.
    std::map<std::string, std::shared_ptr<const morphglass::Image>> icons_;
    std::map<std::string, std::shared_ptr<const morphglass::Image>> pictures_;
    std::weak_ptr<morphglass::SplitViewController> window_;
    std::shared_ptr<PlacesView> places_;
    // Of the columns, and the lines between them.
    std::shared_ptr<ContentSheet> ground_;
    // What has the files, out of columns.
    std::optional<PageStack> stack_;
    std::shared_ptr<FilesView> paged_;
    // Those of the folder before, whose press may be what left it.
    std::shared_ptr<FilesView> left_;
    // Where the folder that is being read comes from.
    PageWay way_ = PageWay::AtOnce;
    std::shared_ptr<morphglass::ScrollView> columns_;
    std::vector<std::shared_ptr<morphglass::View>> lines_;
    std::shared_ptr<FilePreview> preview_;
    // The one at the end of the columns.
    std::shared_ptr<FilePreview> columnPreview_;
    std::shared_ptr<QuickLook> quickLook_;
    std::shared_ptr<TabStrip> strip_;
    std::shared_ptr<ProgressCard> card_;
    std::shared_ptr<PathBar> pathBar_;
    size_t filter_ = 0;
    // What is to be written, and whether it was asked as the window opened.
    std::string name_;
    bool isNameAsked_ = false;
    std::optional<ContentBar> bar_;
    std::shared_ptr<morphglass::Label> nothing_;
    std::shared_ptr<morphglass::SearchController> search_;
    std::shared_ptr<morphglass::SegmentedControl> views_;
    std::shared_ptr<morphglass::BarButtonItem> backButton_;
    std::shared_ptr<morphglass::BarButtonItem> forwardButton_;
    std::shared_ptr<morphglass::BarButtonItem> viewsButton_;
    std::shared_ptr<morphglass::BarButtonItem> orderButton_;
    std::shared_ptr<morphglass::BarButtonItem> tagsButton_;
    std::shared_ptr<morphglass::BarButtonItem> shareButton_;
    std::shared_ptr<morphglass::BarButtonItem> menuButton_;
    // Null when there is nothing to choose, and the others when they are of no use.
    std::shared_ptr<morphglass::BarButtonItem> chooseButton_;
    std::shared_ptr<morphglass::BarButtonItem> filterButton_;
    std::shared_ptr<morphglass::BarButtonItem> folderButton_;
};

} // namespace dewmorph
