//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Welcome/WelcomeAssistant.h"
#include "Appearance/Accent.h"
#include "Morphglass/Controllers/WelcomeController/WelcomeController.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Settings/SettingsViews.h"
#include "Wallpaper/WallpaperView.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <glib.h>
#include <ranges>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Rect;
using lightmorph::Size;
using Step = WelcomeAssistant::Step;

// Of what there is to choose, in the middle of the screen.
constexpr double columnWidth = 920;
constexpr double inset = 40;
constexpr double symbolSize = 44;
constexpr double titleSize = 34;
constexpr double textSize = 15;
// From the top of the symbol to what is under the text.
constexpr double headHeight = 172;
constexpr double noteHeight = 20;
constexpr double buttonHeight = 40;
constexpr double buttonWidth = 200;
constexpr double laterHeight = 32;
constexpr double backSide = 40;
// From the bottom of the screen to the top of what is at its foot.
constexpr double footHeight = 150;
constexpr double lookRadius = 12;
constexpr double accentSide = 38;
// How far a page comes from, and goes to.
constexpr double travel = 120;
constexpr double turning = 0.45;
constexpr double appearing = 0.45;
constexpr double leaving = 0.6;
// How much larger it gets while the desktop comes from under it.
constexpr double growth = 1.06;

constexpr size_t applicationColumns = 3;
constexpr double applicationHeight = 60;
constexpr double applicationGap = 10;
constexpr double iconSide = 38;

struct Look {
    const char *symbol;
    const char *title;
    const char *text;
};

Look lookOf(Step step) {
    switch (step) {
        case Step::Appearance:
            return {"circle.righthalf.filled", "Choose Your Look", "Light, dark, or with the time of day."};
        case Step::Wallpaper:
            return {
                "photo.fill",
                "Choose Your Wallpaper",
                "Your own ones can go in the folder Wallpapers, in Pictures."
            };
        case Step::Size:
            return {"textformat", "How Large Should Everything Be?", "Larger text, or more space."};
        case Step::Applications:
            return {
                "square.grid.2x2.fill",
                "Get Your Applications",
                "Choose those that you want. They are installed while you use the computer."
            };
        case Step::Shortcuts:
            break;
    }
    return {
        "keyboard.fill", "You’re All Set", "These are the keys to begin with. The rest is in the settings."
    };
}

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, const Color &color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    return label;
}

std::shared_ptr<Button> makeButton(const std::string &title, bool isMain, std::function<void()> action) {
    const auto button = std::make_shared<Button>();
    ButtonConfiguration configuration;
    configuration.style = isMain ? ButtonConfiguration::Style::Filled : ButtonConfiguration::Style::Plain;
    configuration.cornerRadius = ButtonConfiguration::capsule;
    configuration.titleFont = Font::systemFont(textSize, FontWeight::Medium);
    configuration.contentInsets = {0, 20, 0, 20};
    configuration.title = title;
    button->setConfiguration(configuration);
    button->addAction([action = std::move(action)](const auto &) { action(); }, ControlEvent::TouchUpInside);
    return button;
}

void setButtonTitle(Button &button, const std::string &title) {
    auto configuration = *button.configuration();
    configuration.title = title;
    button.setConfiguration(configuration);
}

// Places what is in it as it is told.
class Arranged final : public View {
    public:
    std::function<void(Size size)> arrange;

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        // Not before it has a size.
        if (arrange && bounds().size.width > 0 && bounds().size.height > 0) {
            arrange(bounds().size);
        }
    }
};

// An application, with a mark once it is chosen.
class ApplicationCell final : public morphglass::Control {
    public:
    static std::shared_ptr<ApplicationCell> create(const Package &package) {
        const auto cell = std::make_shared<ApplicationCell>(package.name);
        cell->fill(package);
        return cell;
    }

    explicit ApplicationCell(std::string package) : package_(std::move(package)) {}

    const std::string &package() const {
        return package_;
    }

