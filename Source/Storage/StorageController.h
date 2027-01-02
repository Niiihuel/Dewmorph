//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/FileChanges.h"
#include "Files/FilesParts.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Storage/StorageScan.h"
#include "Storage/StorageViews.h"
#include "Windows/PageStack.h"
#include <set>
#include <stop_token>

namespace dewmorph {

// Each has a thread of its own: a whole disk does not keep a small folder waiting, nor what is thrown away.
enum class StorageQueue { Measure, Refresh, Change };

inline constexpr size_t storageQueueCount = 3;

// One at the side of the window.
struct StoragePlace {
    enum class Kind { Folder, Trash, Packages };

    std::string title;
    std::string symbol;
    std::string path;
    Kind kind = Kind::Folder;
    // Over the first one of its part.
    std::string header{};
};

// The folder of the user, the whole disk, and where there is most to throw away: only what this computer has.
std::vector<StoragePlace> storagePlaces(const std::string &home);

struct StorageActions {
    // `done` is called on the main thread.
    std::function<void(StorageQueue queue, std::function<void()> work, std::function<void()> done)> perform;
    // On the main thread too, from any other.
    std::function<void(std::function<void()>)> post;
    std::function<void(const std::string &path)> showInFolder;
    // The old ones of the package manager, as the administrator. Why it could not be done, or nothing.
    std::function<std::string()> cleanPackages;
    std::function<void()> close;
};

// What takes room in the disk, folder by folder, and a way to be rid of it. What is thrown away goes to the
// trash, from where it comes back until that is emptied, which is what gives the room back.
class StorageController final : public morphglass::ViewController {
    public:
    static constexpr lightmorph::Size usualSize{980, 620};
    static constexpr lightmorph::Size leastSize{760, 460};

    // The window, which has it beside the places.
    static std::shared_ptr<morphglass::SplitViewController>
    create(const std::shared_ptr<StorageController> &storage);

    // The first place is where it begins, and `home` is measured whole at once.
    StorageController(StorageActions actions, std::vector<StoragePlace> places, std::string home);

    // What is being measured is left, for the threads to end.
    void stop();

    void open(const StoragePlace &place);

    void goBack();

    // To the folder that this one is in.
    void leave();

    void trashSelected();

    void undo();

    const std::string &path() const {
        return path_;
    }

    const std::shared_ptr<PlacesView> &places() const {
        return places_;
    }

    const std::shared_ptr<StorageRing> &ring() const {
        return ring_;
    }

    const std::shared_ptr<StorageList> &list() const {
        return list_;
    }

    const std::shared_ptr<morphglass::BarButtonItem> &button() const {
        return button_;
    }

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    private:
    // The folder that is measured whole for a place: what the user has is measured once.
    const std::string &rootOf(const StoragePlace &place) const;

    const StorageItem *shown() const;

    const StoragePlace *placeAt(const std::string &path) const;

    const StoragePlace *placeOf(StoragePlace::Kind kind) const;

    bool canTrash(const std::string &name) const;

    // All of a place, once.
    void measure(const std::string &root);

    // Only that folder, wherever it is seen.
    void refresh(const std::string &path);

    void replace(const std::string &path, const std::optional<StorageItem> &item);

    // A folder in what was measured from `root`, which may be the one of the user or the whole disk.
    // What is made again for each folder, for one to come over the other.
    void makeContent();

    void visit(const std::string &root, const std::string &path, PageWay way = PageWay::Forward);

    void show(const std::string &root, const std::string &path, PageWay way);

    void update(bool isOther = false);

    void updateText();

    void updatePlaces();

    void trash(const std::string &path);

    // Of what the place is for.
    void clean();

    void
    ask(const std::string &title,
        const std::string &message,
        const std::string &button,
        std::function<void()> act);

    void tell(const std::string &title, const std::string &problem);

    // By a question, which the keys are for then.
    bool isCovered() const;

    const StorageActions actions_;
    const std::vector<StoragePlace> all_;
    const std::string home_;
    std::stop_source stop_;
    std::map<std::string, StorageTree> trees_;
    // Those that were asked for, and those that are whole.
    std::set<std::string> asked_;
    std::set<std::string> measured_;
    std::string root_;
    std::string path_;
    std::vector<std::pair<std::string, std::string>> past_;
    std::optional<uint64_t> free_;
    StorageColors colors_;
    std::string pointed_;
    // The one of the two that the pointer is in.
    const morphglass::View *pointedIn_ = nullptr;
    std::vector<FileChange> undo_;
    bool isCleaning_ = false;
    std::weak_ptr<morphglass::SplitViewController> window_;
    std::shared_ptr<PlacesView> places_;
    std::shared_ptr<ContentSheet> ground_;
    std::optional<PageStack> stack_;
    // That of the folder before, whose press may be what left it.
    std::shared_ptr<morphglass::View> left_;
    std::shared_ptr<morphglass::View> content_;
    std::shared_ptr<StorageRing> ring_;
    std::shared_ptr<StorageList> list_;
    std::optional<ContentBar> bar_;
    std::shared_ptr<morphglass::BarButtonItem> back_;
    std::shared_ptr<morphglass::BarButtonItem> button_;
};

} // namespace dewmorph
