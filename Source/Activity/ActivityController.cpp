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
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Morphglass/Views/TableView/TableView.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <array>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double topMargin = 4;
constexpr double gap = 12;

struct Look {
    Resource resource;
    const char *title;
    const char *symbol;
};

constexpr std::array looks{
    Look{Resource::Processor, "CPU", "cpu"},
    Look{Resource::Memory, "Memory", "memorychip"},
    Look{Resource::Graphics, "GPU", "gauge"},
    Look{Resource::Disk, "Disk", "internaldrive"},
    Look{Resource::Network, "Network", "globe"}
};

const Look &lookOf(Resource resource) {
    return *std::ranges::find(looks, resource, &Look::resource);
}

// Without these the session ends.
bool isVital(const ProcessUse &process) {
    constexpr std::array names{
        "systemd", "niri", "Hyprland", "aqua-tide", "dbus-broker", "dbus-broker-launch", "dbus-daemon"
    };
    return std::ranges::find(names, process.name) != names.end();
}

} // namespace

std::shared_ptr<SplitViewController>
ActivityController::create(const std::shared_ptr<ActivityController> &activity) {
    const auto window = std::make_shared<SplitViewController>();
    auto *self = activity.get();
    self->window_ = window;
    self->places_ = PlacesView::create({.open = [self](size_t index) { self->open(looks[index].resource); }});
    setColumns(window, self->places_, self->places_->scroll(), activity, self->actions_.close);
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
        add({.input = std::to_string(index + 1)}, [self, index] { self->open(looks[index].resource); });
    }
    for (const Key key : {Key::Delete, Key::ForwardDelete}) {
        add({.key = key, .modifiers = 0}, [self] { self->quit(false); });
    }
    return window;
}

ActivityController::ActivityController(ActivityActions actions) : actions_(std::move(actions)) {}

void ActivityController::viewDidLoad() {
    ViewController::viewDidLoad();
    // Not of the whole view, which goes on under the resources.
    ground_ = std::make_shared<View>();
    ground_->setBackgroundColor(MenuController::formBackground());
    view()->addSubview(ground_);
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
         .select = [this] { updateButtons(); },
         .quit = [this](bool isForced) { quit(isForced); },
         .canQuit = canQuit,
         .info = [this] { showInfo(); },
         .icon = [this](const ActivityRow &row) { return iconOf(row); }}
    );
    view()->addSubview(table_);
    nothing_ = std::make_shared<Label>();
    nothing_->setText(tr("No Results"));
    nothing_->setTextColor(Color::secondaryLabel());
    nothing_->setTextAlignment(TextAlignment::Center);
    nothing_->setHidden(true);
    view()->addSubview(nothing_);
    search_ = SearchController::create();
    search_->setSearchResultsUpdater(std::static_pointer_cast<ActivityController>(shared_from_this()));
    search_->setHidesNavigationBarDuringPresentation(false);
    search_->searchBar()->setPlaceholder(tr("Search"));
    navigationItem()->setSearchController(search_);
    navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::IntegratedButton);
    // In a small window it would be over the numbers.
    navigationItem()->setSearchBarPlacementAllowsToolbarIntegration(false);
    bar_.emplace(*this, window_.lock(), actions_.close);
    info_ = std::make_shared<BarButtonItem>(tr("Info"), [this] { showInfo(); });
    info_->setImage(
        Image::systemNamed(
            "info.circle", ImageSymbolConfiguration::withPointSize(barSymbolSize, ImageSymbolWeight::Medium)
        )
    );
    quit_ = std::make_shared<BarButtonItem>(tr("Quit"), [this] { quit(false); });
    navigationItem()->setTrailingItemGroups(
        {std::make_shared<BarButtonItemGroup>(std::vector{info_}),
         std::make_shared<BarButtonItemGroup>(std::vector{quit_})}
    );
    open(shown_);
}

void ActivityController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    bar_->update();
    const auto safe = view()->safeAreaInsets();
    const auto size = view()->bounds().size;
    const double top = safe.top + topMargin;
    const double width = std::max(0.0, size.width - safe.left);
    const double height = ActivityPanel::heightWithin(size.height - top);
    ground_->setFrame({safe.left, 0, width, size.height});
    panel_->setFrame({safe.left, top, width, height});
    const double start = top + height + gap;
    table_->setFrame({safe.left, start, width, std::max(0.0, size.height - start)});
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
        places_->setDetail(static_cast<size_t>(&look - looks.data()), now.brief);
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
    std::vector<PlaceRow> rows;
    for (const Look &look : looks) {
        rows.push_back(
            {.title = tr(look.title),
             .symbol = look.symbol,
             .header = rows.empty() ? tr("Resources") : "",
             .detail = uses_[look.resource].brief,
             .isTinted = true,
             .isSelected = look.resource == resource}
        );
    }
    places_->setRows(std::move(rows));
    bar_->setTitle(tr(lookOf(resource).title));
    table_->setResources({Resource::Processor, Resource::Memory, resource});
    sort_ = {resource};
    showPanel();
    update();
}

void ActivityController::showPanel() {
    if (const auto use = uses_.find(shown_); use != uses_.end()) {
        const bool isOfBytes = shown_ == Resource::Disk || shown_ == Resource::Network;
        panel_->show(tr(lookOf(shown_).title), use->second, levels_[shown_], isOfBytes);
    }
}

void ActivityController::update() {
    if (!isViewLoaded() || !table_) {
        return;
    }
    const std::string text = search_ ? std::string(search_->searchBar()->text()) : "";
    table_->setRows(activityRows(groups_, sort_, expanded_, text, names_), sort_);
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
    const auto window = window_.lock();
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
        FormRow::labeled("CPU", percentText(row.processor)),
        FormRow::labeled(tr("Memory"), sizeText(static_cast<double>(row.memory))),
        FormRow::labeled("GPU", percentText(row.graphics)),
        FormRow::labeled(tr("Disk"), sizeText(row.disk) + "/s"),
        FormRow::labeled(tr("Network"), sizeText(row.network) + "/s")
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
