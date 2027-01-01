//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Calculator/CalculatorController.h"
#include "Files/FilesParts.h"
#include "Language/Language.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <glib.h>
#include <span>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;
using lightmorph::Rect;
using lightmorph::Size;
using Mode = CalculatorController::Mode;
using Elements = std::vector<std::shared_ptr<MenuElement>>;

constexpr double pastWidth = 220;
constexpr double margin = 10;
constexpr double bottomMargin = 11;
// For the buttons of the window, and for what shows what was calculated before, which is at its end.
constexpr double buttonsRoom = 77;
constexpr double pastRoom = 84;
constexpr double gap = 6;
constexpr double converting = 51;
constexpr double bitsHeight = 67;
constexpr double bitsGap = 9;
constexpr double bitsAbove = 16;

struct ModeLook {
    const char *name;
    Size size;
    // Where the keys begin.
    double top;
    size_t columns;
    // Of what is written.
    double text;
};

// Those of a Mac.
constexpr std::array modes{
    ModeLook{"Basic", {230, 408}, 133, 4, 30},
    ModeLook{"Scientific", {674, 408}, 133, 10, 30},
    ModeLook{"Programmer", {488, 582}, 254, 7, 30}
};

constexpr std::array basicKeys{"back", "clear", "%", "/", "7", "8", "9",    "*", "4", "5",
                               "6",    "-",     "1", "2", "3", "+", "sign", "0", ".", "="};

constexpr std::array scientificKeys{"(",   ")",      "mc",  "m+",   "m-",   "mr",   "back",   "clear", "%",
                                    "/",   "second", "sq",  "cube", "^",    "exp",  "tenpow", "7",     "8",
                                    "9",   "*",      "inv", "sqrt", "cbrt", "root", "ln",     "log10", "4",
                                    "5",   "6",      "-",   "!",    "sin",  "cos",  "tan",    "e",     "ee",
                                    "1",   "2",      "3",   "+",    "rand", "sinh", "cosh",   "tanh",  "pi",
                                    "rad", "sign",   "0",   ".",    "="};

constexpr std::array programmerKeys{"back",  "(",      ")",   "D",   "E",   "F",   "clear", "and",  "or",
                                    "xor",   "A",      "B",   "C",   "/",   "nor", "lsh1",  "rsh1", "7",
                                    "8",     "9",      "*",   "not", "shl", "shr", "4",     "5",    "6",
                                    "-",     "neg",    "rol", "ror", "1",   "2",   "3",     "+",    "mod",
                                    "flip8", "flip16", "FF",  "0",   "00",  "="};

// What each one does with the second functions, and the other way around.
constexpr std::array<std::pair<const char *, const char *>, 10> seconds{
    {{"exp", "ypow"},
     {"tenpow", "twopow"},
     {"ln", "logy"},
     {"log10", "log2"},
     {"sin", "asin"},
     {"cos", "acos"},
     {"tan", "atan"},
     {"sinh", "asinh"},
     {"cosh", "acosh"},
     {"tanh", "atanh"}}
};

constexpr std::array bases{8, 10, 16};

const ModeLook &lookOf(Mode mode) {
    return modes[static_cast<size_t>(mode)];
}

std::shared_ptr<const Image> symbol(const char *name, double size = barSymbolSize) {
    return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Medium));
}

std::shared_ptr<Action> choice(const std::string &title, bool isOn, std::function<void()> act) {
    const auto made = Action::create(title, nullptr, "", [act = std::move(act)](Action &) { act(); });
    made->setState(isOn ? MenuElementState::On : MenuElementState::Off);
    return made;
}

std::shared_ptr<Menu> part(Elements elements) {
    return Menu::create("", nullptr, "", MenuOptions::DisplayInline, std::move(elements));
}

// What a number is as a letter, or nothing.
std::string characterOf(uint64_t value, bool isUnicode) {
    if (value > (isUnicode ? 0x10FFFFU : 0x7FU) || !g_unichar_validate(static_cast<gunichar>(value)) ||
        !g_unichar_isgraph(static_cast<gunichar>(value))) {
        return "";
    }
    std::array<char, 6> text{};
    const int length = g_unichar_to_utf8(static_cast<gunichar>(value), text.data());
    return {text.data(), static_cast<size_t>(length)};
}

} // namespace

