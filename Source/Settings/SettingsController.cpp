//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/SettingsController.h"
#include "Appearance/Accent.h"
#include "ControlCenter/SliderRow.h"
#include "Language/Language.h"
#include "Morphglass/Controllers/Transition/TransitionContext.h"
#include "Morphglass/Controllers/Transition/TransitionCoordinator.h"
#include "Morphglass/Controllers/Transition/ZoomTransition.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/ControlTile/ControlTile.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Morphglass/Views/SearchTextField/SearchTextField.h"
#include "Windows/WindowFrame.h"
#include "Updates/NotesView.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;
using lightmorph::Rect;
using lightmorph::Size;

constexpr double margin = 22;
constexpr double topMargin = 8;
// The title leaves the buttons of the bar room.
constexpr double titleMargin = 72;
constexpr double fadingTime = 0.2;
constexpr double gap = ControlTile::spacing;
// The least a tile may have, and the most, as the window is larger.
constexpr double leastWidth = 150;
constexpr double leastHeight = 108;
constexpr double mostHeight = 136;
constexpr size_t mostColumns = 4;
constexpr double widest = 860;
// The looks to choose from.
constexpr double lookRadius = 12;
constexpr double accentSide = 34;
constexpr lightmorph::Size sizeCard{92, 76};

std::shared_ptr<MenuController> makeForm() {
    return std::make_shared<MenuController>(MenuController::width, MenuController::Style::Form);
}

class Pages final : public NavigationController {
    public:
    std::function<void()> laidOut;

    protected:
    void viewDidLayoutSubviews() override {
        NavigationController::viewDidLayoutSubviews();
        if (laidOut) {
            laidOut();
        }
    }
};

} // namespace

std::shared_ptr<NavigationController>
SettingsController::create(const std::shared_ptr<SettingsController> &settings) {
    const auto navigation = std::make_shared<Pages>();
    navigation->setViewControllers({settings});
    navigation->setDelegate(settings);
    setUpBar(*navigation);
    // That of the kit comes from the side, and the pages from their tiles: one for all of them fades from
    // each name to the next.
    const auto bar = navigation->navigationBar();
    bar->addSubview(settings->title_);
    navigation->laidOut = [bar = bar.get(), title = settings->title_.get()] {
        title->setFrame(
            {titleMargin, 0, std::max(0.0, bar->bounds().size.width - 2 * titleMargin), barItemHeight}
        );
    };
    const auto addKey = [&](KeyCommand key, void (SettingsController::*act)()) {
        key.handler = [self = settings.get(), act] { (self->*act)(); };
        navigation->addKeyCommand(std::move(key));
    };
    addKey({.key = Key::Escape, .modifiers = 0}, &SettingsController::goBack);
    addKey({.input = "["}, &SettingsController::goBack);
    for (const char *input : {"w", "q"}) {
        navigation->addKeyCommand({.input = input, .handler = settings->close_});
    }
    navigation->addKeyCommand({.input = "f", .handler = [self = settings.get()] {
                                   self->navigationController()->popToRootViewController(false);
                                   self->search_->setActive(true);
                               }});
    return navigation;
}

