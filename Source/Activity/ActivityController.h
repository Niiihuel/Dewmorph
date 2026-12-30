//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityPanel.h"
#include "Activity/ActivityViews.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"

namespace dewmorph {

struct ActivityActions {
    // An application, or one of its programs.
    std::function<void(const ActivityRow &row, bool isForced)> quit;
    // Of an application that was not seen before, for `setLook`.
    std::function<void(const std::string &application)> findLook;
    std::function<void()> close;
};

// What uses the computer: the applications by one of the resources, and under them what is known of it.
class ActivityController final : public morphglass::ViewController, public morphglass::SearchResultsUpdating {
    public:
    static constexpr lightmorph::Size usualSize{900, 640};
    static constexpr lightmorph::Size leastSize{620, 420};

    // The first of a navigation controller, which it is given in.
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

    // The resources, in their order.
    const std::shared_ptr<morphglass::SegmentedControl> &resources() const {
        return resources_;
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

    void update();

    void updateButton();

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
    std::shared_ptr<morphglass::SegmentedControl> resources_;
    std::shared_ptr<ActivityPanel> panel_;
    std::shared_ptr<ActivityTable> table_;
    std::shared_ptr<morphglass::Label> nothing_;
    std::shared_ptr<morphglass::SearchController> search_;
    std::shared_ptr<morphglass::BarButtonItem> button_;
};

} // namespace dewmorph