// What nothing else takes of the keyboard is for the calculator.
class CalculatorController::Window final : public NavigationController {
    public:
    explicit Window(CalculatorController &calculator) : calculator_(calculator) {}

    bool handleKeyEvent(const KeyEvent &event) override {
        return calculator_.type(event) || NavigationController::handleKeyEvent(event);
    }

    private:
    CalculatorController &calculator_;
};

std::shared_ptr<NavigationController>
CalculatorController::create(const std::shared_ptr<CalculatorController> &calculator) {
    const auto window = std::make_shared<Window>(*calculator);
    window->setViewControllers({calculator});
    setUpBar(*window);
    calculator->addKeys(*window);
    return window;
}

CalculatorController::CalculatorController(CalculatorActions actions, std::filesystem::path folder)
    : actions_(std::move(actions)), folder_(std::move(folder)),
      mode_(static_cast<Mode>(std::clamp<int64_t>(kept("CalculatorMode", folder_), 0, modes.size() - 1))),
      isConverting_(kept("CalculatorConverts", folder_)), showsPast_(kept("CalculatorPast", folder_)),
      showsBits_(!kept("CalculatorHidesBits", folder_)), isUnicode_(kept("CalculatorUnicode", folder_)),
      past_(readPast(folder_ / "calculations")) {
    // Lengths, until another one is chosen: one more than what it is, as 0 is what was never kept.
    const int64_t kind = kept("CalculatorUnitKind", folder_) - 1;
    const auto lengths = std::ranges::find(unitKinds(), std::string_view(tr("Length")), &UnitKind::name);
    unitKind_ = kind >= 0 && kind < std::ssize(unitKinds())
                    ? static_cast<size_t>(kind)
                    : static_cast<size_t>(lengths - unitKinds().begin());
    const int64_t last = std::ssize(unitKinds()[unitKind_].units) - 1;
    units_[0] = static_cast<size_t>(std::clamp<int64_t>(kept("CalculatorUpperUnit", folder_), 0, last));
    units_[1] = static_cast<size_t>(std::clamp<int64_t>(kept("CalculatorLowerUnit", folder_), 0, last));
    if (units_[0] == units_[1]) {
        units_ = {0, 1};
    }
    // One more than what it is, for none to be what was never chosen.
    const auto places = kept("CalculatorPlaces", folder_);
    calculation_.setLook(
        {.hasGroups = !kept("CalculatorHidesGroups", folder_),
         .places =
             places > 0 ? std::optional(static_cast<int>(std::min<int64_t>(places - 1, 15))) : std::nullopt}
    );
    calculation_.setRadians(kept("CalculatorRadians", folder_));
    const int64_t base = kept("CalculatorBase", folder_);
    calculation_.setBase(base == 8 || base == 16 ? static_cast<int>(base) : 10);
    calculation_.setProgrammer(mode_ == Mode::Programmer);
}

void CalculatorController::save() {
    const NumberLook &look = calculation_.look();
    keep(
        {{"CalculatorMode", static_cast<int64_t>(mode_)},
         {"CalculatorConverts", isConverting_},
         {"CalculatorPast", showsPast_},
         {"CalculatorHidesBits", !showsBits_},
         {"CalculatorUnicode", isUnicode_},
         {"CalculatorUnitKind", static_cast<int64_t>(unitKind_) + 1},
         {"CalculatorUpperUnit", static_cast<int64_t>(units_[0])},
         {"CalculatorLowerUnit", static_cast<int64_t>(units_[1])},
         {"CalculatorPlaces", look.places ? *look.places + 1 : 0},
         {"CalculatorHidesGroups", !look.hasGroups},
         {"CalculatorRadians", calculation_.isRadians()},
         {"CalculatorBase", calculation_.base()}},
        folder_
    );
}

double CalculatorController::usualTop() const {
    const bool isProgrammer = mode_ == Mode::Programmer;
    return lookOf(mode_).top + (isConverting_ && !isProgrammer ? converting : 0) -
           (isProgrammer && !showsBits_ ? bitsHeight + bitsAbove : 0);
}