SettingsController::SettingsController(SettingsActions actions, std::function<void()> close)
    : actions_(std::move(actions)), close_(std::move(close)) {
    setTitle(tr("Settings"));
    title_ = std::make_shared<Label>();
    title_->setText(title());
    title_->setFont(Font::systemFont(15, FontWeight::Bold));
    title_->setTextColor(Color::label());
    title_->setTextAlignment(TextAlignment::Center);
    title_->setContentTransition(ContentTransition::opacity());
    actions_.openNetwork = [this](const std::string &name) {
        openPage([this, name] { return networkSections(name, false); });
    };
    actions_.openDevice = [this](const std::string &path) {
        openPage([this, path] { return deviceSections(path); });
    };
    actions_.openHealth = [this] {
        openPage([this] { return batteryPage(state_.battery, [this] { closePage(1); }); });
    };
    actions_.openUpdates = [this] {
        openPage([this] { return updatesPage(state_, actions_, [this] { closePage(1); }); });
    };
    actions_.openUpdate = [this](const std::string &name) {
        const auto update = updateOf(state_, name);
        if (!update) {
            return;
        }
        // What is known of it stays, unless it was not for the lack of a connection.
        const Update &known = state_.notes.update;
        if (known.name != name || known.after != update->after || state_.notes.hasFailed) {
            actions_.askNotes(*update);
        }
        openPage([this, name, notes = NotesView::create(), index = pages_.size()] {
            if (state_.notes.update.name == name) {
                notes->setNotes(state_.notes);
            }
            return updatePage(state_, name, actions_, notes, [this, index] { closePage(index); });
        });
    };
    actions_.openLayout = [this](const KeyboardLayout &layout) {
        openPage([this, layout] { return layoutPage(state_, layout, actions_, [this] { closePage(1); }); });
    };
    actions_.openLayouts = [this](const std::string &language) {
        openPage([this, language] {
            return layoutsPage(state_, language, actions_, [this] { closePage(1); });
        });
    };
    actions_.openApplications = [this] {
        actions_.findApplications();
        openPage([this] {
            return applicationsPage(state_.applications, actions_, [this] { closePage(1); });
        });
    };
    actions_.openPackage = [this](const Package &package) {
        if (state_.packages.asked != package.name || !state_.packages.change) {
            actions_.askPackage(package);
        }
        openPage([this, name = package.name] { return packageSections(name, false); });
    };
    actions_.openAddresses = [this](const std::string &settings) {
        openPage(
            [this, settings, index = pages_.size(), wanted = std::make_shared<std::optional<IPSettings>>()]()
                -> std::optional<std::vector<MenuSection>> {
                const IPSettings *now = state_.network.addresses(settings);
                // One that is out of reach for a moment keeps its page, and what is written there.
                return now ? std::optional(addressesPage(
                                 *now,
                                 wanted,
                                 actions_.status,
                                 [this] { update(); },
                                 [this, index] { closePage(index); }
                             ))
                           : std::nullopt;
            }
        );
    };
    actions_.openTunnel = [this](const std::string &path) {
        openPage([this, path] { return tunnelSections(path, false); });
    };
}

void SettingsController::viewDidLoad() {
    ViewController::viewDidLoad();
    scroll_ = std::make_shared<ScrollView>();
    scroll_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    scroll_->setDelegate(std::static_pointer_cast<SettingsController>(shared_from_this()));
    view()->addSubview(scroll_);
    for (const PaneLook &look : allPanes()) {
        const auto tile = PaneTile::create(look, [this, pane = look.pane] { open(pane); });
        scroll_->addSubview(tile);
        tiles_.push_back(tile);
    }
    results_ = makeForm();
    search_ = SearchController::create(results_);
    search_->setSearchResultsUpdater(std::static_pointer_cast<SettingsController>(shared_from_this()));
    search_->setHidesNavigationBarDuringPresentation(false);
    search_->searchBar()->setPlaceholder(tr("Search"));
    navigationItem()->setSearchController(search_);
    navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::IntegratedButton);
    navigationItem()->setLeftBarButtonItem(BarButtonItem::systemItem(BarButtonSystemItem::Close, close_));
    navigationItem()->setTitleView(std::make_shared<View>());
    update();
}

