//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/SettingsController.h"
#include "Appearance/Accent.h"
#include "ControlCenter/SliderRow.h"
#include "Language/Language.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/SearchTextField/SearchTextField.h"
#include "Updates/NotesView.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cmath>
#include <glib.h>

namespace dewmorph {
namespace {
using namespace morphglass;
using Column = SplitViewController::Column;

// The looks to choose from.
constexpr double pictureRadius = 5;
constexpr double smallLookRadius = 6;
constexpr lightmorph::Size smallLook{74, 66};
constexpr lightmorph::Size accentDot{32, 48};
constexpr lightmorph::Size pictureCard{114, 97};

std::shared_ptr<MenuController> makeForm() {
    return std::make_shared<MenuController>(MenuController::width, MenuController::Style::Form);
}

// As many marks, as far from each other.
std::vector<double> evenly(size_t count) {
    std::vector<double> marks;
    for (size_t index = 0; index < count; ++index) {
        marks.push_back(static_cast<double>(index) / static_cast<double>(count - 1));
    }
    return marks;
}

} // namespace

PaneViews SettingsController::Parts::views() const {
    return {
        .header = header ? std::static_pointer_cast<View>(header) : computer,
        .slider = slider,
        .sliders = sliders,
        .choices = choicesRow ? std::static_pointer_cast<View>(choicesRow) : choices,
        .moving = movingFiles.empty() ? nullptr : moving,
        .accents = accentsRow,
        .list = list,
        .controls = controls,
        .progress = progress,
        .search = search,
        .input = input,
        .applications = {applications.begin(), applications.end()}
    };
}

std::shared_ptr<SplitViewController>
SettingsController::create(const std::shared_ptr<SettingsController> &settings) {
    const auto window = std::make_shared<SplitViewController>();
    auto *self = settings.get();
    self->window_ = window;
    self->list_ = PaneList::create(
        [self](const PaneList::Row &row) { self->open(row.pane, row.id); }, [self] { self->updateList(); }
    );
    setColumns(window, self->list_, self->list_->scroll(), settings);
    window->setColumnWidth(
        {.minimum = PaneList::usualWidth, .preferred = PaneList::usualWidth, .maximum = PaneList::usualWidth},
        Column::Primary
    );
    const auto add = [&](KeyCommand key, std::function<void()> act) {
        key.handler = std::move(act);
        window->addKeyCommand(std::move(key));
    };
    add({.key = Key::Escape, .modifiers = 0}, [self] {
        if (const auto &field = self->list_->field(); !field->text().empty()) {
            field->setText("");
            self->updateList();
        } else {
            self->goBack();
        }
    });
    add({.input = "["}, [self] { self->goBack(); });
    add({.input = "]"}, [self] { self->goForward(); });
    for (const char *input : {"w", "q"}) {
        add({.input = input}, self->close_);
    }
    add({.input = "f"}, [self] {
        if (const auto split = self->window_.lock(); split && !split->isShowing(Column::Primary)) {
            togglePlaces(*split);
        }
        self->list_->field()->becomeFirstResponder();
    });
    self->updateList();
    return window;
}

SettingsController::SettingsController(SettingsActions actions, std::function<void()> close)
    : actions_(std::move(actions)), close_(std::move(close)) {
    actions_.openPane = [this](Pane pane) { open(pane); };
    actions_.openNetwork = [this](const std::string &name) {
        openPage([this, name] { return networkSections(name, false); });
    };
    actions_.openDevice = [this](const std::string &path) {
        openPage([this, path] { return deviceSections(path); });
    };
    actions_.openHealth = [this] {
        openPage([this] { return batteryPage(state_.battery, [this] { closePage(); }); });
    };
    actions_.openUpdates = [this] {
        openPage([this] { return updatesPage(state_, actions_, [this] { closePage(); }); });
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
        openPage([this, name, notes = NotesView::create()] {
            if (state_.notes.update.name == name) {
                notes->setNotes(state_.notes);
            }
            return updatePage(state_, name, actions_, notes, [this] { closePage(); });
        });
    };
    actions_.openLayout = [this](const KeyboardLayout &layout) {
        openPage([this, layout] { return layoutPage(state_, layout, actions_, [this] { closePage(); }); });
    };
    actions_.openLayouts = [this](const std::string &language) {
        // That of a language is over with the one that it opens from.
        openPage([this, language] {
            return layoutsPage(state_, language, actions_, [this, language] {
                closePage();
                if (!language.empty()) {
                    closePage();
                }
            });
        });
    };
    actions_.openApplications = [this] {
        actions_.findApplications();
        openPage([this] { return applicationsPage(state_.applications, actions_, [this] { closePage(); }); });
    };
    actions_.openPackage = [this](const Package &package) {
        if (state_.packages.asked != package.name || !state_.packages.change) {
            actions_.askPackage(package);
        }
        openPage([this, name = package.name] { return packageSections(name, false); });
    };
    actions_.openAddresses = [this](const std::string &settings) {
        openPage(
            [this, settings, wanted = std::make_shared<std::optional<IPSettings>>()]()
                -> std::optional<std::vector<MenuSection>> {
                const IPSettings *now = state_.network.addresses(settings);
                // One that is out of reach for a moment keeps its page, and what is written there.
                return now ? std::optional(addressesPage(
                                 *now, wanted, actions_.status, [this] { update(); }, [this] { closePage(); }
                             ))
                           : std::nullopt;
            }
        );
    };
    actions_.openWired = [this](const std::string &name) {
        openPage([this, name]() -> std::vector<MenuSection> {
            const auto link = std::ranges::find(state_.network.wired, name, &WiredLink::name);
            if (link == state_.network.wired.end()) {
                return {};
            }
            return wiredPage(*link, actions_, [this] { closePage(); });
        });
    };
    actions_.openClock = [this] {
        openPage([this] { return clockPage(state_, actions_, [this] { closePage(); }); });
    };
    actions_.openFocus = [this] {
        openPage([this] { return focusPage(state_, actions_, [this] { closePage(); }); });
    };
    actions_.openInputs = [this] {
        openPage([this] { return inputsPage(state_, actions_, [this] { closePage(); }); });
    };
    actions_.openProgram = [this](const std::string &name) {
        openPage([this, name] { return programPage(state_, name, actions_, [this] { closePage(); }); });
    };
    actions_.openPlugin = [this](const std::string &id) {
        openPage([this, id] { return pluginSections(id, false); });
    };
    actions_.openTunnel = [this](const std::string &path) {
        openPage([this, path] { return tunnelSections(path, false); });
    };
}

void SettingsController::viewDidLoad() {
    ViewController::viewDidLoad();
    ground_ = ContentSheet::create();
    view()->addSubview(ground_);
    const auto button = [](const char *image, const char *name, std::function<void()> act) {
        const auto item = std::make_shared<BarButtonItem>(name, std::move(act));
        item->setImage(
            Image::systemNamed(
                image, ImageSymbolConfiguration::withPointSize(barSymbolSize, ImageSymbolWeight::Medium)
            )
        );
        return item;
    };
    backButton_ = button("chevron.backward", tr("Back"), [this] { goBack(); });
    forwardButton_ = button("chevron.forward", tr("Forward"), [this] { goForward(); });
    bar_.emplace(
        *this,
        window_.lock(),
        ContentBar::Groups{std::make_shared<BarButtonItemGroup>(std::vector{backButton_, forwardButton_})}
    );
    open(Pane::General);
}

void SettingsController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    // The buttons of the bar have their views by now, for the line between them.
    view()->setNeedsLayout();
}