    private:
    void fill(const Package &package) {
        const std::string &name = package.application.name;
        setBackgroundColor(Color::tertiarySystemFill());
        layer()->setCornerRadius(lookRadius);
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        if (package.application.icon) {
            icon_ = std::make_shared<ImageView>(package.application.icon);
            std::static_pointer_cast<ImageView>(icon_)->setContentGravity(
                lightmorph::ContentGravity::ResizeAspect
            );
        } else {
            // Its first letter, as for a person without a picture.
            const auto letter = makeLabel(iconSide / 2, FontWeight::Semibold, Color::white());
            letter->setText(name.substr(0, 1));
            letter->setTextAlignment(TextAlignment::Center);
            letter->setBackgroundColor(Color::systemGray());
            letter->setClipsToBounds(true);
            letter->layer()->setCornerRadius(iconSide / 4);
            icon_ = letter;
        }
        name_ = makeLabel(14, FontWeight::Medium, Color::label());
        name_->setText(name);
        kind_ = makeLabel(12, FontWeight::Regular, Color::secondaryLabel());
        kind_->setText(package.isInstalled ? "Installed" : package.summary);
        mark_ = std::make_shared<ImageView>(
            Image::systemNamed("checkmark.circle.fill", ImageSymbolConfiguration::withPointSize(18))
        );
        mark_->setContentGravity(lightmorph::ContentGravity::Center);
        for (const std::shared_ptr<View> &each :
             std::initializer_list<std::shared_ptr<View>>{icon_, name_, kind_, mark_}) {
            each->setUserInteractionEnabled(false);
            addSubview(each);
        }
        setIsAccessibilityElement(true);
        setAccessibilityLabel(name + ", " + kind_->text());
        setAccessibilityTraits(AccessibilityTraits::Button);
        setEnabled(!package.isInstalled);
        setAlpha(package.isInstalled ? 0.5 : 1);
        stateDidChange();
    }

    protected:
    void stateDidChange() override {
        morphglass::Control::stateDidChange();
        if (mark_) {
            mark_->setTintColor(accentColor());
            mark_->setAlpha(isSelected() ? 1 : 0);
            setBackgroundColor(isHighlighted() ? Color::secondarySystemFill() : Color::tertiarySystemFill());
            setAccessibilityValue(isSelected() ? std::optional<std::string>("Selected") : std::nullopt);
        }
    }

    void layoutSubviews() override {
        morphglass::Control::layoutSubviews();
        const auto size = bounds().size;
        const double side = (size.height - iconSide) / 2;
        icon_->setFrame({side, side, iconSide, iconSide});
        const double left = side + iconSide + 10;
        const double right = 34;
        const double name = name_->sizeThatFits(size).height;
        const double kind = kind_->sizeThatFits(size).height;
        const double first = (size.height - name - kind) / 2;
        name_->setFrame({left, first, size.width - left - right, name});
        kind_->setFrame({left, first + name, size.width - left - right, kind});
        mark_->setFrame({size.width - right, 0, right - 6, size.height});
    }

    private:
    const std::string package_;
    std::shared_ptr<View> icon_;
    std::shared_ptr<Label> name_;
    std::shared_ptr<Label> kind_;
    std::shared_ptr<ImageView> mark_;
};

// The keys of a shortcut, each as in a keyboard.
std::shared_ptr<View> makeKeys(const std::string &keys) {
    constexpr double height = 28;
    constexpr double gap = 5;
    const auto view = std::make_shared<View>();
    double left = 0;
    g_auto(GStrv) names = g_strsplit(keys.c_str(), " + ", -1);
    for (char **name = names; *name; ++name) {
        const auto key = makeLabel(12, FontWeight::Medium, Color::label());
        key->setText(*name);
        key->setTextAlignment(TextAlignment::Center);
        key->setBackgroundColor(Color::secondarySystemFill());
        key->setClipsToBounds(true);
        key->layer()->setCornerRadius(7);
        const double width = std::max(height, std::ceil(key->sizeThatFits({200, height}).width) + 16);
        key->setFrame({left, 0, width, height});
        view->addSubview(key);
        left += width + gap;
    }
    view->setBounds({0, 0, std::max(0.0, left - gap), height});
    return view;
}

} // namespace