void SettingsController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto safe = view()->safeAreaInsets();
    const auto size = view()->bounds().size;
    if (size.width <= 2 * margin) {
        return;
    }
    const double height = std::max(0.0, size.height - safe.top - safe.bottom);
    scroll_->setFrame({0, safe.top, size.width, height});
    std::vector<std::shared_ptr<PaneTile>> shown;
    std::vector<bool> areWide;
    for (const auto &tile : tiles_) {
        if (!tile->isHidden()) {
            shown.push_back(tile);
            areWide.push_back(tile->look().isWide);
        }
    }
    const double inner = std::min(widest, size.width - 2 * margin);
    const auto columns =
        std::clamp<size_t>(static_cast<size_t>((inner + gap) / (leastWidth + gap)), 1, mostColumns);
    const auto places = placeTiles(areWide, columns);
    size_t rows = 1;
    for (const TilePlace &place : places) {
        rows = std::max(rows, place.row + 1);
    }
    // All of them are in view while they can.
    const auto count = static_cast<double>(rows);
    const double tileHeight =
        std::clamp((height - topMargin - margin + gap) / count - gap, leastHeight, mostHeight);
    const double tileWidth = (inner + gap) / static_cast<double>(columns) - gap;
    const double left = (size.width - inner) / 2;
    for (size_t index = 0; index < shown.size(); ++index) {
        const auto &[column, row, width] = places[index];
        shown[index]->setFrame(
            {left + static_cast<double>(column) * (tileWidth + gap),
             topMargin + static_cast<double>(row) * (tileHeight + gap),
             static_cast<double>(width) * (tileWidth + gap) - gap,
             tileHeight}
        );
    }
    scroll_->setContentSize({size.width, topMargin + count * (tileHeight + gap) - gap + margin});
    scrollViewDidScroll(*scroll_);
}

void SettingsController::scrollViewDidScroll(ScrollView &scroll) {
    // What is under half a point is not a scroll.
    fade_.update(*view(), scroll, scroll.contentSize().height > scroll.bounds().size.height + 0.5);
}

bool SettingsController::isGrip(Point point) const {
    const auto navigation = navigationController();
    return navigation && isGripOfBar(*navigation, point);
}

void SettingsController::change(const std::function<void(SettingsState &state)> &edit) {
    edit(state_);
    update();
}

void SettingsController::open(Pane pane, const std::string &row) {
    const auto navigation = navigationController();
    if (!navigation || pane_ || !isThere(pane, state_)) {
        return;
    }
    pane_ = pane;
    makeViews(pane);
    updateViews();
    const auto tile = std::ranges::find(tiles_, pane, [](const auto &each) { return each->look().pane; });
    openPage(
        [this, pane]() -> std::optional<std::vector<MenuSection>> {
            return paneSections(pane, state_, actions_, views_);
        },
        (*tile)->look().title,
        *tile
    );
    if (pages_.empty()) {
        pane_.reset();
        return;
    }
    if (!row.empty()) {
        pages_.back().controller->view()->layoutIfNeeded();
        pages_.back().controller->reveal(row);
    }
    if (pane == Pane::WiFi && state_.network.isOn) {
        actions_.status.scan();
    }
    if (pane == Pane::Bluetooth) {
        actions_.status.search(true);
    }
    // Those of the updates have their name and their icon.
    if (pane == Pane::Applications || pane == Pane::Updates) {
        actions_.readPackages();
    }
    if (pane == Pane::Updates && !state_.updates.wasChecked) {
        actions_.checkUpdates();
    }
}

void SettingsController::openPage(
    Sections sections, const std::string &title, const std::shared_ptr<View> &source
) {
    auto first = sections();
    const auto navigation = navigationController();
    if (!navigation || !first || first->empty()) {
        return;
    }
    const auto page = makeForm();
    page->setTitle(title);
    page->navigationItem()->setTitleView(std::make_shared<View>());
    page->navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    page->navigationItem()->setBackButtonDisplayMode(BackButtonDisplayMode::Minimal);
    show(*page, std::move(*first));
    if (source) {
        page->setPreferredTransition(
            ZoomTransition{
                .sourceView = [weak = std::weak_ptr(source)](ViewController &) { return weak.lock(); },
                .dimmingColor = Color::clear()
            }
        );
    }
    const size_t before = navigation->viewControllers().size();
    navigation->pushViewController(page);
    // It does not while another page is still moving.
    if (navigation->viewControllers().size() > before) {
        pages_.push_back({page, std::move(sections)});
    }
}

void SettingsController::closePage(size_t index) {
    if (index && index < pages_.size()) {
        navigationController()->popToViewController(pages_[index - 1].controller);
    }
}

void SettingsController::goBack() {
    if (search_->isActive()) {
        search_->setActive(false);
    } else {
        navigationController()->popViewController();
    }
}