Size CalculatorController::usualSize() const {
    const ModeLook &look = lookOf(mode_);
    return {
        look.size.width + (showsPast_ && mode_ != Mode::Programmer ? pastWidth : 0),
        look.size.height + usualTop() - look.top
    };
}

// MARK: Making

void CalculatorController::viewDidLoad() {
    ViewController::viewDidLoad();
    auto *self = this;
    pastView_ = PastView::create(
        {.formula = [self](const auto &record) { return self->calculation_.formulaOf(record); },
         .open = [self](size_t index) { self->restore(index); },
         .copy = [](const std::string &text) { Pasteboard::general().setString(text); },
         .remove =
             [self](size_t index) {
                 self->past_.erase(self->past_.begin() + static_cast<ptrdiff_t>(index));
                 writePast(self->folder_ / "calculations", self->past_);
                 self->update();
             }}
    );
    view()->addSubview(pastView_);
    display_ = std::make_shared<View>();
    display_->addInteraction(
        std::make_shared<ContextMenuInteraction>(
            std::static_pointer_cast<CalculatorController>(shared_from_this())
        )
    );
    view()->addSubview(display_);
    above_ = FormulaView::create(19, FormulaView::Side::Right, Color::secondaryLabel(), 0.6);
    shown_ = FormulaView::create(30, FormulaView::Side::Right, Color::label(), 0.45);
    // What a screen reader tells as it changes.
    shown_->setIsAccessibilityElement(true);
    radians_ = std::make_shared<Label>();
    radians_->setText("Rad");
    radians_->setFont(Font::systemFont(11));
    radians_->setTextColor(Color::secondaryLabel());
    line_ = std::make_shared<View>();
    line_->setBackgroundColor(Color::separator());
    character_ = std::make_shared<Label>();
    character_->setFont(Font::systemFont(13));
    character_->setTextAlignment(TextAlignment::Center);
    character_->setBackgroundColor(Color::secondarySystemFill());
    character_->layer()->setCornerRadius(4);
    character_->setClipsToBounds(true);
    for (const auto &each :
         std::initializer_list<std::shared_ptr<View>>{above_, shown_, radians_, line_, character_}) {
        display_->addSubview(each);
    }

    for (size_t index = 0; index < fields_.size(); ++index) {
        const bool isUpper = index == 0;
        fields_[index] = std::make_shared<Control>();
        fields_[index]->addAction(
            [self, isUpper](const auto &) { self->swap(isUpper); }, ControlEvent::TouchUpInside
        );
        values_[index] = FormulaView::create(30, FormulaView::Side::Right, Color::label(), 0.45);
        fields_[index]->addSubview(values_[index]);
        view()->addSubview(fields_[index]);
        unitButtons_[index] = std::make_shared<Button>();
        unitButtons_[index]->setTitleFontSize(12);
        unitButtons_[index]->setTitleColor(Color::secondaryLabel());
        unitButtons_[index]->setContentHorizontalAlignment(ButtonHorizontalAlignment::Right);
        unitButtons_[index]->setShowsMenuAsPrimaryAction(true);
        view()->addSubview(unitButtons_[index]);
    }
    swap_ = std::make_shared<Control>();
    swap_->setAccessibilityLabel(tr("Swap Units"));
    swap_->addSubview(makeSymbol("arrow.up.arrow.down", 13, Color::systemOrange()));
    swap_->addAction([self](const auto &) { self->press("swap"); }, ControlEvent::TouchUpInside);
    view()->addSubview(swap_);
    middle_ = std::make_shared<View>();
    middle_->setBackgroundColor(Color::separator());
    view()->addSubview(middle_);

    code_ = BaseSwitch::create({"ASCII", "Unicode"}, [self](size_t index) {
        self->change([self, index] { self->isUnicode_ = index == 1; });
    });
    code_->setAccessibilityLabel(tr("Character"));
    view()->addSubview(code_);
    base_ = BaseSwitch::create({"8", "10", "16"}, [self](size_t index) {
        self->change([self, index] { self->calculation_.setBase(bases[index]); });
    });
    base_->setAccessibilityLabel("Base");
    view()->addSubview(base_);
    bitsButton_ = std::make_shared<Button>();
    bitsButton_->setTitleFontSize(12);
    bitsButton_->setTitleColor(Color::label());
    bitsButton_->setBackgroundColor(Color::tertiarySystemFill());
    bitsButton_->layer()->setCornerRadius(6);
    bitsButton_->addAction(
        [self](const auto &) { self->setShowsBits(!self->showsBits_); }, ControlEvent::TouchUpInside
    );
    view()->addSubview(bitsButton_);
    bits_ =
        BitsView::create([self](int bit) { self->change([self, bit] { self->calculation_.flipBit(bit); }); });
    view()->addSubview(bits_);

    // Without a title, as that of a Mac.
    navigationItem()->setTitleView(std::make_shared<View>());
    menuButton_ = std::make_shared<BarButtonItem>(tr("Calculator"), std::function<void()>());
    menuButton_->setImage(symbol("calculator.keys"));
    navigationItem()->setTrailingItemGroups({std::make_shared<BarButtonItemGroup>(std::vector{menuButton_})});
    makeKeys();
    updateBar();
    update();
}