const std::vector<Suggestion> &suggestedApplications() {
    // One column after another, by what they are for.
    static const std::vector<Suggestion> all{
        {"firefox", "Firefox", "Browser"},
        {"chromium", "Chromium", "Browser"},
        {"brave-bin", "Brave", "Browser", "com.brave.Browser"},
        {"zen-browser-bin", "Zen", "Browser", "app.zen_browser.zen"},
        {"discord", "Discord", "Chat"},
        {"telegram-desktop", "Telegram", "Chat"},
        {"signal-desktop", "Signal", "Chat"},
        {"spotify-launcher", "Spotify", "Music", "com.spotify.Client"},
        {"vlc", "VLC", "Video"},
        {"gimp", "GIMP", "Pictures"},
        {"obs-studio", "OBS Studio", "Recording"},
        {"libreoffice-fresh", "LibreOffice", "Office"},
        {"obsidian", "Obsidian", "Notes"},
        {"zed", "Zed", "Code"},
        {"steam", "Steam", "Games"}
    };
    return all;
}

std::shared_ptr<WelcomeAssistant> WelcomeAssistant::create(WelcomeActions actions) {
    return std::shared_ptr<WelcomeAssistant>(new WelcomeAssistant(std::move(actions)));
}

WelcomeAssistant::WelcomeAssistant(WelcomeActions actions) : actions_(std::move(actions)) {}

void WelcomeAssistant::viewDidLoad() {
    ViewController::viewDidLoad();
    view()->setBackgroundColor(Color::black());
    background_ = WallpaperView::create(state_.picture, {});
    view()->addSubview(background_);
    veil_ = std::make_shared<VisualEffectView>(BlurEffect::effectWithStyle(BlurEffectStyle::SystemMaterial));
    veil_->setHidden(true);
    view()->addSubview(veil_);
    front_ = std::make_shared<View>();
    front_->setHidden(true);
    view()->addSubview(front_);
    back_ = makeButton("", false, [this] { goBack(); });
    auto back = *back_->configuration();
    back.style = ButtonConfiguration::Style::Gray;
    back.contentInsets = {};
    back.image = Image::systemNamed(
        "chevron.backward", ImageSymbolConfiguration::withPointSize(16, ImageSymbolWeight::Semibold)
    );
    back_->setConfiguration(back);
    back_->setAccessibilityLabel("Back");
    later_ = makeButton("Set Up Later", false, [this] { leaveForLater(); });
    next_ = makeButton("Continue", true, [this] { goOn(); });
    for (const auto &button : {back_, later_, next_}) {
        front_->addSubview(button);
    }
    greeting_ = WelcomeController::create(
        {{"hello", "Get Started"},
         {"hola", "Comenzar"},
         {"bonjour", "Commencer"},
         {"ciao", "Inizia"},
         {"olá", "Começar"},
         {"hallo", "Los geht’s"}},
        [this] {
            greeting_->willMoveToParent(nullptr);
            greeting_->view()->removeFromSuperview();
            greeting_->removeFromParent();
            greeting_.reset();
            becomeFirstResponder();
            show(steps().front(), true);
        }
    );
    // The same picture that is behind it, for it to fade into that.
    greeting_->setBackgroundView(WallpaperView::create(state_.picture, {}));
    addChild(greeting_);
    view()->addSubview(greeting_->view());
    greeting_->didMoveToParent(std::static_pointer_cast<ViewController>(shared_from_this()));
}

void WelcomeAssistant::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    if (greeting_) {
        greeting_->becomeFirstResponder();
    }
}

void WelcomeAssistant::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const Size size = view()->bounds().size;
    background_->setFrame(view()->bounds());
    if (greeting_) {
        greeting_->view()->setFrame(view()->bounds());
    }
    veil_->setFrame(view()->bounds());
    front_->setBounds({0, 0, size.width, size.height});
    front_->setCenter({size.width / 2, size.height / 2});
    if (page_) {
        page_->setBounds({0, 0, size.width, size.height - footHeight});
        page_->setCenter({size.width / 2, (size.height - footHeight) / 2});
    }
    back_->setFrame({24, 24, backSide, backSide});
    const double middle = (size.width - buttonWidth) / 2;
    const double line = size.height - footHeight + 24;
    next_->setFrame({middle, line, buttonWidth, buttonHeight});
    later_->setFrame({middle, line + buttonHeight + 12, buttonWidth, laterHeight});
}

