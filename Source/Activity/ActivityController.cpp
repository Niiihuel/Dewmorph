//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/ActivityController.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Morphglass/Views/TableView/TableView.h"
#include <algorithm>
#include <array>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double margin = 12;
constexpr double topMargin = 6;
constexpr double barMargin = 8;

struct Look {
    Resource resource;
    const char *title;
};

constexpr std::array looks{
    Look{Resource::Processor, "CPU"},
    Look{Resource::Memory, "Memory"},
    Look{Resource::Graphics, "GPU"},
    Look{Resource::Disk, "Disk"},
    Look{Resource::Network, "Network"}
};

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
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({activity});
    navigation->setAdditionalSafeAreaInsets({barMargin, 0, 0, 0});
    auto *self = activity.get();
    for (const char *input : {"w", "q"}) {
        navigation->addKeyCommand({.input = input, .handler = self->actions_.close});
    }
    navigation->addKeyCommand({.input = "f", .handler = [self] { self->search_->setActive(true); }});
    navigation->addKeyCommand({.key = Key::Escape, .modifiers = 0, .handler = [self] {
                                   self->search_->setActive(false);
                               }});
    for (const Look &look : looks) {
        const auto number = static_cast<char>('1' + (&look - looks.data()));
        navigation->addKeyCommand({.input = std::string(1, number), .handler = [self, &look] {
                                       self->open(look.resource);
                                   }});
    }
    for (const Key key : {Key::Delete, Key::ForwardDelete}) {
        navigation->addKeyCommand({.key = key, .modifiers = 0, .handler = [self] { self->quit(false); }});
    }
    return navigation;
}

ActivityController::ActivityController(ActivityActions actions) : actions_(std::move(actions)) {
    setTitle("Activity");
}

void ActivityController::viewDidLoad() {
    ViewController::viewDidLoad();
    resources_ = std::make_shared<SegmentedControl>();
    std::vector<Segment> segments;
    for (const Look &look : looks) {
        segments.push_back({.title = look.title});
    }
    resources_->setSegments(std::move(segments));
    resources_->setAccessibilityLabel("Resource");
    resources_->addAction(
        [this](const auto &) { open(looks[resources_->selectedSegmentIndex().value_or(0)].resource); },
        ControlEvent::ValueChanged
    );
    navigationItem()->setTitleView(resources_);
    panel_ = ActivityPanel::create();
    view()->addSubview(panel_);
    table_ = ActivityTable::create(
        {.sort = [this](Resource resource) { sortBy(resource); },
         .expand =
             [this](const std::string &key) {
                 if (!expanded_.erase(key)) {
                     expanded_.insert(key);
                 }
                 update();
             },
         .select = [this] { updateButton(); },
         .quit = [this](bool isForced) { quit(isForced); },
         .canQuit = canQuit,
         .icon = [this](const ActivityRow &row) -> std::shared_ptr<const Image> {
             if (const auto found = icons_.find(row.application); found != icons_.end() && found->second) {
                 return found->second;
             }
             return Image::systemNamed(
                 row.kind == ActivityGroup::Kind::Application  ? "square.stack"
                 : row.kind == ActivityGroup::Kind::Background ? "gearshape"
                                                               : "laptopcomputer",
                 ImageSymbolConfiguration::withPointSize(14, ImageSymbolWeight::Medium)
             );
         }}
    );
    view()->addSubview(table_);
    nothing_ = std::make_shared<Label>();
    nothing_->setText("No Results");
    nothing_->setTextColor(Color::secondaryLabel());
    nothing_->setTextAlignment(TextAlignment::Center);
    nothing_->setHidden(true);
    view()->addSubview(nothing_);
    search_ = SearchController::create();
    search_->setSearchResultsUpdater(std::static_pointer_cast<ActivityController>(shared_from_this()));
    search_->setHidesNavigationBarDuringPresentation(false);
    search_->searchBar()->setPlaceholder("Search");
    navigationItem()->setSearchController(search_);
    navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::IntegratedButton);
    // In a small window it would be over the numbers.
    navigationItem()->setSearchBarPlacementAllowsToolbarIntegration(false);
    navigationItem()->setLeftBarButtonItem(
        BarButtonItem::systemItem(BarButtonSystemItem::Close, actions_.close)
    );
    button_ = std::make_shared<BarButtonItem>("Quit", [this] { quit(false); });
    navigationItem()->setRightBarButtonItem(button_);
    open(shown_);
}

