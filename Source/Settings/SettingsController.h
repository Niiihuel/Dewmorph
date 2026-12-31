//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Menus/EdgeFade.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Settings/SettingsPanes.h"
#include "Settings/SettingsViews.h"

namespace morphglass {
class SearchTextField;
} // namespace morphglass

namespace dewmorph {

class SliderRow;

// The settings, as the Control Center has its controls: a tile for each pane, which opens from it. A search
// finds the rows of all of them.
class SettingsController final : public morphglass::ViewController,
                                 public morphglass::SearchResultsUpdating,
                                 public morphglass::NavigationControllerDelegate,
                                 public morphglass::ScrollViewDelegate {
    public:
    static constexpr lightmorph::Size usualSize{760, 612};
    static constexpr lightmorph::Size leastSize{420, 380};

    // The first of a navigation controller, which it is given in. `close` is for the window.
    static std::shared_ptr<morphglass::NavigationController>
    create(const std::shared_ptr<SettingsController> &settings);

    SettingsController(SettingsActions actions, std::function<void()> close);

    // The services tell with this how things are.
    void change(const std::function<void(SettingsState &state)> &edit);

    const SettingsState &state() const {
        return state_;
    }

    // From its tile, and with this row lit if there is any.
    void open(Pane pane, const std::string &row = {});

    std::optional<Pane> openPane() const {
        return pane_;
    }

    const std::vector<std::shared_ptr<PaneTile>> &tiles() const {
        return tiles_;
    }

    // The rows of the page that is open, or null at the tiles.
    std::shared_ptr<MenuController> page() const {
        return pages_.empty() ? nullptr : pages_.back().controller;
    }

    const std::shared_ptr<morphglass::SearchController> &search() const {
        return search_;
    }

    // Whether a drag there moves the window: the bar, where it has nothing else.
    bool isGrip(lightmorph::Point point) const;

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    void updateSearchResults(morphglass::SearchController &search) override;

    void willShow(
        morphglass::NavigationController &navigation,
        const std::shared_ptr<morphglass::ViewController> &controller,
        bool animated
    ) override;

    void didShow(
        morphglass::NavigationController &navigation,
        const std::shared_ptr<morphglass::ViewController> &controller,
        bool animated
    ) override;

    void scrollViewDidScroll(morphglass::ScrollView &) override;

    private:
    // As those of the header: nothing while what it is about is away for a moment, and no rows once it is
    // gone.
    using Sections = std::function<std::optional<std::vector<MenuSection>>()>;

    struct Page {
        std::shared_ptr<MenuController> controller;
        Sections sections;
    };

    void openPage(
        Sections sections,
        const std::string &title = {},
        const std::shared_ptr<morphglass::View> &source = nullptr
    );

    void closePage(size_t index);

    // What a menu shows in the first row of a page is the title of the window here.
    static void show(MenuController &page, std::vector<MenuSection> sections);

    std::optional<std::vector<MenuSection>> networkSections(const std::string &name, bool isForgetting);

    std::vector<MenuSection> tunnelSections(const std::string &path, bool isRemoving);

    std::vector<MenuSection> packageSections(const std::string &name, bool isRemoving);

    std::vector<MenuSection> deviceSections(const std::string &path);

    void makeViews(Pane pane);

    void updateViews();

    void update();

    void goBack();

    SettingsActions actions_;
    const std::function<void()> close_;
    SettingsState state_;
    std::shared_ptr<morphglass::ScrollView> scroll_;
    EdgeFade fade_;
    // Of what is open, in the bar.
    std::shared_ptr<morphglass::Label> title_;
    std::vector<std::shared_ptr<PaneTile>> tiles_;
    std::shared_ptr<morphglass::SearchController> search_;
    std::shared_ptr<MenuController> results_;
    std::optional<Pane> pane_;
    std::vector<Page> pages_;
    // Of the pane that is open.
    PaneViews views_;
    std::shared_ptr<ScreenPreview> preview_;
    std::shared_ptr<SliderRow> slider_;
    std::shared_ptr<ProgressBar> progress_;
    std::shared_ptr<morphglass::SearchTextField> packageSearch_;
    std::shared_ptr<ChoiceGrid> choices_;
    std::shared_ptr<ChoiceGrid> accents_;
    std::shared_ptr<ChoiceGrid> sizes_;
    std::vector<double> scales_;
    // The files that the choices are of.
    std::vector<std::filesystem::path> shown_;
};

} // namespace dewmorph