void WelcomeAssistant::change(const std::function<void(WelcomeState &)> &edit) {
    edit(state_);
    if (isViewLoaded()) {
        update();
    }
}

std::vector<Step> WelcomeAssistant::steps() const {
    std::vector<Step> all;
    if (state_.appearance.isDark) {
        all.push_back(Step::Appearance);
    }
    if (state_.wallpapers.size() > 1) {
        all.push_back(Step::Wallpaper);
    }
    if (state_.screen) {
        all.push_back(Step::Size);
    }
    if (std::ranges::any_of(state_.suggested, [](const Package &each) { return !each.isInstalled; })) {
        all.push_back(Step::Applications);
    }
    all.push_back(Step::Shortcuts);
    return all;
}

void WelcomeAssistant::goOn() {
    if (!step_ || isLeaving_) {
        return;
    }
    // Those that there are now: some may have come meanwhile.
    for (const Step each : steps()) {
        if (each > *step_) {
            show(each, true);
            return;
        }
    }
    finish(true);
}

void WelcomeAssistant::goBack() {
    if (!step_ || isLeaving_) {
        return;
    }
    const auto all = steps();
    for (const Step each : all | std::views::reverse) {
        if (each < *step_) {
            show(each, false);
            return;
        }
    }
}

void WelcomeAssistant::leaveForLater() {
    finish(false);
}

void WelcomeAssistant::finish(bool installs) {
    if (std::exchange(isLeaving_, true)) {
        return;
    }
    const std::weak_ptr<View> weak = view();
    View::animate(
        leaving,
        [&] {
            view()->setAlpha(0);
            front_->setTransform(lightmorph::Transform3D::scale(growth, growth));
        },
        [this, weak, installs](bool) {
            if (weak.lock()) {
                actions_.finish(
                    installs ? std::vector<std::string>(chosen_.begin(), chosen_.end())
                             : std::vector<std::string>()
                );
            }
        }
    );
}

bool WelcomeAssistant::handleKeyEvent(const KeyEvent &event) {
    if (event.pressed && step_) {
        if (event.key == Key::Return) {
            goOn();
            return true;
        }
        if (event.key == Key::Escape) {
            goBack();
            return true;
        }
    }
    return ViewController::handleKeyEvent(event);
}

void WelcomeAssistant::show(Step step, bool isForward) {
    const bool isFirst = !step_;
    step_ = step;
    choices_.reset();
    accents_.reset();
    applications_.reset();
    note_.reset();
    shownWallpapers_.clear();
    scales_.clear();
    const auto before = std::exchange(page_, makePage(step));
    front_->insertSubview(page_, 0);
    const auto all = steps();
    back_->setHidden(step == all.front());
    later_->setHidden(step != all.front());
    setButtonTitle(*next_, step == all.back() ? "Start Using Dewmorph" : "Continue");
    update();
    view()->setNeedsLayout();
    view()->layoutIfNeeded();
    if (isFirst) {
        veil_->setHidden(false);
        veil_->setEffect(nullptr);
        front_->setHidden(false);
        front_->setTransform(lightmorph::Transform3D::scale(0.96, 0.96));
        front_->setAlpha(0);
        View::animate(appearing, [&] {
            veil_->setEffect(BlurEffect::effectWithStyle(BlurEffectStyle::SystemMaterial));
            front_->setTransform({});
            front_->setAlpha(1);
        });
        return;
    }
    const double way = isForward ? travel : -travel;
    page_->setTransform(lightmorph::Transform3D::translation(way, 0, 0));
    page_->setAlpha(0);
    before->setUserInteractionEnabled(false);
    View::animate(
        turning,
        [&] {
            before->setTransform(lightmorph::Transform3D::translation(-way, 0, 0));
            before->setAlpha(0);
            page_->setTransform({});
            page_->setAlpha(1);
        },
        [before](bool) { before->removeFromSuperview(); }
    );
}