void SettingsController::willShow(
    NavigationController &navigation, const std::shared_ptr<ViewController> &controller, bool animated
) {
    const bool isHome = controller.get() == this;
    const auto go = [this, controller, isHome, animated] {
        View::animate(animated ? fadingTime : 0, [&] {
            title_->setText(controller->title());
            // Neither the pages nor the tiles have a background, and each would be seen through the other.
            for (const auto &tile : tiles_) {
                tile->setAlpha(isHome || tile->look().pane == pane_ ? 1 : 0);
            }
            if (isHome && !pages_.empty()) {
                pages_.front().controller->view()->setAlpha(0);
            } else {
                controller->view()->setAlpha(1);
            }
        });
    };
    if (pages_.empty() && !isHome) {
        View::performWithoutAnimation([&] { controller->view()->setAlpha(0); });
    }
    const auto coordinator = navigation.transitionCoordinator();
    const auto context = coordinator ? coordinator->context() : nullptr;
    if (context && context->initiallyInteractive()) {
        // One that is dragged may still stay.
        coordinator->notifyWhenInteractionChanges([go](const TransitionContext &now) {
            if (!now.transitionWasCancelled()) {
                go();
            }
        });
    } else {
        go();
    }
}

void SettingsController::didShow(
    NavigationController &navigation, const std::shared_ptr<ViewController> &, bool
) {
    const size_t open = navigation.viewControllers().size() - 1;
    pages_.resize(std::min(pages_.size(), open));
    if (pages_.empty() && pane_) {
        if (pane_ == Pane::Bluetooth) {
            actions_.status.search(false);
        }
        if (pane_ == Pane::Applications) {
            actions_.findPackages("");
        }
        pane_.reset();
        views_ = {};
        preview_.reset();
        slider_.reset();
        progress_.reset();
        packageSearch_.reset();
        choices_.reset();
        accents_.reset();
        sizes_.reset();
        shown_.clear();
    }
}

void SettingsController::show(MenuController &page, std::vector<MenuSection> sections) {
    auto &first = sections.front().rows;
    if (!first.empty() && first.front().kind == MenuRow::Kind::Back) {
        page.setTitle(first.front().title);
        first.erase(first.begin());
        if (first.empty()) {
            sections.erase(sections.begin());
        }
    }
    page.setSections(sections);
}

std::optional<std::vector<MenuSection>>
SettingsController::networkSections(const std::string &name, bool isForgetting) {
    if (!state_.network.isOn) {
        return std::vector<MenuSection>{};
    }
    // One that is out of reach for a moment keeps its page, and what is written there.
    const auto network = std::ranges::find(state_.network.networks, name, &WiFiNetwork::name);
    if (network == state_.network.networks.end()) {
        return std::nullopt;
    }
    if (isForgetting) {
        return forgettingPage(*network, actions_.status, [this] { closePage(2); });
    }
    return networkPage(
        *network,
        actions_.status,
        [this] { closePage(1); },
        [this, name] { openPage([this, name] { return networkSections(name, true); }); },
        actions_.openAddresses
    );
}

std::vector<MenuSection> SettingsController::tunnelSections(const std::string &path, bool isRemoving) {
    const auto tunnel = std::ranges::find(state_.network.tunnels, path, &Tunnel::path);
    if (tunnel == state_.network.tunnels.end()) {
        return {};
    }
    if (isRemoving) {
        return removingPage(*tunnel, actions_, [this] { closePage(2); });
    }
    return tunnelPage(
        *tunnel,
        actions_,
        [this] { closePage(1); },
        [this, path] { openPage([this, path] { return tunnelSections(path, true); }); }
    );
}

std::vector<MenuSection> SettingsController::packageSections(const std::string &name, bool isRemoving) {
    if (isRemoving) {
        return removingPage(state_.packages, name, actions_, [this] { closePage(2); });
    }
    return packagePage(
        state_.packages,
        name,
        actions_,
        [this] { closePage(1); },
        [this, name] { openPage([this, name] { return packageSections(name, true); }); }
    );
}

