//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/FilesParts.h"
#include "Menus/EdgeFade.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Settings/SettingsPanes.h"
#include "Settings/SettingsViews.h"
#include "Windows/PageStack.h"

namespace morphglass {
class DatePicker;
class SearchTextField;
} // namespace morphglass

namespace dewmorph {

class SliderRow;

// The settings, as those of macOS 27: the panes at the side, with a field over them that finds the rows of
// all of them, and beside them the one that is open, with the way back to those before.
class SettingsController final : public morphglass::ViewController {
    public:
    static constexpr lightmorph::Size usualSize{740, 625};
    static constexpr lightmorph::Size leastSize{700, 380};

    // What the window has: `close` is for it.
    static std::shared_ptr<morphglass::SplitViewController>
    create(const std::shared_ptr<SettingsController> &settings);

    SettingsController(SettingsActions actions, std::function<void()> close);

    // The services tell with this how things are.
    void change(const std::function<void(SettingsState &state)> &edit);

    // One that was brought, to be installed if the user says so.
    void offerPlugin(PluginOffer offer);

    // The page of one.
    void openPlugin(const std::string &id);

    const SettingsState &state() const {
        return state_;
    }

    // With this row lit if there is any.
    void open(Pane pane, const std::string &row = {});

    std::optional<Pane> openPane() const {
        return pages_.empty() ? std::nullopt : std::optional(pages_[at_].pane);
    }

    const std::shared_ptr<PaneList> &list() const {
        return list_;
    }

    // The rows of the page that is open.
    std::shared_ptr<MenuController> page() const {
        return pages_.empty() ? nullptr : pages_[at_].controller;
    }

    void goBack();

    void goForward();

    protected:
    void viewDidLoad() override;

    void viewDidAppear(bool animated) override;

    void viewDidLayoutSubviews() override;

    private:
    // As those of the header: nothing while what it is about is away for a moment, and no rows once it is
    // gone.
    using Sections = std::function<std::optional<std::vector<MenuSection>>()>;

    // What a pane has besides its rows.
    struct Parts {
        std::shared_ptr<PaneHeader> header;
        std::shared_ptr<ComputerHeader> computer;
        std::shared_ptr<PaneTop> top;
        std::shared_ptr<SliderRow> slider;
        std::shared_ptr<SliderPair> sliders;
        std::shared_ptr<PickList> list;
        std::shared_ptr<ControlsCard> controls;
        std::shared_ptr<ProgressBar> progress;
        std::shared_ptr<morphglass::SearchTextField> search;
        std::shared_ptr<ChoiceGrid> choices;
        // The wallpapers that move.
        std::shared_ptr<ChoiceGrid> moving;
        std::shared_ptr<ChoiceGrid> accents;
        std::shared_ptr<TallRow> choicesRow;
        std::shared_ptr<TallRow> accentsRow;
        std::vector<double> scales;
        // Those of the list of the sound: an output, or a device to connect.
        std::vector<std::function<void()>> outputs;
        std::shared_ptr<SliderRow> input;
        std::shared_ptr<GlassChoice> glass;
        std::shared_ptr<TallRow> glassRow;
        std::shared_ptr<SliderRow> gaps;
        std::shared_ptr<SliderRow> corners;
        std::shared_ptr<SliderRow> underHeader;
        std::shared_ptr<SliderRow> besideDock;
        std::shared_ptr<SliderRow> strength;
        std::shared_ptr<morphglass::DatePicker> start;
        std::shared_ptr<morphglass::DatePicker> end;
        std::map<std::string, std::shared_ptr<SliderRow>> applications;
        // The files that the choices are of, and those that move.
        std::vector<std::filesystem::path> files;
        std::vector<std::filesystem::path> movingFiles;

        PaneViews views() const;
    };

    struct Page {
        Pane pane;
        // Those of its pane, which the pages that open from it share.
        std::shared_ptr<Parts> parts;
        std::shared_ptr<MenuController> controller;
        Sections sections;
    };

    // After the one that is open, in place of those that were.
    void add(Page page);

    void openPage(Sections sections);

    // The one that is open, which is over.
    void closePage();

    // The one at this place. Those of the past come from where they left.
    void go(size_t place);

    // What a menu shows in the first row of a page is the title of the window here.
    static void show(MenuController &page, std::vector<MenuSection> sections);

    std::optional<std::vector<MenuSection>> networkSections(const std::string &name, bool isForgetting);

    std::vector<MenuSection> tunnelSections(const std::string &path, bool isRemoving);

    std::vector<MenuSection> packageSections(const std::string &name, bool isRemoving);

    std::vector<MenuSection> pluginSections(const std::string &id, const std::string &page, bool isRemoving);

    std::vector<MenuSection> deviceSections(const std::string &path, bool isForgetting);

    std::shared_ptr<Parts> makeParts(Pane pane);

    void updateParts(Pane pane, Parts &parts);

    void updateList();

    void updateButtons();

    void update();

    // Whether the page that is open is the pane itself.
    bool isFirst() const;

    SettingsActions actions_;
    const std::function<void()> close_;
    SettingsState state_;
    std::weak_ptr<morphglass::SplitViewController> window_;
    std::shared_ptr<PaneList> list_;
    std::shared_ptr<ContentSheet> ground_;
    std::optional<PageStack> stack_;
    std::optional<ContentBar> bar_;
    std::shared_ptr<morphglass::BarButtonItem> backButton_;
    std::shared_ptr<morphglass::BarButtonItem> forwardButton_;
    std::vector<Page> pages_;
    size_t at_ = 0;
    // One that was asked for before it was known that there is such a thing.
    std::optional<Pane> awaited_;
    // The one that is in the window.
    std::shared_ptr<MenuController> shown_;
    Pane shownPane_ = Pane::General;
};

} // namespace dewmorph