void SettingsController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    bar_->update();
    divide(*backButton_);
    ground_->place(*view());
    if (shown_) {
        shown_->view()->setFrame(ground_->bounds());
    }
}

void SettingsController::change(const std::function<void(SettingsState &state)> &edit) {
    edit(state_);
    update();
    if (awaited_ && isThere(*awaited_, state_)) {
        open(*awaited_);
    }
}

void SettingsController::open(Pane pane, const std::string &row) {
    if (pane == Pane::Storage) {
        actions_.openStorage();
        return;
    }
    if (!isThere(pane, state_)) {
        awaited_ = pane;
        return;
    }
    awaited_.reset();
    // The first one is in the view, which needs it by then.
    view();
    if (openPane() != pane || pages_[at_].controller != shown_ || !isFirst()) {
        const auto parts = makeParts(pane);
        updateParts(pane, *parts);
        const auto controller = makeForm();
        controller->setTitle(lookOf(pane).title);
        controller->setTop(parts->top);
        add({pane, parts, controller, [this, pane, parts]() -> std::optional<std::vector<MenuSection>> {
                 return paneSections(pane, state_, actions_, parts->views());
             }});
    }
    if (const auto window = window_.lock(); window && window->isCollapsed()) {
        window->showColumn(Column::Secondary);
    }
    if (!row.empty()) {
        view()->layoutIfNeeded();
        page()->view()->layoutIfNeeded();
        page()->reveal(row);
    }
}

