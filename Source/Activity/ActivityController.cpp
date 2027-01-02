//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityController.h"
#include "Files/FileInfo.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/TableView/TableView.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <array>

namespace dewmorph {
namespace {
using namespace morphglass;

// The field of the search is a button in a narrower window, and then the title goes too.
constexpr double leastWithField = 900;
constexpr double leastWithName = 780;

// As in a Mac.
constexpr std::array looks{
    Way{nullptr, "CPU"},
    Way{nullptr, "Memory"},
    Way{nullptr, "Energy"},
    Way{nullptr, "Disk"},
    Way{nullptr, "Network"}
};

// By which the programs of each resource are sorted first.
constexpr std::array sorts{
    ActivityColumn::Processor,
    ActivityColumn::Memory,
    ActivityColumn::Power,
    ActivityColumn::Written,
    ActivityColumn::Sent
};

constexpr std::array choices{"My Processes", "All Processes", "Applications"};

std::shared_ptr<BarButtonItem>
item(const char *title, const char *symbol, double size, std::function<void()> act) {
    const auto button = std::make_shared<BarButtonItem>(title, std::move(act));
    button->setImage(
        Image::systemNamed(symbol, ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Medium))
    );
    return button;
}

// Without these the session ends.
bool isVital(const ProcessUse &process) {
    constexpr std::array names{
        "systemd", "niri", "Hyprland", "aqua-tide", "dbus-broker", "dbus-broker-launch", "dbus-daemon"
    };
    return std::ranges::find(names, process.name) != names.end();
}

} // namespace

std::shared_ptr<NavigationController>
ActivityController::create(const std::shared_ptr<ActivityController> &activity) {
    const auto window = std::make_shared<NavigationController>();
    setUpBar(*window);
    auto *self = activity.get();
    window->setViewControllers({activity});
    const auto add = [&](KeyCommand key, std::function<void()> act) {
        const bool isLeaving = key.key == Key::Escape || key.input == "w";
        key.handler = [self, isLeaving, act = std::move(act)] {
            if (!self->isCovered()) {
                act();
            } else if (const auto sheet = self->sheet_.lock(); sheet && isLeaving) {
                sheet->dismiss();
            }
        };
        window->addKeyCommand(std::move(key));
    };
    for (const char *input : {"w", "q"}) {
        add({.input = input}, self->actions_.close);
    }
    add({.input = "f"}, [self] { self->search_->setActive(true); });
    add({.input = "i"}, [self] { self->showInfo(); });
    add({.key = Key::Escape, .modifiers = 0}, [self] { self->search_->setActive(false); });
    for (size_t index = 0; index < looks.size(); ++index) {
        add({.input = std::to_string(index + 1)},
            [self, index] { self->open(static_cast<Resource>(index)); });
    }
    for (const Key key : {Key::Delete, Key::ForwardDelete}) {
        add({.key = key, .modifiers = 0}, [self] { self->quit(false); });
    }
    return window;
}

ActivityController::ActivityController(ActivityActions actions) : actions_(std::move(actions)) {}

void ActivityController::viewDidLoad() {
    ViewController::viewDidLoad();
    ground_ = ContentSheet::create();
    ground_->setBar(ActivityTable::headerHeight);
    view()->addSubview(ground_);
    panel_ = ActivityPanel::create();
    ground_->addSubview(panel_);
    stack_.emplace(*this, *ground_);
    stack_->setHead(ActivityTable::headerHeight);
    makeTable();
    nothing_ = std::make_shared<Label>();
    nothing_->setText(tr("No Results"));
    nothing_->setTextColor(Color::secondaryLabel());
    nothing_->setTextAlignment(TextAlignment::Center);
    nothing_->setHidden(true);
    ground_->addSubview(nothing_);
    search_ = SearchController::create();
    search_->setSearchResultsUpdater(std::static_pointer_cast<ActivityController>(shared_from_this()));
    search_->setHidesNavigationBarDuringPresentation(false);
    search_->searchBar()->setPlaceholder(tr("Search"));
    navigationItem()->setSearchController(search_);
    // In a small window it would be over the numbers.
    navigationItem()->setSearchBarPlacementAllowsToolbarIntegration(false);
    bar_.emplace(*this, nullptr);
    quit_ = item(tr("Quit"), "xmark.octagon", barSymbolSize, [this] { quit(false); });
    info_ = item(tr("Info"), "info.circle", barSymbolSize, [this] { showInfo(); });
    more_ = item(tr("View"), "ellipsis.circle.menu", 12, {});
    tabs_ = makeWays(looks, [this](size_t index) { open(static_cast<Resource>(index)); });
    const auto tabs = std::make_shared<BarButtonItem>("", std::function<void()>());
    tabs->setCustomView(tabs_);
    navigationItem()->setTrailingItemGroups(
        {std::make_shared<BarButtonItemGroup>(std::vector{quit_, info_}),
         std::make_shared<BarButtonItemGroup>(std::vector{more_}),
         std::make_shared<BarButtonItemGroup>(std::vector{tabs})}
    );
    choose(choice_);
    open(shown_);
}