void CalculatorController::makeKeys() {
    for (const auto &key : keys_) {
        key->removeFromSuperview();
    }
    keys_.clear();
    const std::span<const char *const> names = mode_ == Mode::Basic ? std::span(basicKeys)
                                               : mode_ == Mode::Scientific
                                                   ? std::span<const char *const>(scientificKeys)
                                                   : std::span<const char *const>(programmerKeys);
    for (const char *name : names) {
        const auto key = CalculatorKey::create(name);
        key->addAction(
            [this, one = key.get()](const auto &) { press(one->name()); }, ControlEvent::TouchUpInside
        );
        if (mode_ == Mode::Programmer && key->name() == "back") {
            key->setQuiet();
        }
        view()->addSubview(key);
        keys_.push_back(key);
    }
}

std::shared_ptr<CalculatorKey> CalculatorController::key(const std::string &name) const {
    const auto found = std::ranges::find(keys_, name, [](const auto &key) { return key->name(); });
    return found == keys_.end() ? nullptr : *found;
}

void CalculatorController::updateBar() {
    const auto item = [](const char *title, const char *image, std::function<void()> act) {
        const auto made = std::make_shared<BarButtonItem>(title, std::move(act));
        made->setImage(symbol(image));
        return made;
    };
    std::vector<std::shared_ptr<BarButtonItemGroup>> groups{
        roomForButtons(buttonsRoom + (showsPast_ && mode_ != Mode::Programmer ? pastRoom : 0))
    };
    if (mode_ != Mode::Programmer) {
        groups.push_back(
            std::make_shared<BarButtonItemGroup>(std::vector{item(tr("History"), "sidebar.left", [this] {
                setShowsPast(!showsPast_);
            })})
        );
    }
    navigationItem()->setLeadingItemGroups(groups);
    updateMenu();
}

void CalculatorController::updateMenu() {
    Elements choices;
    for (size_t index = 0; index < modes.size(); ++index) {
        const auto mode = static_cast<Mode>(index);
        choices.push_back(choice(tr(modes[index].name), mode == mode_, [this, mode] { setMode(mode); }));
    }
    const auto units = choice(tr("Convert"), isConverting_ && mode_ != Mode::Programmer, [this] {
        setConverting(!isConverting_);
    });
    if (mode_ == Mode::Programmer) {
        units->setAttributes(MenuElementAttributes::Disabled);
    }
    const NumberLook look = calculation_.look();
    const auto show = [this](NumberLook changed) {
        change([this, changed] { calculation_.setLook(changed); });
        updateMenu();
    };
    Elements places{choice(tr("Automatic"), !look.places, [=] { show({.hasGroups = look.hasGroups}); })};
    for (const int count : {0, 1, 2, 3, 4, 6, 8, 10, 15}) {
        places.push_back(choice(std::to_string(count), look.places == count, [=] {
            show({.hasGroups = look.hasGroups, .places = count});
        }));
    }
    const auto groups = choice(tr("Thousands Separator"), look.hasGroups, [=] {
        show({.hasGroups = !look.hasGroups, .places = look.places});
    });
    menuButton_->setMenu(
        Menu::create(
            {part(std::move(choices)),
             part({units}),
             part(
                 {Menu::create(tr("Decimal Places"), nullptr, "", MenuOptions::None, std::move(places)),
                  groups}
             ),
             part({Action::create(tr("Clear History"), nullptr, "", [this](Action &) {
                 past_.clear();
                 writePast(folder_ / "calculations", past_);
                 update();
             })})}
        )
    );
}

