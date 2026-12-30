//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityPanel.h"
#include "Activity/ActivityViews.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"

namespace dewmorph {

struct ActivityActions {
    // An application, or one of its programs.
    std::function<void(const ActivityRow &row, bool isForced)> quit;
    // Of an application that was not seen before, for `setLook`.
    std::function<void(const std::string &application)> findLook;
    std::function<void()> close;
};

// What uses the computer: a card for each resource, all that is known of one of them, and under them the
// applications.
class ActivityController final : public morphglass::ViewController, public morphglass::SearchResultsUpdating {
    public:
    static constexpr lightmorph::Size usualSize{1080, 800};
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

    const std::vector<std::shared_ptr<ActivityCard>> &cards() const {
        return cards_;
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

    void sortBy(Resource resource);

    // The one of the panel.
    void showPanel();

    void update();

    void updateButton();

    ActivityActions actions_;
    std::vector<ActivityGroup> groups_;
    ActivitySort sort_;
    // It stays while the table is sorted by the names.
    Resource shown_ = Resource::Processor;
    std::map<Resource, ResourceUse> uses_;
    std::set<std::string> expanded_;
    std::map<std::string, std::string> names_;
    std::map<std::string, std::shared_ptr<const morphglass::Image>> icons_;
    // Those that were asked for.
    std::set<std::string> known_;
    std::vector<std::shared_ptr<ActivityCard>> cards_;
    std::shared_ptr<ActivityPanel> panel_;
    std::shared_ptr<ActivityTable> table_;
    std::shared_ptr<morphglass::Label> nothing_;
    std::shared_ptr<morphglass::SearchController> search_;
    std::shared_ptr<morphglass::BarButtonItem> button_;
};

} // namespace dewmorph
