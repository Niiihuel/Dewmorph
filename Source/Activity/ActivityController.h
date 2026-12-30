//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityPanel.h"
#include "Activity/ActivityViews.h"
#include "Files/FilesParts.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"

namespace dewmorph {

struct ActivityActions {
    // An application, or one of its programs.
    std::function<void(const ActivityRow &row, bool isForced)> quit;
    // Of an application that was not seen before, for `setLook`.
    std::function<void(const std::string &application)> findLook;
    // What `describeProcess` tells.
    std::function<void(int id, std::function<void(std::vector<std::pair<std::string, std::string>>)> done)> describe;
    std::function<void()> close;
};

// What uses the computer, in a window as that of the files: the resources at its side, and of one of them all that
// is known, over the applications that use it.
class ActivityController final : public morphglass::ViewController, public morphglass::SearchResultsUpdating {
    public:
    static constexpr lightmorph::Size usualSize{980, 700};
    static constexpr lightmorph::Size leastSize{700, 500};

    // The window, which has it beside the resources.
    static std::shared_ptr<morphglass::SplitViewController>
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

    // The resources, in their order.
    const std::shared_ptr<PlacesView> &places() const {
        return places_;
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

    // The one that the window is of.
    void open(Resource resource);

    void sortBy(Resource resource);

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
    std::map<Resource, ResourceUse> uses_;
    std::map<Resource, Levels> levels_;
    std::set<std::string> expanded_;
    std::map<std::string, std::string> names_;
    std::map<std::string, std::shared_ptr<const morphglass::Image>> icons_;
    // Those that were asked for.
    std::set<std::string> known_;
    std::shared_ptr<PlacesView> places_;
    std::weak_ptr<morphglass::SplitViewController> window_;
    std::weak_ptr<morphglass::ViewController> sheet_;
    std::shared_ptr<morphglass::View> ground_;
    std::shared_ptr<ActivityPanel> panel_;
    std::shared_ptr<ActivityTable> table_;
    std::shared_ptr<morphglass::Label> nothing_;
    std::shared_ptr<morphglass::SearchController> search_;
    std::optional<ContentBar> bar_;
    std::shared_ptr<morphglass::BarButtonItem> info_;
    std::shared_ptr<morphglass::BarButtonItem> quit_;
};

} // namespace dewmorph