// MARK: Layout

void CalculatorController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto size = view()->bounds().size;
    const bool isProgrammer = mode_ == Mode::Programmer;
    const bool converts = isConverting_ && !isProgrammer;
    const bool showsPast = showsPast_ && !isProgrammer;
    const ModeLook &look = lookOf(mode_);
    const double bar = view()->safeAreaInsets().top;

    pastView_->setHidden(!showsPast);
    pastView_->setFrame({0, 0, pastWidth, size.height});
    pastView_->setTop(bar);
    const double left = showsPast ? pastWidth : 0;
    const double width = size.width - left;
    const double inner = width - 2 * margin;
    // What the window has over its usual size is for the keys and for what is written, as much for each.
    const double usual = usualTop();
    const double growth = std::max(1.0, size.height / usualSize().height);
    const double top = std::round(usual * std::min(growth, 1.6));
    placeKeys({left + margin, top, inner, size.height - top - bottomMargin}, look.columns);

    // From the keys up.
    const double text = std::round(look.text * std::min(growth, 1.6));
    const double line = std::round(text * 1.25);
    double foot = top - (isProgrammer ? bitsGap : 5);
    bits_->setHidden(!isProgrammer || !showsBits_);
    for (const auto &each :
         std::initializer_list<std::shared_ptr<View>>{code_, base_, bitsButton_, character_, line_}) {
        each->setHidden(!isProgrammer);
    }
    if (isProgrammer) {
        if (showsBits_) {
            bits_->setFrame({left + margin, foot - bitsHeight, inner, bitsHeight});
            foot -= bitsHeight + bitsAbove;
        }
        constexpr double buttonHeight = 24;
        foot -= buttonHeight;
        code_->setFrame({left + margin, foot, 149, buttonHeight});
        base_->setFrame({left + width - margin - 115.5, foot, 115.5, buttonHeight});
        bitsButton_->setFrame({left + std::round(width / 2) - 30, foot, 94, buttonHeight});
        foot -= 5;
    }
    display_->setHidden(converts);
    // Only where nothing of the bar is.
    display_->setFrame({left, bar - 6, width, foot - bar + 6});
    const auto room = display_->bounds().size;
    line_->setFrame({margin, room.height - 1, inner, 1});
    const double side = isProgrammer ? 26 : 0;
    shown_->setSize(text);
    shown_->setFrame({margin + side, room.height - line - (isProgrammer ? 7 : 2), inner - side, line});
    above_->setSize(std::round(text * 0.62));
    above_->setFrame({margin, room.height - line - std::round(line * 0.72), inner, std::round(line * 0.72)});
    character_->setFrame({margin, room.height - 26, 20, 20});
    radians_->setFrame({margin, room.height - 20, 40, 16});

    for (const auto &each : fields_) {
        each->setHidden(!converts);
    }
    for (const auto &each : unitButtons_) {
        each->setHidden(!converts);
    }
    swap_->setHidden(!converts);
    middle_->setHidden(!converts);
    if (converts) {
        constexpr double unitHeight = 20;
        const double each = std::floor((foot - bar) / 2);
        const double height = std::min(line, each - unitHeight - 2);
        // Beside what changes them.
        const double start = left + margin + 26;
        const double wide = inner - 26;
        for (size_t index = 0; index < fields_.size(); ++index) {
            const double end = bar + each * static_cast<double>(index + 1);
            fields_[index]->setFrame({start, end - unitHeight - 2 - height, wide, height});
            values_[index]->setSize(std::min(text, height * 0.85));
            values_[index]->setFrame({0, 0, wide, height});
            unitButtons_[index]->setFrame({start, end - unitHeight - 4, wide, unitHeight});
        }
        swap_->setFrame({left + margin - 5, bar + each - 14, 28, 28});
        middle_->setFrame({start, bar + each, wide, 1});
        swap_->subviews().front()->setFrame(swap_->bounds());
    }
}