void ActivityController::makeTable() {
    const auto before = table_;
    table_ = ActivityTable::create(
        {.sort = [this](ActivityColumn column) { sortBy(column); },
         .expand =
             [this](const std::string &key) {
                 if (!expanded_.erase(key)) {
                     expanded_.insert(key);
                 }
                 update();
             },
         .select = [this] { updateButtons(); },
         .quit = [this](bool isForced) { quit(isForced); },
         .canQuit = canQuit,
         .info = [this] { showInfo(); },
         .icon = [this](const ActivityRow &row) { return iconOf(row); },
         .point = actions_.point}
    );
    if (before) {
        table_->setWidths(before->widths());
    }
}

void ActivityController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto size = view()->bounds().size;
    navigationItem()->setPreferredSearchBarPlacement(
        size.width < leastWithField ? SearchBarPlacement::IntegratedButton : SearchBarPlacement::Integrated
    );
    bar_->update(size.width < leastWithName);
    ground_->place(*view());
    const auto [width, height] = ground_->bounds().size;
    const double foot = std::max(0.0, height - ActivityPanel::height);
    const lightmorph::Rect above{0, 0, width, foot};
    stack_->place(above);
    panel_->setFrame({0, foot, width, ActivityPanel::height});
    nothing_->setFrame(above);
}

void ActivityController::show(ComputerUse use, const std::map<uint32_t, std::string> &windows) {
    groups_ = groupProcesses(use.processes, windows);
    for (const ActivityGroup &group : groups_) {
        if (!group.application.empty() && known_.insert(group.application).second) {
            actions_.findLook(group.application);
        }
    }
    for (size_t index = 0; index < looks.size(); ++index) {
        const auto resource = static_cast<Resource>(index);
        uses_[resource] = resourceUse(resource, use);
        Levels &levels = levels_[resource];
        levels.push_back(uses_[resource].levels);
        if (levels.size() > ActivityPanel::length) {
            levels.pop_front();
        }
    }
    showPanel();
    update();
}

void ActivityController::setLook(
    const std::string &application, const std::string &name, const std::shared_ptr<const Image> &icon
) {
    names_[application] = name;
    icons_[application] = icon;
    update();
}

void ActivityController::sortBy(ActivityColumn column) {
    // Names begin at the first one, and what is used at the most.
    const bool isFirst = column == ActivityColumn::Name || column == ActivityColumn::User;
    sort_ = {column, sort_.column == column ? !sort_.isAscending : isFirst};
    update();
}

void ActivityController::open(Resource resource) {
    const auto index = static_cast<size_t>(resource);
    const auto before = static_cast<size_t>(std::exchange(shown_, resource));
    if (index != before) {
        makeTable();
    }
    tabs_->setSelectedSegmentIndex(index, true);
    table_->setResource(resource);
    sort_ = {sorts[index]};
    showTitle();
    showPanel();
    update();
    // From the side that its button is at.
    stack_->show(
        table_,
        index == before  ? PageWay::AtOnce
        : index < before ? PageWay::Back
                         : PageWay::Forward
    );
}

void ActivityController::showTitle() {
    bar_->setTitle(
        tr("Activity"),
        shown_ == Resource::Energy ? tr("Applications in Last 12 Hours")
                                   : tr(choices[static_cast<size_t>(choice_)])
    );
}

void ActivityController::choose(ActivityChoice choice) {
    choice_ = choice;
    showTitle();
    std::vector<std::shared_ptr<MenuElement>> all;
    for (size_t index = 0; index < choices.size(); ++index) {
        const auto each = static_cast<ActivityChoice>(index);
        const auto action = Action::create(tr(choices[index]), [this, each](Action &) { choose(each); });
        action->setState(each == choice ? MenuElementState::On : MenuElementState::Off);
        all.push_back(action);
    }
    more_->setMenu(Menu::create(std::move(all)));
    update();
}

void ActivityController::showPanel() {
    if (const auto use = uses_.find(shown_); use != uses_.end()) {
        panel_->show(use->second, levels_[shown_]);
    }
}

void ActivityController::update() {
    if (!isViewLoaded() || !table_) {
        return;
    }
    const std::string text = search_ ? std::string(search_->searchBar()->text()) : "";
    // That of the energy has the applications only.
    const bool isOfEnergy = shown_ == Resource::Energy;
    const bool isOfApplications = isOfEnergy || choice_ == ActivityChoice::Applications;
    auto rows = isOfApplications ? activityRows(groups_, sort_, expanded_, text, names_)
                                 : programRows(groups_, sort_, choice_ == ActivityChoice::Own, text, names_);
    if (isOfEnergy) {
        std::erase_if(rows, [](const ActivityRow &row) {
            return row.kind != ActivityGroup::Kind::Application;
        });
    }
    table_->setRows(std::move(rows), sort_, isOfApplications);
    nothing_->setHidden(text.empty() || !table_->rows().empty());
    updateButtons();
}

