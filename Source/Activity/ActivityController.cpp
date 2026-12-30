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

constexpr double margin = 18;
constexpr double topMargin = 8;
constexpr double barMargin = 8;
constexpr double gap = 12;
constexpr double cardHeight = 88;
// Under this the table needs the room of the panel.
constexpr double leastWithPanel = 620;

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
    std::map<Resource, Color> colors;
    for (const CardLook &look :
         {CardLook{Resource::Processor, "cpu", "CPU", Color::systemBlue()},
          CardLook{Resource::Memory, "memorychip", "Memory", Color::systemGreen()},
          CardLook{Resource::Graphics, "cube", "GPU", Color::systemPurple()},
          CardLook{Resource::Disk, "internaldrive", "Disk", Color::systemOrange(), Color::systemTeal()},
          CardLook{
              Resource::Network, "arrow.up.arrow.down", "Network", Color::systemPink(), Color::systemIndigo()
          }}) {
        const auto card = ActivityCard::create(look);
        card->addAction(
            [this, resource = look.resource](const auto &) { sortBy(resource); }, ControlEvent::TouchUpInside
        );
        view()->addSubview(card);
        cards_.push_back(card);
        colors[look.resource] = look.color;
    }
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
    table_->setColors(std::move(colors));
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
    navigationItem()->setLeftBarButtonItem(
        BarButtonItem::systemItem(BarButtonSystemItem::Close, actions_.close)
    );
    button_ = std::make_shared<BarButtonItem>("Quit", [this] { quit(false); });
    navigationItem()->setRightBarButtonItem(button_);
    update();
}

void ActivityController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto safe = view()->safeAreaInsets();
    const auto size = view()->bounds().size;
    const double inner = std::max(0.0, size.width - 2 * margin);
    const auto count = static_cast<double>(cards_.size());
    const double width = std::max(0.0, (inner - (count - 1) * gap) / count);
    double x = margin;
    double top = safe.top + topMargin;
    for (const auto &card : cards_) {
        card->setFrame({x, top, width, cardHeight});
        x += width + gap;
    }
    top += cardHeight + gap;
    panel_->setHidden(size.height < leastWithPanel);
    panel_->setFrame({margin, top, inner, ActivityPanel::height});
    if (!panel_->isHidden()) {
        top += ActivityPanel::height + gap;
    }
    table_->setFrame({margin, top, inner, std::max(0.0, size.height - top - margin)});
    nothing_->setFrame(table_->frame());
}

void ActivityController::show(ComputerUse use, const std::map<uint32_t, std::string> &windows) {
    groups_ = groupProcesses(use.processes, windows);
    for (const ActivityGroup &group : groups_) {
        if (!group.application.empty() && known_.insert(group.application).second) {
            actions_.findLook(group.application);
        }
    }
    for (const auto &card : cards_) {
        const Resource resource = card->look().resource;
        uses_[resource] = resourceUse(resource, use);
        card->add(uses_[resource]);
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
    if (!isFirst && shown_ != resource) {
        shown_ = resource;
        showPanel();
    }
    update();
}

void ActivityController::showPanel() {
    const auto card =
        std::ranges::find_if(cards_, [this](const auto &each) { return each->look().resource == shown_; });
    if (const auto use = uses_.find(shown_); card != cards_.end() && use != uses_.end()) {
        panel_->show((*card)->look(), use->second, (*card)->levels());
    }
}

void ActivityController::update() {
    if (!isViewLoaded() || !table_) {
        return;
    }
    const std::string text = search_ ? std::string(search_->searchBar()->text()) : "";
    table_->setRows(activityRows(groups_, sort_, expanded_, text, names_), sort_);
    nothing_->setHidden(text.empty() || !table_->rows().empty());
    for (const auto &card : cards_) {
        card->setSelected(card->look().resource == shown_);
    }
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