void CalculatorController::placeKeys(Rect room, size_t columns) {
    const size_t rows = keys_.size() / columns;
    const double width =
        (room.size.width - gap * static_cast<double>(columns - 1)) / static_cast<double>(columns);
    const double height =
        (room.size.height - gap * static_cast<double>(rows - 1)) / static_cast<double>(rows);
    for (size_t index = 0; index < keys_.size(); ++index) {
        keys_[index]->setFrame(
            {room.origin.x + static_cast<double>(index % columns) * (width + gap),
             room.origin.y + static_cast<double>(index / columns) * (height + gap),
             std::max(1.0, width),
             std::max(1.0, height)}
        );
    }
}

// MARK: Showing

std::string CalculatorController::converted() const {
    const auto &units = unitKinds()[unitKind_].units;
    const auto value = calculation_.value();
    if (!value) {
        return "";
    }
    // What cannot be written as it is has as many digits as one can read.
    NumberLook look = calculation_.look();
    const long double made = convert(*value, units[units_[written_]], units[units_[1 - written_]]);
    if (!look.places && std::isfinite(made) && made != 0) {
        const int before = static_cast<int>(std::floor(std::log10(std::fabs(made)))) + 1;
        look.places = before > -6 ? std::optional(std::max(0, 10 - before)) : std::nullopt;
    }
    return numberText(made, look);
}

void CalculatorController::update() {
    if (!isViewLoaded()) {
        return;
    }
    const Formula shown = calculation_.shown();
    const bool isProgrammer = mode_ == Mode::Programmer;
    Formula written = shown;
    if (isProgrammer && calculation_.base() != 10) {
        written.push_back({std::to_string(calculation_.base()), -1});
    }
    shown_->setFormula(written);
    shown_->setAccessibilityLabel(textOf(shown));
    above_->setFormula(calculation_.above());
    radians_->setHidden(mode_ != Mode::Scientific || !calculation_.isRadians());
    if (const auto clear = key("clear")) {
        clear->setFace({{calculation_.clearsAll() ? "AC" : "C"}});
    }
    if (mode_ == Mode::Scientific) {
        key("second")->setLit(isSecond_);
        key("mr")->setLit(calculation_.hasMemory());
        key("rad")->setFace({{calculation_.isRadians() ? "Deg" : "Rad"}});
    }
    if (isProgrammer) {
        const int base = calculation_.base();
        for (const auto &each : keys_) {
            if (const std::string &name = each->name(); name.size() <= 2) {
                const size_t digit = std::string_view("0123456789ABCDEF").find(name[0]);
                each->setEnabled(digit == std::string_view::npos || static_cast<int>(digit) < base);
            }
        }
        base_->setChosen(static_cast<size_t>(std::ranges::find(bases, base) - bases.begin()));
        code_->setChosen(isUnicode_ ? 1 : 0);
        const uint64_t bits = calculation_.bits();
        bits_->setBits(bits);
        bits_->setAccessibilityValue(std::to_string(bits));
        const std::string character = characterOf(bits, isUnicode_);
        character_->setText(character);
        // Nothing around what is not there.
        character_->setAlpha(character.empty() ? 0 : 1);
        bitsButton_->setTitle(showsBits_ ? tr("Hide Binary") : tr("Show Binary"));
    }
    const auto &units = unitKinds()[unitKind_].units;
    for (size_t index = 0; index < fields_.size(); ++index) {
        const bool isWritten = index == written_;
        const Unit &unit = units[units_[index]];
        const Formula formula = isWritten ? shown : Formula{{converted()}};
        values_[index]->setFormula(formula);
        values_[index]->setColor(isWritten ? Color::label() : Color::secondaryLabel());
        fields_[index]->setAccessibilityLabel(textOf(formula) + " " + unit.name);
        unitButtons_[index]->setTitle(std::string(unit.symbol) + "  ⌄");
        unitButtons_[index]->setAccessibilityLabel(unit.name);
        unitButtons_[index]->setMenu(unitMenu(index == 0));
    }
    pastView_->show(past_, std::time(nullptr));
    view()->setNeedsLayout();
}