std::shared_ptr<View> WelcomeAssistant::makePage(Step step) {
    const Look look = lookOf(step);
    const auto page = std::make_shared<Arranged>();
    const auto symbol = std::make_shared<ImageView>(
        Image::systemNamed(look.symbol, ImageSymbolConfiguration::withPointSize(symbolSize))
    );
    symbol->setContentGravity(lightmorph::ContentGravity::Center);
    symbol->setTintColor(accentColor());
    symbol_ = symbol;
    const auto title = makeLabel(titleSize, FontWeight::Bold, Color::label());
    title->setText(look.title);
    title->setTextAlignment(TextAlignment::Center);
    title->setAccessibilityTraits(AccessibilityTraits::Header);
    const auto text = makeLabel(textSize, FontWeight::Regular, Color::secondaryLabel());
    text->setText(look.text);
    text->setTextAlignment(TextAlignment::Center);
    const auto content = makeContent(step);
    note_ = makeLabel(textSize, FontWeight::Regular, Color::secondaryLabel());
    note_->setTextAlignment(TextAlignment::Center);
    for (const std::shared_ptr<View> &each :
         std::initializer_list<std::shared_ptr<View>>{symbol, title, text, content, note_}) {
        page->addSubview(each);
    }
    page->arrange = [symbol, title, text, content, note = note_](Size size) {
        const double room = std::min(columnWidth, size.width - 2 * inset);
        const double left = (size.width - room) / 2;
        // Lower on a large screen, and never at the cost of what there is to choose.
        const double top = std::max(28.0, size.height * 0.09);
        symbol->setFrame({left, top, room, 50});
        title->setFrame({left, top + 62, room, 42});
        text->setFrame({left, top + 110, room, 20});
        note->setFrame({left, size.height - noteHeight, room, noteHeight});
        const double start = top + headHeight;
        content->setFrame({left, start, room, size.height - start - noteHeight - 12});
    };
    return page;
}