std::shared_ptr<const Image> ActivityController::iconOf(const ActivityRow &row) const {
    if (const auto found = icons_.find(row.application); found != icons_.end() && found->second) {
        return found->second;
    }
    return Image::systemNamed(
        row.kind == ActivityGroup::Kind::Application  ? "square.stack"
        : row.kind == ActivityGroup::Kind::Background ? "gearshape"
                                                      : "laptopcomputer",
        ImageSymbolConfiguration::withPointSize(14, ImageSymbolWeight::Medium)
    );
}

void ActivityController::updateButtons() {
    if (quit_) {
        const auto *row = table_->selected();
        quit_->setEnabled(row && canQuit(*row));
        info_->setEnabled(row);
    }
}

bool ActivityController::isCovered() const {
    const auto window = navigationController();
    return presentedViewController() || (window && window->presentedViewController());
}

void ActivityController::showInfo() {
    const auto *selected = table_->selected();
    if (!selected || selected->processes.empty()) {
        return;
    }
    // Of an application, the program that started the others. Those of none have no first one.
    const ActivityRow row = *selected;
    const bool isOne = row.isProgram || row.kind == ActivityGroup::Kind::Application;
    const auto info = std::make_shared<InfoSheet>(
        row.title,
        row.isProgram                                  ? tr("Program")
        : row.kind == ActivityGroup::Kind::Application ? tr("Application")
        : row.kind == ActivityGroup::Kind::Background  ? tr("Programs of yours without a window")
                                                       : tr("Programs of the system"),
        iconOf(row)
    );
    FormSection use{.header = tr("Now")};
    use.rows = {
        FormRow::labeled("CPU", percentText(row.use.processor)),
        FormRow::labeled(tr("Memory"), sizeText(static_cast<double>(row.use.memory))),
        FormRow::labeled("GPU", percentText(row.use.graphics)),
        FormRow::labeled(tr("Disk"), sizeText(row.use.disk) + "/s"),
        FormRow::labeled(tr("Network"), sizeText(row.use.network) + "/s")
    };
    if (!row.isProgram) {
        use.rows.push_back(FormRow::labeled(tr("Programs"), std::to_string(row.processes.size())));
    }
    std::vector<FormSection> sections{std::move(use)};
    info->setSections(sections);
    const auto sheet = InfoSheet::withBar(info);
    sheet_ = sheet;
    // The keys would go on to the row, under it.
    if (const auto owner = view()->window()) {
        owner->focusSystem().focus(nullptr);
    }
    present(sheet);
    if (isOne) {
        actions_.describe(
            row.processes.front().id,
            [weak = std::weak_ptr(info), sections = std::move(sections)](const auto &facts) mutable {
                const auto info = weak.lock();
                if (!info || facts.empty()) {
                    return;
                }
                FormSection general{.header = tr("General")};
                for (const auto &[title, value] : facts) {
                    general.rows.push_back(FormRow::labeled(title, value));
                }
                sections.push_back(std::move(general));
                info->setSections(std::move(sections));
            }
        );
    }
}

void ActivityController::updateSearchResults(SearchController &) {
    bar_->update();
    update();
}

bool ActivityController::canQuit(const ActivityRow &row) {
    return row.isProgram ? row.processes.front().isOwn : row.kind == ActivityGroup::Kind::Application;
}

void ActivityController::quit(bool isForced) {
    const auto *selected = table_->selected();
    if (!selected || !canQuit(*selected)) {
        return;
    }
    // It may change while the question is there.
    const ActivityRow row = *selected;
    const auto count = row.processes.size();
    const std::string message =
        row.isProgram && isVital(row.processes.front()) ? tr("Your session may end with it.")
        : count > 1 ? tr("Its ") + std::to_string(count) +
                          tr(" programs end with it. Forced, it loses what is not saved.")
                    : tr("Forced, it loses what is not saved.");
    const auto alert = AlertController::create(tr("Quit “") + row.title + "”?", message);
    const auto force =
        AlertAction::create(tr("Force Quit"), AlertAction::Style::Destructive, [this, row](AlertAction &) {
            actions_.quit(row, true);
        });
    if (!isForced) {
        const auto ask =
            AlertAction::create(tr("Quit"), AlertAction::Style::Default, [this, row](AlertAction &) {
                actions_.quit(row, false);
            });
        alert->addAction(ask);
        alert->setPreferredAction(ask);
    }
    alert->addAction(force);
    alert->addAction(AlertAction::create(tr("Cancel"), AlertAction::Style::Cancel));
    present(alert);
}

void ActivityController::tell(const std::string &title, const std::string &problem) {
    const auto alert = AlertController::create(title, problem);
    alert->addAction(AlertAction::create("OK", AlertAction::Style::Cancel));
    present(alert);
}

} // namespace dewmorph
