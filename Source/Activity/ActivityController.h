//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityPanel.h"
#include "Activity/ActivityViews.h"
#include "Files/FilesParts.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Windows/PageStack.h"

namespace dewmorph {

struct ActivityActions {
    // An application, or one of its programs.
    std::function<void(const ActivityRow &row, bool isForced)> quit;
    // Of an application that was not seen before, for `setLook`.
    std::function<void(const std::string &application)> findLook;
    // What `describeProcess` tells.
    std::function<void(int id, std::function<void(std::vector<std::pair<std::string, std::string>>)> done)>
        describe;
    std::function<void()> close;
    std::function<void(Pointer)> point{};
};

// What uses the computer, in a window as the Activity Monitor of a Mac: the programs, and under them all that
// is known of the resource that is chosen.
class ActivityController final : public morphglass::ViewController, public morphglass::SearchResultsUpdating {
    public:
    static constexpr lightmorph::Size usualSize{960, 700};
    static constexpr lightmorph::Size leastSize{700, 400};

    // The window.
    static std::shared_ptr<morphglass::NavigationController>
    create(const std::shared_ptr<ActivityController> &activity);

    explicit ActivityController(ActivityActions actions);

    void show(ComputerUse use, const std::map<uint32_t, std::string> &windows);

    void setLook(
        const std::string &application,
        const std::string &name,
        const std::shared_ptr<const morphglass::Image> &icon
    );

    // Something that could not be done.
    void tell(const std::string &title, const std::string &problem);

    // Asks first.
    void quit(bool isForced);

    // Of the one that is selected.
    void showInfo();

    // The one that the window is of.
    void open(Resource resource);

    // Which programs are there.
    void choose(ActivityChoice choice);

    const std::shared_ptr<morphglass::SegmentedControl> &tabs() const {
        return tabs_;
    }

    const std::shared_ptr<ActivityPanel> &panel() const {
        return panel_;
    }

    const std::shared_ptr<ActivityTable> &table() const {
        return table_;
    }

    const std::shared_ptr<morphglass::SearchController> &search() const {
        return search_;
    }

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    void updateSearchResults(morphglass::SearchController &search) override;

    private:
    static bool canQuit(const ActivityRow &row);

    void sortBy(ActivityColumn column);

    // Another for each of the resources, for one to come over the other.
    void makeTable();

    void showTitle();

    void showPanel();

    std::shared_ptr<const morphglass::Image> iconOf(const ActivityRow &row) const;

    void update();

    void updateButtons();

    // By a question, or by what there is to know of a program, which the keys are for then.
    bool isCovered() const;

    ActivityActions actions_;
    std::vector<ActivityGroup> groups_;
    ActivitySort sort_;
    Resource shown_ = Resource::Processor;
    ActivityChoice choice_ = ActivityChoice::Own;
    std::map<Resource, ResourceUse> uses_;
    std::map<Resource, Levels> levels_;
    std::set<std::string> expanded_;
    std::map<std::string, std::string> names_;
    std::map<std::string, std::shared_ptr<const morphglass::Image>> icons_;
    // Those that were asked for.
    std::set<std::string> known_;
    std::weak_ptr<morphglass::ViewController> sheet_;
    std::shared_ptr<ContentSheet> ground_;
    std::optional<PageStack> stack_;
    std::shared_ptr<ActivityPanel> panel_;
    std::shared_ptr<ActivityTable> table_;
    std::shared_ptr<morphglass::Label> nothing_;
    std::shared_ptr<morphglass::SearchController> search_;
    std::optional<ContentBar> bar_;
    std::shared_ptr<morphglass::BarButtonItem> info_;
    std::shared_ptr<morphglass::BarButtonItem> quit_;
    std::shared_ptr<morphglass::BarButtonItem> more_;
    std::shared_ptr<morphglass::SegmentedControl> tabs_;
};

} // namespace dewmorph