std::shared_ptr<View> WelcomeAssistant::makeContent(Step step) {
    const auto content = std::make_shared<Arranged>();
    // In the middle of the room that it leaves.
    const auto center = [](View &view, Size room) {
        const double height = std::min(room.height, view.sizeThatFits(room).height);
        view.setFrame({0, (room.height - height) / 2, room.width, height});
    };
    if (step == Step::Appearance) {
        choices_ = ChoiceGrid::create({.least = {196, 144}, .gap = 24}, [this](size_t index) {
            const bool isAutomatic = index == 2;
            actions_.setAutomatic(isAutomatic);
            const std::time_t now = std::time(nullptr);
            const bool isDark = isAutomatic ? isNight(std::localtime(&now)->tm_hour) : index == 1;
            actions_.changeAppearance([&](Appearance &wanted) { wanted.isDark = isDark; });
        });
        const auto light = ChoiceView::create("Light", lookRadius, true);
        light->setWindow(UserInterfaceStyle::Light);
        const auto dark = ChoiceView::create("Dark", lookRadius, true);
        dark->setWindow(UserInterfaceStyle::Dark);
        const auto both = ChoiceView::create("Auto", lookRadius, true);
        both->setBothWindows();
        choices_->setChoices({light, dark, both});
        accents_ = ChoiceGrid::create({.least = {accentSide, accentSide}, .gap = 10}, [this](size_t index) {
            actions_.changeAppearance([&](Appearance &wanted) { wanted.accent = allAccents()[index].name; });
        });
        std::vector<std::shared_ptr<ChoiceView>> dots;
        for (const Accent &each : allAccents()) {
            const auto dot = ChoiceView::create(each.title, accentSide / 2 - 5, false);
            dot->setColor(each.color);
            dots.push_back(dot);
        }
        accents_->setChoices(dots);
        accents_->setHidden(state_.appearance.accent.empty());
        content->addSubview(choices_);
        content->addSubview(accents_);
        content->arrange = [choices = choices_, accents = accents_](Size room) {
            const double first = choices->sizeThatFits(room).height;
            const double second = accents->sizeThatFits(room).height;
            const double start = (room.height - first - second - 28) / 2;
            choices->setFrame({0, start, room.width, first});
            accents->setFrame({0, start + first + 28, room.width, second});
        };
    } else if (step == Step::Wallpaper) {
        choices_ = ChoiceGrid::create({.least = {210, 136}, .gap = 10, .grows = true}, [this](size_t index) {
            actions_.changeAppearance([&](Appearance &wanted) {
                wanted.wallpaper = shownWallpapers_.at(index);
            });
        });
        const auto scroll = std::make_shared<ScrollView>();
        scroll->addSubview(choices_);
        content->addSubview(scroll);
        content->arrange = [scroll, choices = choices_, center](Size room) {
            const double height = choices->sizeThatFits(room).height;
            if (height <= room.height) {
                scroll->setFrame({0, (room.height - height) / 2, room.width, height});
            } else {
                scroll->setFrame({0, 0, room.width, room.height});
            }
            choices->setFrame({0, 0, room.width, height});
            scroll->setContentSize({room.width, height});
        };
    } else if (step == Step::Size) {
        choices_ = ChoiceGrid::create({.least = {124, 104}, .gap = 10}, [this](size_t index) {
            actions_.setScale(scales_.at(index));
        });
        content->addSubview(choices_);
        content->arrange = [choices = choices_, center](Size room) { center(*choices, room); };
    } else if (step == Step::Applications) {
        const auto scroll = std::make_shared<ScrollView>();
        applications_ = std::make_shared<View>();
        scroll->addSubview(applications_);
        content->addSubview(scroll);
        content->arrange = [scroll, cells = applications_](Size room) {
            const auto count = cells->subviews().size();
            const size_t rows = (count + applicationColumns - 1) / applicationColumns;
            const double step = applicationHeight + applicationGap;
            const double width =
                (room.width - (applicationColumns - 1) * applicationGap) / applicationColumns;
            for (size_t index = 0; index < count; ++index) {
                // Down each column, for those of a kind to be together.
                cells->subviews()[index]->setFrame(
                    {static_cast<double>(index / rows) * (width + applicationGap),
                     static_cast<double>(index % rows) * step,
                     width,
                     applicationHeight}
                );
            }
            const double height = std::max(0.0, static_cast<double>(rows) * step - applicationGap);
            scroll->setFrame({0, 0, room.width, room.height});
            const double start = std::max(0.0, (room.height - height) / 2);
            cells->setFrame({0, start, room.width, height});
            scroll->setContentSize({room.width, std::max(height, room.height)});
        };
    } else {
        constexpr double rowHeight = 52;
        constexpr double width = 520;
        const auto rows = std::make_shared<View>();
        rows->setBackgroundColor(Color::tertiarySystemFill());
        rows->layer()->setCornerRadius(16);
        double height = 0;
        // Those that are needed first.
        for (const auto &[word, name] :
             {std::pair("search", "Search and Open Anything"),
              std::pair("controls", "Control Center"),
              std::pair("wallpapers", "Change the Wallpaper"),
              std::pair("keys", "See All the Keys")}) {
            const auto keys = state_.shortcuts.find(word);
            if (keys == state_.shortcuts.end() || keys->second.empty()) {
                continue;
            }
            if (height > 0) {
                const auto line = std::make_shared<View>();
                line->setBackgroundColor(Color::separator());
                line->setFrame({16, height, width - 32, 0.5});
                rows->addSubview(line);
            }
            const auto title = makeLabel(textSize, FontWeight::Medium, Color::label());
            title->setText(name);
            title->setFrame({16, height, width / 2, rowHeight});
            rows->addSubview(title);
            const auto caps = makeKeys(keys->second);
            const Size size = caps->bounds().size;
            caps->setFrame(
                {width - 16 - size.width, height + (rowHeight - size.height) / 2, size.width, size.height}
            );
            rows->addSubview(caps);
            height += rowHeight;
        }
        rows->setHidden(height == 0);
        content->addSubview(rows);
        content->arrange = [rows, height](Size room) {
            rows->setFrame({(room.width - width) / 2, (room.height - height) / 2, width, height});
        };
    }
    return content;
}