std::shared_ptr<Menu> CalculatorController::unitMenu(bool isUpper) {
    Elements kinds;
    for (size_t kind = 0; kind < unitKinds().size(); ++kind) {
        Elements units;
        const auto &all = unitKinds()[kind].units;
        for (size_t unit = 0; unit < all.size(); ++unit) {
            const bool isOn = kind == unitKind_ && unit == units_[isUpper ? 0 : 1];
            units.push_back(choice(all[unit].name, isOn, [this, isUpper, kind, unit] {
                setUnit(isUpper, kind, unit);
            }));
        }
        kinds.push_back(
            Menu::create(unitKinds()[kind].name, nullptr, "", MenuOptions::None, std::move(units))
        );
    }
    return Menu::create(std::move(kinds));
}

void CalculatorController::changeSize() {
    updateBar();
    update();
    save();
    const Size size = usualSize();
    actions_.resize(size, size);
}

void CalculatorController::change(const std::function<void()> &change) {
    change();
    update();
    save();
}

// MARK: Doing

void CalculatorController::press(const std::string &key) {
    if (key == "second") {
        isSecond_ = !isSecond_;
        for (const auto &each : keys_) {
            for (const auto &[first, second] : seconds) {
                if (each->name() == (isSecond_ ? first : second)) {
                    each->setName(isSecond_ ? second : first);
                    break;
                }
            }
        }
        update();
        return;
    }
    if (key == "swap") {
        std::swap(units_[0], units_[1]);
        update();
        save();
        return;
    }
    calculation_.press(key);
    if (const auto record = calculation_.takeRecord()) {
        past_.insert(past_.begin(), {std::time(nullptr), *record});
        writePast(folder_ / "calculations", past_);
    }
    if (key == "rad") {
        save();
    }
    update();
}

void CalculatorController::setMode(Mode mode) {
    if (mode == mode_) {
        return;
    }
    mode_ = mode;
    isSecond_ = false;
    calculation_.setProgrammer(mode == Mode::Programmer);
    makeKeys();
    changeSize();
}

void CalculatorController::setConverting(bool isConverting) {
    if (mode_ != Mode::Programmer && isConverting != isConverting_) {
        isConverting_ = isConverting;
        changeSize();
    }
}

void CalculatorController::setShowsPast(bool shows) {
    if (mode_ != Mode::Programmer && shows != showsPast_) {
        showsPast_ = shows;
        changeSize();
    }
}

void CalculatorController::setShowsBits(bool shows) {
    if (shows != showsBits_) {
        showsBits_ = shows;
        changeSize();
    }
}

void CalculatorController::restore(size_t index) {
    calculation_.restore(past_[index].record);
    update();
}

void CalculatorController::swap(bool isUpper) {
    const size_t wanted = isUpper ? 0 : 1;
    if (wanted == written_) {
        return;
    }
    const auto &units = unitKinds()[unitKind_].units;
    const long double value =
        convert(calculation_.value().value_or(0), units[units_[written_]], units[units_[wanted]]);
    written_ = wanted;
    // As what came of another one: what is written next takes its place.
    calculation_.press("allclear");
    if (std::isfinite(value) && value != 0) {
        calculation_.setValue(value);
        calculation_.press("=");
    }
    update();
}

void CalculatorController::setUnit(bool isUpper, size_t kind, size_t unit) {
    const size_t own = isUpper ? 0 : 1;
    if (kind != unitKind_) {
        unitKind_ = kind;
        units_ = {0, 1};
    }
    // The one of the other side changes places with it.
    if (units_[1 - own] == unit) {
        units_[1 - own] = units_[own];
    }
    units_[own] = unit;
    if (units_[0] == units_[1]) {
        units_[1 - own] = unit == 0 ? 1 : 0;
    }
    update();
    save();
}