std::vector<MenuSection> SettingsController::deviceSections(const std::string &path) {
    const auto device = std::ranges::find(state_.bluetooth.devices, path, &BluetoothDevice::path);
    if (!state_.bluetooth.isOn || device == state_.bluetooth.devices.end()) {
        return {};
    }
    return devicePage(*device, actions_.status, [this] { closePage(1); });
}

void SettingsController::makeViews(Pane pane) {
    using Shows = ScreenPreview::Shows;
    if (pane == Pane::Bar || pane == Pane::Display || pane == Pane::Wallpaper) {
        preview_ = ScreenPreview::create(Shows::Desktop);
    } else if (pane == Pane::Notifications) {
        preview_ = ScreenPreview::create(Shows::Notification);
    } else if (pane == Pane::LockScreen) {
        preview_ = ScreenPreview::create(Shows::Lock);
    }
    if (pane == Pane::Sound) {
        slider_ = SliderRow::volume([this](double volume) {
            if (state_.audio.output) {
                actions_.status.setVolume(state_.audio.output->nodes, volume);
            }
        });
    } else if (pane == Pane::Display) {
        slider_ = SliderRow::brightness(actions_.status.setBrightness);
        scales_.clear();
        sizes_ = ChoiceGrid::create({.least = sizeCard, .gap = 10}, [this](size_t index) {
            actions_.setScale(scales_.at(index));
        });
    } else if (pane == Pane::Applications) {
        packageSearch_ = std::make_shared<SearchTextField>();
        packageSearch_->setPlaceholder(tr("Search Installed and New Applications"));
        packageSearch_->addAction(
            [this](const auto &) { actions_.findPackages(packageSearch_->text()); },
            ControlEvent::EditingChanged
        );
    } else if (pane == Pane::Updates) {
        progress_ = std::make_shared<ProgressBar>();
    } else if (pane == Pane::Appearance) {
        choices_ = ChoiceGrid::create({.least = {196, 144}, .gap = 24}, [this](size_t index) {
            const bool isAutomatic = index == 2;
            actions_.changeShell([&](ShellSettings &now) { now.isAutomatic = isAutomatic; });
            // The shell sees to the other.
            if (!isAutomatic) {
                actions_.changeAppearance([index](Appearance &now) { now.isDark = index == 1; });
            }
        });
        const auto light = ChoiceView::create(tr("Light"), lookRadius, true);
        light->setWindow(UserInterfaceStyle::Light);
        const auto dark = ChoiceView::create(tr("Dark"), lookRadius, true);
        dark->setWindow(UserInterfaceStyle::Dark);
        const auto both = ChoiceView::create(tr("Auto"), lookRadius, true);
        both->setBothWindows();
        choices_->setChoices({light, dark, both});
        accents_ = ChoiceGrid::create({.least = {accentSide, accentSide}, .gap = 10}, [this](size_t index) {
            actions_.changeAppearance([index](Appearance &now) { now.accent = allAccents()[index].name; });
        });
        std::vector<std::shared_ptr<ChoiceView>> dots;
        for (const Accent &each : allAccents()) {
            const auto dot = ChoiceView::create(each.title, accentSide / 2 - 5, false);
            dot->setColor(each.color);
            dots.push_back(dot);
        }
        accents_->setChoices(dots);
    } else if (pane == Pane::Wallpaper) {
        choices_ = ChoiceGrid::create({.least = {150, 98}, .gap = 6, .grows = true}, [this](size_t index) {
            actions_.changeAppearance([&](Appearance &now) { now.wallpaper = shown_.at(index); });
        });
    }
    views_ = {
        .preview = preview_,
        .slider = slider_,
        .choices = choices_,
        .accents = accents_,
        .sizes = sizes_,
        .progress = progress_,
        .search = packageSearch_
    };
}