void WelcomeAssistant::toggle(const std::string &package) {
    if (!chosen_.erase(package)) {
        chosen_.insert(package);
    }
    state_.change.reset();
    updateApplications();
    actions_.measure({chosen_.begin(), chosen_.end()});
}

void WelcomeAssistant::updateApplications() {
    const auto cells = applications_->subviews();
    if (cells.size() != state_.suggested.size()) {
        for (const auto &old : cells) {
            old->removeFromSuperview();
        }
        for (const Package &each : state_.suggested) {
            const auto cell = ApplicationCell::create(each);
            cell->addAction(
                [this, package = each.name](const auto &) { toggle(package); }, ControlEvent::TouchUpInside
            );
            applications_->addSubview(cell);
        }
        page_->setNeedsLayout();
    }
    for (const auto &each : applications_->subviews()) {
        const auto cell = std::static_pointer_cast<ApplicationCell>(each);
        cell->setSelected(chosen_.contains(cell->package()));
    }
    std::string note;
    if (!chosen_.empty()) {
        const size_t count = chosen_.size();
        note = count == 1 ? "1 Application" : std::to_string(count) + " Applications";
        if (state_.change && !state_.change->problem.empty()) {
            note += ", of which something is not there now";
        } else if (state_.change) {
            g_autofree char *size = g_format_size(state_.change->size);
            note += std::string(" · ") + size + " to download";
        }
    }
    note_->setText(note);
}

void WelcomeAssistant::update() {
    background_->setPicture(state_.picture);
    auto next = *next_->configuration();
    next.backgroundColor = accentColor();
    next.foregroundColor = Color::white();
    next_->setConfiguration(next);
    if (!step_) {
        return;
    }
    symbol_->setTintColor(accentColor());
    if (*step_ == Step::Appearance) {
        const auto now = std::ranges::find(state_.wallpapers, state_.appearance.wallpaper, &Wallpaper::file);
        for (const auto &choice : choices_->choices()) {
            choice->setPicture(now == state_.wallpapers.end() ? state_.picture : now->small);
        }
        choices_->setChosen(state_.isAutomatic ? 2 : state_.appearance.isDark.value_or(false) ? 1 : 0);
        const auto chosen = std::ranges::find(allAccents(), state_.appearance.accent, &Accent::name);
        accents_->setChosen(static_cast<size_t>(chosen - allAccents().begin()));
    } else if (*step_ == Step::Wallpaper) {
        std::vector<std::filesystem::path> files;
        std::ranges::transform(state_.wallpapers, std::back_inserter(files), &Wallpaper::file);
        if (files != shownWallpapers_) {
            shownWallpapers_ = files;
            std::vector<std::shared_ptr<ChoiceView>> pictures;
            for (const Wallpaper &each : state_.wallpapers) {
                pictures.push_back(ChoiceView::create(each.name, lookRadius, false));
                pictures.back()->setPicture(each.small);
            }
            choices_->setChoices(pictures);
        }
        const auto chosen = std::ranges::find(files, state_.appearance.wallpaper);
        choices_->setChosen(static_cast<size_t>(chosen - files.begin()));
    } else if (*step_ == Step::Size && state_.screen) {
        const Screen &screen = *state_.screen;
        // The one that it had stays, to go back to.
        if (std::ranges::find(scales_, screen.scale) == scales_.end()) {
            scales_ = screenScales(screen);
            std::vector<std::shared_ptr<ChoiceView>> buttons;
            for (const double each : scales_) {
                buttons.push_back(ChoiceView::create(screenSizeText(screen, each), lookRadius, true));
                buttons.back()->setButton(each / usualScale(screen));
            }
            choices_->setChoices(buttons);
        }
        const auto size = std::ranges::find(scales_, screen.scale);
        choices_->setChosen(static_cast<size_t>(size - scales_.begin()));
        note_->setText(state_.screenProblem);
    } else if (*step_ == Step::Applications) {
        updateApplications();
    }
}

} // namespace dewmorph