bool SettingsController::isFirst() const {
    return at_ == 0 || pages_[at_ - 1].parts != pages_[at_].parts;
}

void SettingsController::openPage(Sections sections) {
    const auto first = sections();
    if (pages_.empty() || !first || first->empty()) {
        return;
    }
    add({pages_[at_].pane, pages_[at_].parts, makeForm(), std::move(sections)});
}

void SettingsController::add(Page page) {
    if (!pages_.empty()) {
        pages_.resize(at_ + 1);
    }
    pages_.push_back(std::move(page));
    go(pages_.size() - 1);
}

void SettingsController::closePage() {
    if (at_ == 0) {
        return;
    }
    const size_t gone = at_;
    go(gone - 1);
    // What could be gone to from there is over too.
    pages_.resize(std::min(pages_.size(), gone));
    updateButtons();
}

void SettingsController::goBack() {
    if (at_ > 0) {
        go(at_ - 1);
    }
}

void SettingsController::goForward() {
    if (at_ + 1 < pages_.size()) {
        go(at_ + 1);
    }
}

void SettingsController::go(size_t place) {
    const auto before = shown_ ? std::optional(shownPane_) : std::nullopt;
    at_ = place;
    const Page &page = pages_[at_];
    const Pane pane = page.pane;
    if (shown_) {
        shown_->willMoveToParent(nullptr);
        shown_->view()->removeFromSuperview();
        shown_->removeFromParent();
    }
    shown_ = page.controller;
    shownPane_ = pane;
    addChild(shown_);
    shown_->view()->setFrame(ground_->bounds());
    ground_->addSubview(shown_->view());
    shown_->didMoveToParent(std::static_pointer_cast<ViewController>(shared_from_this()));
    view()->setNeedsLayout();
    update();
    if (before == pane) {
        return;
    }
    if (before == Pane::Bluetooth) {
        actions_.status.search(false);
    }
    if (before == Pane::Applications) {
        actions_.findPackages("");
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

void SettingsController::updateButtons() {
    backButton_->setEnabled(at_ > 0);
    forwardButton_->setEnabled(at_ + 1 < pages_.size());
    // One with a header has its name there.
    bar_->setTitle(isFirst() && pages_[at_].parts->header ? "" : shown_->title());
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
        return forgettingPage(*network, actions_.status, [this] { closePage(); });
    }
    return networkPage(
        *network,
        actions_.status,
        [this] { closePage(); },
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
        return removingPage(*tunnel, actions_, [this] { closePage(); });
    }
    return tunnelPage(
        *tunnel,
        actions_,
        [this] { closePage(); },
        [this, path] { openPage([this, path] { return tunnelSections(path, true); }); }
    );
}

std::vector<MenuSection> SettingsController::pluginSections(const std::string &id, bool isRemoving) {
    const auto plugin = std::ranges::find(state_.plugins, id, &PluginManifest::id);
    if (isRemoving && plugin != state_.plugins.end()) {
        return removingPage(*plugin, actions_, [this] { closePage(); });
    }
    return pluginPage(
        state_,
        id,
        actions_,
        [this] { closePage(); },
        [this, id] { openPage([this, id] { return pluginSections(id, true); }); }
    );
}

void SettingsController::offerPlugin(PluginOffer offer) {
    const bool isThere = offer.manifest.has_value();
    change([&](SettingsState &state) { state.pluginOffer = std::move(offer); });
    if (isThere) {
        open(Pane::Plugins);
        openPage([this] { return pluginOfferPage(state_, actions_, [this] { closePage(); }); });
    }
}

std::vector<MenuSection> SettingsController::packageSections(const std::string &name, bool isRemoving) {
    if (isRemoving) {
        return removingPage(state_.packages, name, actions_, [this] { closePage(); });
    }
    return packagePage(
        state_.packages,
        name,
        actions_,
        [this] { closePage(); },
        [this, name] { openPage([this, name] { return packageSections(name, true); }); }
    );
}

std::vector<MenuSection> SettingsController::deviceSections(const std::string &path) {
    const auto device = std::ranges::find(state_.bluetooth.devices, path, &BluetoothDevice::path);
    if (!state_.bluetooth.isOn || device == state_.bluetooth.devices.end()) {
        return {};
    }
    return devicePage(*device, actions_.status, [this] { closePage(); });
}

std::shared_ptr<SettingsController::Parts> SettingsController::makeParts(Pane pane) {
    const auto made = std::make_shared<Parts>();
    Parts &parts = *made;
    if (const char *text = paneText(pane)) {
        parts.header = PaneHeader::create(lookOf(pane), text);
    }
    if (pane == Pane::About) {
        parts.computer = ComputerHeader::create();
    } else if (pane == Pane::Bar) {
        parts.controls = ControlsCard::create([this] { actions_.say("edit-controls"); });
    } else if (pane == Pane::Dock) {
        const auto change = [this](const auto &edit) {
            actions_.changeShell([&](ShellSettings &shell) { edit(shell.dock); });
        };
        constexpr double least = DockSettings::leastSize;
        constexpr double most = DockSettings::mostSize;
        parts.sliders = SliderPair::create(
            {.title = tr("Size"),
             .names = {{tr("Small"), 0}, {tr("Large"), 1}},
             .marks = {0, 1},
             .changed =
                 [change](double value) {
                     change([&](DockSettings &dock) {
                         dock.size = static_cast<int>(std::lround(std::lerp(least, most, value)));
                     });
                 }},
            {.title = tr("Magnification"),
             .names = {{tr("Off"), 0}, {tr("Small"), 0.12}, {tr("Large"), 1}},
             .marks = {0.12, 1},
             .changed =
                 [change](double value) { change([&](DockSettings &dock) { magnify(dock, value); }); }},
            true
        );
    } else if (pane == Pane::Keyboard) {
        const auto set = [this](int Keyboard::*field, std::span<const int> values) {
            return [this, field, values](double part) {
                const int value = valueAt(values, part);
                if (state_.keyboard && (*state_.keyboard).*field != value) {
                    actions_.changeKeyboard([&](Keyboard &edited) { edited.*field = value; });
                }
            };
        };
        parts.sliders = SliderPair::create(
            {.title = tr("Key repeat rate"),
             .names = {{tr("Off"), 0}, {tr("Slow"), 1.0 / (keyRates.size() - 1)}, {tr("Fast"), 1}},
             .marks = evenly(keyRates.size()),
             .stopsAtMarks = true,
             .changed = set(&Keyboard::rate, keyRates)},
            {.title = tr("Delay until repeat"),
             .names = {{tr("Long"), 0}, {tr("Short"), 1}},
             .marks = evenly(keyDelays.size()),
             .stopsAtMarks = true,
             .changed = set(&Keyboard::delay, keyDelays)}
        );
    }
    if (pane == Pane::Sound) {
        parts.slider = SliderRow::volume([this](double volume) {
            if (state_.audio.output) {
                actions_.status.setVolume(state_.audio.output->nodes, volume);
            }
        });
        parts.slider->setForForm(evenly(7));
        parts.input = SliderRow::microphone([this](double volume) {
            if (state_.audio.input) {
                actions_.status.setVolume(state_.audio.input->nodes, volume);
            }
        });
        parts.input->setForForm({});
        parts.list = PickList::create(PickList::Row{tr("Name"), tr("Type")}, [&parts](size_t index) {
            parts.outputs.at(index)();
        });
    } else if (pane == Pane::Display) {
        parts.slider = SliderRow::brightness(actions_.status.setBrightness);
        parts.slider->setForForm({});
        parts.top = ScreenTop::create();
        parts.list = PickList::create(std::nullopt, [this, &parts](size_t index) {
            actions_.setScale(parts.scales.at(index));
        });
    } else if (pane == Pane::Applications) {
        parts.search = std::make_shared<SearchTextField>();
        parts.search->setPlaceholder(tr("Search Installed and New Applications"));
        parts.search->addAction(
            [this, &parts](const auto &) { actions_.findPackages(parts.search->text()); },
            ControlEvent::EditingChanged
        );
    } else if (pane == Pane::Updates) {
        parts.progress = std::make_shared<ProgressBar>();
    } else if (pane == Pane::Appearance) {
        parts.choices =
            ChoiceGrid::create({.least = smallLook, .gap = 8, .isTight = true}, [this](size_t index) {
                const bool isAutomatic = index == 2;
                actions_.changeShell([&](ShellSettings &now) { now.isAutomatic = isAutomatic; });
                // The shell sees to the other.
                if (!isAutomatic) {
                    actions_.changeAppearance([index](Appearance &now) { now.isDark = index == 1; });
                }
            });
        const auto light = ChoiceView::create(tr("Light"), smallLookRadius, true);
        light->setWindow(UserInterfaceStyle::Light);
        const auto dark = ChoiceView::create(tr("Dark"), smallLookRadius, true);
        dark->setWindow(UserInterfaceStyle::Dark);
        const auto both = ChoiceView::create(tr("Auto"), smallLookRadius, true);
        both->setBothWindows();
        parts.choices->setChoices({light, dark, both});
        parts.choicesRow = TallRow::create(tr("Appearance"), parts.choices);
        parts.accents =
            ChoiceGrid::create({.least = accentDot, .gap = 4, .isTight = true}, [this](size_t index) {
                actions_.changeAppearance([index](Appearance &now) {
                    now.accent = allAccents()[index].name;
                });
            });
        std::vector<std::shared_ptr<ChoiceView>> dots;
        for (const Accent &each : allAccents()) {
            const auto dot = ChoiceView::create(each.title, accentDot.width / 2 - 4, true);
            dot->setNamesOnlyChosen();
            dot->setColor(each.color);
            dots.push_back(dot);
        }
        parts.accents->setChoices(dots);
        parts.accentsRow = TallRow::create(tr("Color"), parts.accents);
    } else if (pane == Pane::Wallpaper) {
        parts.top = WallpaperTop::create([this] {
            g_autofree char *uri = g_filename_to_uri(wallpaperFolder().c_str(), nullptr, nullptr);
            if (uri) {
                actions_.status.openUri(uri);
            }
        });
        const auto grid = [this](const std::vector<std::filesystem::path> &files) {
            return ChoiceGrid::create(
                {.least = pictureCard, .gap = 2.5, .grows = true, .margin = 6.5},
                [this, &files](size_t index) {
                    actions_.changeAppearance([&](Appearance &now) { now.wallpaper = files.at(index); });
                }
            );
        };
        parts.choices = grid(parts.files);
        parts.moving = grid(parts.movingFiles);
    }
    return made;
}

void SettingsController::updateParts(Pane pane, Parts &parts) {
    if (parts.top) {
        parts.top->update(state_);
    }
    if (parts.computer) {
        parts.computer->update(state_);
    }
    if (parts.slider) {
        parts.slider->setValue(
            pane == Pane::Sound ? heardVolume(state_.audio.output) : state_.brightness.value_or(0)
        );
    }
    if (parts.progress) {
        parts.progress->setProgress(state_.updates.progress);
    }
    if (pane == Pane::Appearance) {
        const auto *wallpaper = state_.wallpaper();
        for (const auto &choice : parts.choices->choices()) {
            choice->setPicture(wallpaper ? wallpaper->small : nullptr);
        }
        parts.choices->setChosen(
            state_.shell.isAutomatic   ? std::optional<size_t>(2)
            : state_.appearance.isDark ? std::optional<size_t>(*state_.appearance.isDark)
                                       : std::nullopt
        );
        const auto chosen = std::ranges::find(allAccents(), state_.appearance.accent, &Accent::name);
        parts.accents->setChosen(static_cast<size_t>(chosen - allAccents().begin()));
    } else if (pane == Pane::Display && state_.screen) {
        const Screen &screen = *state_.screen;
        // The one that it had stays, to go back to.
        if (std::ranges::find(parts.scales, screen.scale) == parts.scales.end()) {
            parts.scales = screenScales(screen);
            // The one with most room first.
            std::ranges::sort(parts.scales);
        }
        const double usual = *std::ranges::min_element(parts.scales, {}, [&](double each) {
            return std::abs(each - usualScale(screen));
        });
        std::vector<PickList::Row> sizes;
        for (const double each : parts.scales) {
            sizes.push_back({screenSizeText(screen, each) + (each == usual ? tr(" (Default)") : "")});
        }
        const auto size = std::ranges::find(parts.scales, screen.scale);
        parts.list->setRows(std::move(sizes), static_cast<size_t>(size - parts.scales.begin()));
    } else if (pane == Pane::Keyboard && state_.keyboard) {
        parts.sliders->setValues(
            partOf(keyRates, state_.keyboard->rate), partOf(keyDelays, state_.keyboard->delay)
        );
    } else if (pane == Pane::Dock) {
        const DockSettings &dock = state_.shell.dock;
        constexpr double least = DockSettings::leastSize;
        parts.sliders->setValues((dock.size - least) / (DockSettings::mostSize - least), magnifiedPart(dock));
    } else if (pane == Pane::Sound) {
        std::vector<PickList::Row> rows;
        std::optional<size_t> chosen;
        parts.outputs.clear();
        for (const AudioOutput &each : state_.audio.outputs) {
            if (each.isDefault) {
                chosen = rows.size();
            }
            rows.push_back({each.name, each.address.empty() ? tr("Built-in") : "Bluetooth"});
            parts.outputs.push_back([this, node = each.node] { actions_.status.setOutput(node); });
        }
        for (const BluetoothDevice &each : state_.bluetooth.devices) {
            // One that is connected is an output.
            if (state_.bluetooth.isOn && isHeard(each) && !each.isConnected) {
                rows.push_back({each.name, each.isConnecting ? tr("Connecting…") : "Bluetooth"});
                parts.outputs.push_back([this, path = each.path] {
                    actions_.status.setConnected(path, true);
                });
            }
        }
        parts.list->setRows(std::move(rows), chosen);
        parts.input->setValue(heardVolume(state_.audio.input));
        const auto &applications = state_.audio.applications;
        std::erase_if(parts.applications, [&](const auto &each) {
            return std::ranges::find(applications, each.first, &AudioStream::name) == applications.end();
        });
        for (const AudioStream &each : applications) {
            auto &slider = parts.applications[each.name];
            if (!slider) {
                slider = SliderRow::volume(each.name.c_str(), [this, name = each.name](double volume) {
                    const auto &now = state_.audio.applications;
                    const auto stream = std::ranges::find(now, name, &AudioStream::name);
                    if (stream != now.end()) {
                        actions_.status.setVolume(stream->nodes, volume);
                    }
                });
                slider->setForForm({});
            }
            slider->setValue(heardVolume(each));
        }
    } else if (pane == Pane::Wallpaper) {
        const auto fill = [this](bool moves, auto &files, ChoiceGrid &grid) {
            std::vector<std::filesystem::path> now;
            std::vector<std::shared_ptr<ChoiceView>> pictures;
            for (const Wallpaper &each : state_.wallpapers) {
                if (each.video.empty() != moves) {
                    now.push_back(each.file);
                    pictures.push_back(ChoiceView::create(each.name, pictureRadius, true));
                    pictures.back()->setQuiet();
                    pictures.back()->setPicture(each.small);
                }
            }
            if (now != files) {
                files = std::move(now);
                grid.setChoices(pictures);
            }
            const auto chosen = std::ranges::find(files, state_.appearance.wallpaper);
            grid.setChosen(static_cast<size_t>(chosen - files.begin()));
        };
        fill(false, parts.files, *parts.choices);
        fill(true, parts.movingFiles, *parts.moving);
    }
}

void SettingsController::updateList() {
    std::vector<PaneList::Row> rows;
    const std::string text(list_->field()->text());
    const auto open = openPane();
    const auto chosen = open ? std::optional(lookOf(*open).parent.value_or(*open)) : std::nullopt;
    if (!text.empty()) {
        for (const SettingsHit &hit : findSettings(text, state_, actions_)) {
            // Each is under its pane, which may not have what is looked for in its name.
            if (rows.empty() || rows.back().pane != hit.pane) {
                rows.push_back(
                    {.title = lookOf(hit.pane).title, .pane = hit.pane, .isSelected = open == hit.pane}
                );
            }
            if (!hit.row.empty()) {
                rows.push_back({.title = hit.title, .pane = hit.pane, .id = hit.row, .isHit = true});
            }
        }
        list_->setRows(std::move(rows));
        return;
    }
    if (const size_t count = state_.updates.found.size(); count && !state_.updates.isInstalling) {
        rows.push_back({.title = tr("Software Update Available"), .pane = Pane::Updates, .count = count});
    }
    int group = 0;
    for (const PaneLook &look : allPanes()) {
        if (look.parent || !isThere(look.pane, state_)) {
            continue;
        }
        const bool isNew =
            std::exchange(group, look.group) != look.group || (rows.size() == 1 && rows[0].count);
        rows.push_back(
            {.title = look.title, .pane = look.pane, .startsGroup = isNew, .isSelected = look.pane == chosen}
        );
    }
    list_->setRows(std::move(rows));
}

void SettingsController::update() {
    if (!list_) {
        return;
    }
    updateList();
    if (pages_.empty()) {
        return;
    }
    // The others are brought up to date when they are gone to.
    const Page page = pages_[at_];
    updateParts(page.pane, *page.parts);
    auto sections = page.sections();
    if (sections && sections->empty()) {
        closePage();
        return;
    }
    if (sections) {
        show(*page.controller, std::move(*sections));
    }
    updateButtons();
}

} // namespace dewmorph