void CalculatorController::copy() {
    Pasteboard::general().setString(calculation_.plainResult());
}

void CalculatorController::paste() {
    Pasteboard::general().loadString([own = std::weak_ptr(
                                          std::static_pointer_cast<CalculatorController>(shared_from_this())
                                      )](const std::string &text) {
        if (const auto self = own.lock(); self && text.size() < 1000) {
            self->calculation_.type(text);
            self->update();
        }
    });
}

std::shared_ptr<ContextMenuConfiguration>
CalculatorController::configurationForMenuAtLocation(ContextMenuInteraction &, Point) {
    return ContextMenuConfiguration::create("display", [this](const auto &) {
        return Menu::create(
            {Action::create(tr("Copy"), symbol("doc.on.doc", 14), "", [this](Action &) { copy(); }),
             Action::create(tr("Paste"), symbol("doc.on.clipboard", 14), "", [this](Action &) { paste(); })}
        );
    });
}

// MARK: Keyboard

void CalculatorController::addKeys(ViewController &window) {
    constexpr uint32_t primary = KeyCommand::Primary;
    const auto add = [&](KeyCommand key, std::function<void()> act) {
        key.handler = std::move(act);
        window.addKeyCommand(std::move(key));
    };
    for (const char *input : {"w", "q"}) {
        add({.input = input}, actions_.close);
    }
    for (size_t index = 0; index < modes.size(); ++index) {
        add({.input = std::to_string(index + 1)}, [this, index] { setMode(static_cast<Mode>(index)); });
    }
    add({.input = "c", .modifiers = primary | Option}, [this] { setConverting(!isConverting_); });
    add({.input = "s", .modifiers = primary | Option}, [this] { setShowsPast(!showsPast_); });
    add({.input = "c"}, [this] { copy(); });
    add({.input = "v"}, [this] { paste(); });
}

bool CalculatorController::type(const KeyEvent &event) {
    if (!event.pressed || (event.modifiers & (ControlModifier | Command))) {
        return false;
    }
    std::string pressed;
    const bool isScientific = mode_ == Mode::Scientific;
    const bool isProgrammer = mode_ == Mode::Programmer;
    const char typed = event.characters.size() == 1 ? event.characters[0] : '\0';
    if (event.modifiers & Option) {
        pressed = event.key == Key::Escape       ? "allclear"
                  : typed == '-'                 ? "sign"
                  : typed == 'v' && isScientific ? "sqrt"
                                                 : "";
    } else if (event.key == Key::Escape) {
        pressed = "clear";
    } else if (event.key == Key::Return) {
        pressed = "=";
    } else if (event.key == Key::Delete) {
        pressed = "back";
    } else if (std::string_view("0123456789+-*/=%()!^").find(typed) != std::string_view::npos && typed) {
        pressed = typed == '^' && isProgrammer ? "xor" : std::string(1, typed);
    } else if (typed == '.' || typed == ',') {
        pressed = ".";
    } else if (isProgrammer && typed) {
        const char large = static_cast<char>(std::toupper(static_cast<unsigned char>(typed)));
        if (large >= 'A' && large <= 'F') {
            pressed = std::string(1, large);
        } else if (large == 'R') {
            const auto base = std::ranges::find(bases, calculation_.base()) - bases.begin();
            change([&] { calculation_.setBase(bases[static_cast<size_t>(base + 1) % bases.size()]); });
            return true;
        } else {
            pressed = typed == '~'   ? "not"
                      : typed == '|' ? "or"
                      : typed == '&' ? "and"
                      : typed == '<' ? "shl"
                      : typed == '>' ? "shr"
                                     : "";
        }
    } else if (typed == 'c') {
        pressed = "clear";
    } else if (isScientific) {
        pressed = typed == 'p' ? "pi" : typed == 'e' ? "ln" : typed == 'E' ? "ee" : "";
    }
    if (pressed.empty()) {
        return false;
    }
    if (const auto one = key(pressed == "allclear" ? "clear" : pressed); one && one->isEnabled()) {
        one->flash();
    }
    press(pressed);
    return true;
}

} // namespace dewmorph