void ActivityController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto safe = view()->safeAreaInsets();
    const auto size = view()->bounds().size;
    const double top = safe.top + topMargin;
    const double bottom = size.height - margin - ActivityPanel::height;
    panel_->setFrame({margin, bottom, std::max(0.0, size.width - 2 * margin), ActivityPanel::height});
    table_->setFrame({0, top, size.width, std::max(0.0, bottom - margin - top)});
    nothing_->setFrame(table_->frame());
}

void ActivityController::show(ComputerUse use, const std::map<uint32_t, std::string> &windows) {
    groups_ = groupProcesses(use.processes, windows);
    for (const ActivityGroup &group : groups_) {
        if (!group.application.empty() && known_.insert(group.application).second) {
            actions_.findLook(group.application);
        }
    }
    for (const Look &look : looks) {
        const ResourceUse &now = uses_[look.resource] = resourceUse(look.resource, use);
        Levels &levels = levels_[look.resource];
        levels.push_back(now.levels);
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

void ActivityController::sortBy(Resource resource) {
    // Names begin at the first one, and what is used at the most.
    const bool isFirst = resource == Resource::Name;
    sort_ = {resource, sort_.resource == resource ? !sort_.isAscending : isFirst};
    update();
}

void ActivityController::open(Resource resource) {
    shown_ = resource;
    const auto look = std::ranges::find(looks, resource, &Look::resource);
    resources_->setSelectedSegmentIndex(static_cast<size_t>(look - looks.begin()), true);
    table_->setResources({Resource::Processor, Resource::Memory, resource});
    sort_ = {resource};
    showPanel();
    update();
}

void ActivityController::showPanel() {
    if (const auto use = uses_.find(shown_); use != uses_.end()) {
        const auto look = std::ranges::find(looks, shown_, &Look::resource);
        const bool isOfBytes = shown_ == Resource::Disk || shown_ == Resource::Network;
        panel_->show(look->title, use->second, levels_[shown_], isOfBytes);
    }
}

void ActivityController::update() {
    if (!isViewLoaded() || !table_) {
        return;
    }
    const std::string text = search_ ? std::string(search_->searchBar()->text()) : "";
    table_->setRows(activityRows(groups_, sort_, expanded_, text, names_), sort_);
    nothing_->setHidden(text.empty() || !table_->rows().empty());
    updateButton();
}

void ActivityController::updateButton() {
    if (button_) {
        const auto *row = table_->selected();
        button_->setEnabled(row && canQuit(*row));
    }
}

void ActivityController::updateSearchResults(SearchController &) {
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
        row.isProgram && isVital(row.processes.front()) ? "Your session may end with it."
        : count > 1
            ? "Its " + std::to_string(count) + " programs end with it. Forced, it loses what is not saved."
            : "Forced, it loses what is not saved.";
    const auto alert = AlertController::create("Quit “" + row.title + "”?", message);
    const auto force =
        AlertAction::create("Force Quit", AlertAction::Style::Destructive, [this, row](AlertAction &) {
            actions_.quit(row, true);
        });
    if (!isForced) {
        const auto ask = AlertAction::create("Quit", AlertAction::Style::Default, [this, row](AlertAction &) {
            actions_.quit(row, false);
        });
        alert->addAction(ask);
        alert->setPreferredAction(ask);
    }
    alert->addAction(force);
    alert->addAction(AlertAction::create("Cancel", AlertAction::Style::Cancel));
    present(alert);
}

void ActivityController::tell(const std::string &title, const std::string &problem) {
    const auto alert = AlertController::create(title, problem);
    alert->addAction(AlertAction::create("OK", AlertAction::Style::Cancel));
    present(alert);
}

} // namespace dewmorph