void SettingsController::updateViews() {
    if (preview_) {
        preview_->update(state_);
    }
    if (slider_) {
        slider_->setValue(
            pane_ == Pane::Sound ? heardVolume(state_.audio.output) : state_.brightness.value_or(0)
        );
    }
    if (progress_) {
        progress_->setProgress(state_.updates.progress);
    }
    if (pane_ == Pane::Appearance) {
        const auto *wallpaper = state_.wallpaper();
        for (const auto &choice : choices_->choices()) {
            choice->setPicture(wallpaper ? wallpaper->small : nullptr);
        }
        choices_->setChosen(
            state_.shell.isAutomatic   ? std::optional<size_t>(2)
            : state_.appearance.isDark ? std::optional<size_t>(*state_.appearance.isDark)
                                       : std::nullopt
        );
        const auto chosen = std::ranges::find(allAccents(), state_.appearance.accent, &Accent::name);
        accents_->setChosen(static_cast<size_t>(chosen - allAccents().begin()));
    } else if (pane_ == Pane::Display && state_.screen) {
        const Screen &screen = *state_.screen;
        // The one that it had stays, to go back to.
        if (std::ranges::find(scales_, screen.scale) == scales_.end()) {
            scales_ = screenScales(screen);
            std::vector<std::shared_ptr<ChoiceView>> buttons;
            for (const double each : scales_) {
                buttons.push_back(ChoiceView::create(screenSizeText(screen, each), lookRadius, true));
                buttons.back()->setButton(each / usualScale(screen));
            }
            sizes_->setChoices(buttons);
        }
        const auto size = std::ranges::find(scales_, screen.scale);
        sizes_->setChosen(static_cast<size_t>(size - scales_.begin()));
    } else if (pane_ == Pane::Wallpaper) {
        std::vector<std::filesystem::path> files;
        std::ranges::transform(state_.wallpapers, std::back_inserter(files), &Wallpaper::file);
        if (files != shown_) {
            shown_ = files;
            std::vector<std::shared_ptr<ChoiceView>> pictures;
            for (const Wallpaper &each : state_.wallpapers) {
                pictures.push_back(ChoiceView::create(each.name, lookRadius, false));
                pictures.back()->setPicture(each.small);
            }
            choices_->setChoices(pictures);
        }
        const auto chosen = std::ranges::find(shown_, state_.appearance.wallpaper);
        choices_->setChosen(static_cast<size_t>(chosen - shown_.begin()));
    }
}

void SettingsController::update() {
    if (!isViewLoaded()) {
        return;
    }
    bool isNew = false;
    for (const auto &tile : tiles_) {
        const bool isHidden = !isThere(tile->look().pane, state_);
        isNew = isNew || tile->isHidden() != isHidden;
        tile->setHidden(isHidden);
        tile->update(state_);
    }
    if (isNew) {
        view()->setNeedsLayout();
    }
    updateViews();
    for (size_t index = 0; index < pages_.size(); ++index) {
        auto sections = pages_[index].sections();
        if (sections && sections->empty()) {
            closePage(index);
            break;
        }
        if (sections) {
            show(*pages_[index].controller, std::move(*sections));
        }
    }
}

void SettingsController::updateSearchResults(SearchController &search) {
    const std::string text(search.searchBar()->text());
    // The results have no background of their own either.
    scroll_->setHidden(!text.empty());
    if (text.empty()) {
        return;
    }
    MenuSection found{.title = ""};
    for (const SettingsHit &hit : findSettings(text, state_, actions_)) {
        const auto look = std::ranges::find(allPanes(), hit.pane, &PaneLook::pane);
        found.rows.push_back(
            {.id = std::to_string(static_cast<int>(hit.pane)) + " " + hit.row,
             .title = hit.title,
             .value = hit.row.empty() ? "" : look->title,
             .icon = look->symbol,
             .isPage = true,
             .action = [this, hit] {
                 search_->setActive(false, false);
                 open(hit.pane, hit.row);
             }}
        );
    }
    if (found.rows.empty()) {
        found.rows.push_back(
            {.id = "nothing", .title = tr("No Results"), .isPlain = true, .isEnabled = false}
        );
    }
    results_->setSections({std::move(found)});
}

} // namespace dewmorph
