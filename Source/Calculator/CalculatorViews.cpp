//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Calculator/CalculatorViews.h"
#include "Files/FilesParts.h"
#include "Language/Language.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;
using lightmorph::Size;

// Of a power, beside what it is of.
constexpr double raisedSize = 0.62;
constexpr double raisedBy = 0.38;
constexpr double loweredBy = 0.16;

constexpr double fading = 0.3;

constexpr double rowHeight = 64;
constexpr double dayHeight = 46;
constexpr double dayLine = 36;
constexpr double rowMargin = 10;
constexpr double rowInset = 6;

constexpr double choiceRadius = 6;

enum class KeyStyle : uint8_t { Digit, Function, Clear, Operator };

struct KeyLook {
    Formula face;
    KeyStyle style = KeyStyle::Function;
    const char *label = nullptr;
};

const KeyLook &lookOf(const std::string &name) {
    using enum KeyStyle;
    static const std::map<std::string, KeyLook> all{
        {"back", {{}, Clear, tr("Delete")}},
        {"clear", {{{"AC"}}, Clear, tr("Clear")}},
        {"%", {{{"%"}}, Clear, tr("Percent")}},
        {"/", {{{"÷"}}, Operator, tr("Divide")}},
        {"*", {{{"×"}}, Operator, tr("Multiply")}},
        {"-", {{{"−"}}, Operator, tr("Subtract")}},
        {"+", {{{"+"}}, Operator, tr("Add")}},
        {"=", {{{"="}}, Operator, tr("Equals")}},
        {"sign", {{{"+", 1}, {"/"}, {"−", -1}}, Digit, tr("Change Sign")}},
        {".", {{{"."}}, Digit, tr("Point")}},
        {"mc", {{{"mc"}}, Function, tr("Clear Memory")}},
        {"m+", {{{"m+"}}, Function, tr("Add to Memory")}},
        {"m-", {{{"m−"}}, Function, tr("Subtract from Memory")}},
        {"mr", {{{"mr"}}, Function, tr("Recall Memory")}},
        {"second", {{{"2"}, {"nd", 1}}, Function, tr("Second Functions")}},
        {"sq", {{{"x"}, {"2", 1}}, Function, tr("Square")}},
        {"cube", {{{"x"}, {"3", 1}}, Function, tr("Cube")}},
        {"^", {{{"x"}, {"y", 1}}, Function, tr("Power")}},
        {"exp", {{{.text = "e", .isItalic = true}, {"x", 1}}, Function, tr("Power of e")}},
        {"tenpow", {{{"10"}, {"x", 1}}, Function, tr("Power of 10")}},
        {"ypow", {{{"y"}, {"x", 1}}, Function, tr("Power of y")}},
        {"twopow", {{{"2"}, {"x", 1}}, Function, tr("Power of 2")}},
        {"inv", {{{"1", 1}, {"/"}, {"x", -1}}, Function, tr("Reciprocal")}},
        {"sqrt", {{{"2", 1}, {"√x"}}, Function, tr("Square Root")}},
        {"cbrt", {{{"3", 1}, {"√x"}}, Function, tr("Cube Root")}},
        {"root", {{{"y", 1}, {"√x"}}, Function, tr("Root")}},
        {"ln", {{{"ln"}}, Function, tr("Natural Logarithm")}},
        {"log10", {{{"log"}, {"10", -1}}, Function, tr("Logarithm of Base 10")}},
        {"logy", {{{"log"}, {"y", -1}}, Function, tr("Logarithm of Base y")}},
        {"log2", {{{"log"}, {"2", -1}}, Function, tr("Logarithm of Base 2")}},
        {"!", {{{"x!"}}, Function, tr("Factorial")}},
        {"sin", {{{"sin"}}, Function, tr("Sine")}},
        {"cos", {{{"cos"}}, Function, tr("Cosine")}},
        {"tan", {{{"tan"}}, Function, tr("Tangent")}},
        {"asin", {{{"sin"}, {"−1", 1}}, Function, tr("Inverse Sine")}},
        {"acos", {{{"cos"}, {"−1", 1}}, Function, tr("Inverse Cosine")}},
        {"atan", {{{"tan"}, {"−1", 1}}, Function, tr("Inverse Tangent")}},
        {"sinh", {{{"sinh"}}, Function, tr("Hyperbolic Sine")}},
        {"cosh", {{{"cosh"}}, Function, tr("Hyperbolic Cosine")}},
        {"tanh", {{{"tanh"}}, Function, tr("Hyperbolic Tangent")}},
        {"asinh", {{{"sinh"}, {"−1", 1}}, Function, tr("Inverse Hyperbolic Sine")}},
        {"acosh", {{{"cosh"}, {"−1", 1}}, Function, tr("Inverse Hyperbolic Cosine")}},
        {"atanh", {{{"tanh"}, {"−1", 1}}, Function, tr("Inverse Hyperbolic Tangent")}},
        {"e", {{{.text = "e", .isItalic = true}}, Function, "e"}},
        {"pi", {{{"π"}}, Function, "Pi"}},
        {"ee", {{{"EE"}}, Function, tr("Times 10 to the Power")}},
        {"rand", {{{"Rand"}}, Function, tr("Random Number")}},
        {"rad", {{{"Rad"}}, Function, tr("Radians")}},
        {"and", {{{"AND"}}}},
        {"or", {{{"OR"}}}},
        {"xor", {{{"XOR"}}}},
        {"nor", {{{"NOR"}}}},
        {"not", {{{"NOT"}}}},
        {"neg", {{{"NEG"}}, Function, tr("Negate")}},
        {"mod", {{{"mod"}}, Function, tr("Modulo")}},
        {"lsh1", {{{"<<"}}, Function, tr("Shift Left")}},
        {"rsh1", {{{">>"}}, Function, tr("Shift Right")}},
        {"shl", {{{"X<<Y"}}, Function, tr("Shift Left by Y")}},
        {"shr", {{{"X>>Y"}}, Function, tr("Shift Right by Y")}},
        {"rol", {{{"RoL"}}, Function, tr("Rotate Left")}},
        {"ror", {{{"RoR"}}, Function, tr("Rotate Right")}},
        {"flip8", {{{"flip"}, {"8", -1}}, Function, tr("Flip Bytes")}},
        {"flip16", {{{"flip"}, {"16", -1}}, Function, tr("Flip Words")}},
    };
    static std::map<std::string, KeyLook> others;
    if (const auto found = all.find(name); found != all.end()) {
        return found->second;
    }
    // The digits, and the parentheses.
    const bool isDigit = name != "(" && name != ")";
    return others.try_emplace(name, KeyLook{{{name}}, isDigit ? Digit : Function}).first->second;
}

// Those of a Mac, which are the same in a light appearance.
Color fillOf(KeyStyle style) {
    switch (style) {
        case KeyStyle::Digit:
            return tintedGray(95);
        case KeyStyle::Function:
            return tintedGray(77);
        case KeyStyle::Clear:
            return tintedGray(134);
        default:
            return Color(0.996F, 0.584F, 0.024F);
    }
}

} // namespace

// MARK: Formula

std::shared_ptr<FormulaView>
FormulaView::create(double size, Side side, const Color &color, double leastScale) {
    std::shared_ptr<FormulaView> view(new FormulaView);
    view->size_ = size;
    view->side_ = side;
    view->color_ = color;
    view->leastScale_ = leastScale;
    view->setClipsToBounds(side != Side::Middle);
    view->setUserInteractionEnabled(false);
    return view;
}

void FormulaView::setFormula(const Formula &formula) {
    // As few as there can be: "sin", "(" and "30" are drawn as one.
    Formula joined;
    for (const FormulaPiece &piece : formula) {
        if (!joined.empty() && joined.back().level == piece.level && joined.back().isDim == piece.isDim &&
            joined.back().isItalic == piece.isItalic) {
            joined.back().text += piece.text;
        } else {
            joined.push_back(piece);
        }
    }
    if (joined == formula_) {
        return;
    }
    formula_ = std::move(joined);
    while (labels_.size() < formula_.size()) {
        labels_.push_back(std::make_shared<Label>());
        // What names them is what has the formula.
        labels_.back()->setIsAccessibilityElement(false);
        addSubview(labels_.back());
    }
    for (size_t index = 0; index < labels_.size(); ++index) {
        const bool isUsed = index < formula_.size();
        labels_[index]->setHidden(!isUsed);
        labels_[index]->setText(isUsed ? formula_[index].text : "");
    }
    showColors();
    setNeedsLayout();
}

void FormulaView::setSize(double size) {
    if (size_ != size) {
        size_ = size;
        setNeedsLayout();
    }
}

void FormulaView::setColor(const Color &color) {
    color_ = color;
    showColors();
}

void FormulaView::showColors() {
    for (size_t index = 0; index < formula_.size(); ++index) {
        labels_[index]->setTextColor(formula_[index].isDim ? Color::tertiaryLabel() : color_);
    }
}

void FormulaView::layoutSubviews() {
    View::layoutSubviews();
    const auto room = bounds().size;
    if (size_ <= 0 || room.width <= 0) {
        return;
    }
    std::vector<Size> sizes(formula_.size());
    double width = 0;
    double scale = 1;
    const auto measure = [&] {
        width = 0;
        for (size_t index = 0; index < formula_.size(); ++index) {
            const double size = size_ * scale * (formula_[index].level ? raisedSize : 1);
            labels_[index]->setFont(
                formula_[index].isItalic ? Font::italicSystemFont(size) : Font::systemFont(size)
            );
            sizes[index] = labels_[index]->sizeThatFits({});
            width += std::ceil(sizes[index].width);
        }
    };
    measure();
    if (width > room.width && leastScale_ < 1) {
        // A little less, since the letters are not as wide at each size.
        scale = std::max(leastScale_, room.width / width * 0.99);
        measure();
    }
    double at = side_ == Side::Left     ? 0
                : side_ == Side::Middle ? std::round((room.width - width) / 2)
                                        : room.width - width;
    const double size = size_ * scale;
    // Where the letters rest, as those of one line in the middle.
    const double baseline = std::round(room.height / 2 + size * 0.36);
    for (size_t index = 0; index < formula_.size(); ++index) {
        const Label &label = *labels_[index];
        const int level = formula_[index].level;
        const double by = level > 0 ? -raisedBy * size : level < 0 ? loweredBy * size : 0;
        const double wide = std::ceil(sizes[index].width);
        labels_[index]->setFrame({at, 0, wide, std::ceil(sizes[index].height)});
        labels_[index]->setFrame(
            {at,
             std::round(baseline + by - label.firstBaselineOffsetFromTop()),
             wide,
             std::ceil(sizes[index].height)}
        );
        at += wide;
    }
}

// MARK: Keys

std::shared_ptr<CalculatorKey> CalculatorKey::create(const std::string &name) {
    std::shared_ptr<CalculatorKey> key(new CalculatorKey);
    key->shape_ = ShapeView::create(Shape::roundedRectangle(0), std::nullopt);
    StrokeStyle line;
    line.lineWidth = 1;
    line.isInside = true;
    key->shape_->setStrokeStyle(line);
    key->shape_->setUserInteractionEnabled(false);
    key->addSubview(key->shape_);
    key->light_ = std::make_shared<View>();
    key->light_->setBackgroundColor(Color::withWhite(1, 0.28F));
    key->light_->setAlpha(0);
    key->light_->setUserInteractionEnabled(false);
    key->addSubview(key->light_);
    key->face_ = FormulaView::create(17, FormulaView::Side::Middle, Color::label(), 0.5);
    key->addSubview(key->face_);
    if (name == "back") {
        key->icon_ = makeSymbol("delete.left", 17, Color::label());
        key->icon_->setUserInteractionEnabled(false);
        key->addSubview(key->icon_);
    }
    key->setName(name);
    return key;
}

void CalculatorKey::setName(const std::string &name) {
    name_ = name;
    const KeyLook &look = lookOf(name);
    setAccessibilityLabel(look.label ? look.label : textOf(look.face));
    face_->setFormula(look.face);
    showStyle();
    setNeedsLayout();
}

void CalculatorKey::setFace(const Formula &face) {
    face_->setFormula(face);
}

void CalculatorKey::setQuiet() {
    isQuiet_ = true;
    showStyle();
}

void CalculatorKey::setLit(bool isLit) {
    if (isLit_ != isLit) {
        isLit_ = isLit;
        showStyle();
    }
}

void CalculatorKey::showStyle() {
    const KeyStyle style = isLit_ ? KeyStyle::Clear : isQuiet_ ? KeyStyle::Function : lookOf(name_).style;
    shape_->setFill(fillOf(style));
    shape_->setStroke(Color::withWhite(1, style == KeyStyle::Operator ? 0.14F : 0.09F));
    face_->setColor(Color::white());
}

void CalculatorKey::flash() {
    light_->setAlpha(1);
    View::animate(fading, [light = light_] { light->setAlpha(0); });
}

void CalculatorKey::stateDidChange() {
    Control::stateDidChange();
    const double alpha = isEnabled() ? 1 : 0.35;
    face_->setAlpha(alpha);
    shape_->setAlpha(alpha);
    if (isHighlighted() == wasHighlighted_) {
        return;
    }
    wasHighlighted_ = isHighlighted();
    if (wasHighlighted_) {
        light_->setAlpha(1);
    } else {
        flash();
    }
}

void CalculatorKey::layoutSubviews() {
    Control::layoutSubviews();
    const auto size = bounds().size;
    const double side = std::min(size.width, size.height);
    layer()->setCornerRadius(side / 2);
    light_->layer()->setCornerRadius(side / 2);
    shape_->setShape(Shape::roundedRectangle(side / 2));
    shape_->setFrame(bounds());
    light_->setFrame(bounds());
    const KeyStyle style = lookOf(name_).style;
    face_->setSize(
        std::round(
            side * (style == KeyStyle::Operator   ? 0.68
                    : style == KeyStyle::Function ? 0.32
                                                  : 0.42)
        )
    );
    const double inset = std::round(side * 0.14);
    // The signs are under the middle of the letters, which is where they are placed by.
    const double raise = style == KeyStyle::Operator ? std::round(side * 0.055) : 0;
    face_->setFrame({inset, -raise, std::max(0.0, size.width - 2 * inset), size.height});
    if (icon_) {
        icon_->setFrame(bounds());
        if (const double wanted = std::round(side * 0.4); wanted != iconSize_) {
            iconSize_ = wanted;
            icon_->setImage(
                Image::systemNamed(
                    "delete.left", ImageSymbolConfiguration::withPointSize(wanted, ImageSymbolWeight::Regular)
                )
            );
        }
    }
}

// MARK: Choice

std::shared_ptr<BaseSwitch>
BaseSwitch::create(const std::vector<std::string> &names, std::function<void(size_t)> choose) {
    std::shared_ptr<BaseSwitch> view(new BaseSwitch);
    view->setBackgroundColor(Color::tertiarySystemFill());
    view->layer()->setCornerRadius(choiceRadius);
    for (size_t index = 0; index < names.size(); ++index) {
        const auto part = std::make_shared<Control>();
        part->setAccessibilityLabel(names[index]);
        part->layer()->setCornerRadius(choiceRadius);
        const auto label = std::make_shared<Label>();
        label->setText(names[index]);
        label->setFont(Font::systemFont(12, FontWeight::Medium));
        label->setTextAlignment(TextAlignment::Center);
        label->setUserInteractionEnabled(false);
        part->addSubview(label);
        part->addAction([choose, index](const auto &) { choose(index); }, ControlEvent::TouchUpInside);
        view->addSubview(part);
        view->parts_.push_back(part);
        if (index > 0) {
            view->lines_.push_back(std::make_shared<View>());
            view->lines_.back()->setBackgroundColor(Color::separator());
            view->addSubview(view->lines_.back());
        }
    }
    return view;
}

void BaseSwitch::setChosen(size_t chosen) {
    for (size_t index = 0; index < parts_.size(); ++index) {
        const bool isChosen = index == chosen;
        parts_[index]->setBackgroundColor(isChosen ? fillOf(KeyStyle::Operator) : Color::clear());
        parts_[index]->setAccessibilityTraits(
            isChosen ? AccessibilityTraits::Button | AccessibilityTraits::Selected
                     : AccessibilityTraits::Button
        );
        if (index > 0) {
            lines_[index - 1]->setHidden(isChosen || index - 1 == chosen);
        }
    }
}

void BaseSwitch::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double step = size.width / static_cast<double>(parts_.size());
    for (size_t index = 0; index < parts_.size(); ++index) {
        const double start = step * static_cast<double>(index);
        parts_[index]->setFrame({start, 0, step, size.height});
        parts_[index]->subviews().front()->setFrame(parts_[index]->bounds());
        if (index > 0) {
            lines_[index - 1]->setFrame({start - 0.5, 5, 1, size.height - 10});
        }
    }
}

// MARK: Bits

std::shared_ptr<BitsView> BitsView::create(std::function<void(int)> flip) {
    std::shared_ptr<BitsView> view(new BitsView);
    auto *self = view.get();
    self->flip_ = std::move(flip);
    self->setAccessibilityLabel(tr("Binary"));
    for (auto &digit : self->digits_) {
        digit = std::make_shared<Label>();
        digit->setFont(Font::systemFont(11));
        digit->setTextAlignment(TextAlignment::Center);
        digit->setIsAccessibilityElement(false);
        self->addSubview(digit);
    }
    for (const int place : {63, 47, 32, 31, 15, 0}) {
        const auto label = std::make_shared<Label>();
        label->setFont(Font::systemFont(9, FontWeight::Semibold));
        label->setTextColor(Color::label());
        label->setText(std::to_string(place));
        label->setTextAlignment(place % 32 == 0 ? TextAlignment::Right : TextAlignment::Left);
        label->setIsAccessibilityElement(false);
        self->addSubview(label);
        self->places_.emplace_back(place, label);
    }
    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(view, &BitsView::press);
    self->addGestureRecognizer(tap);
    self->setBits(0);
    return view;
}

void BitsView::setBits(uint64_t bits) {
    for (size_t bit = 0; bit < digits_.size(); ++bit) {
        const bool isSet = bits >> bit & 1;
        digits_[bit]->setText(isSet ? "1" : "0");
        digits_[bit]->setTextColor(isSet ? Color::label() : Color::secondaryLabel());
    }
}

void BitsView::press(TapGestureRecognizer &tap) {
    const auto point = tap.locationInView(shared_from_this());
    for (int bit = 0; point && bit < 64; ++bit) {
        const auto frame = frameOf(bit);
        if (point->x >= frame.origin.x && point->x < frame.origin.x + frame.size.width &&
            point->y >= frame.origin.y && point->y < frame.origin.y + frame.size.height) {
            flip_(bit);
            return;
        }
    }
}

lightmorph::Rect BitsView::frameOf(int bit) const {
    // Two rows of eight groups of four, with a gap between each two of them that is as wide as three.
    const int column = 31 - bit % 32;
    const double digit = bounds().size.width / (32 + 7 * 3);
    const double height = bounds().size.height / 2;
    return {(column + column / 4 * 3) * digit, bit >= 32 ? 0 : height, digit, height};
}

Point BitsView::pointOf(int bit) const {
    const auto frame = frameOf(bit);
    return {frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2};
}

void BitsView::layoutSubviews() {
    View::layoutSubviews();
    constexpr double digitHeight = 15;
    for (int bit = 0; bit < 64; ++bit) {
        auto frame = frameOf(bit);
        // Wider than its place, or it would not be drawn whole.
        frame.origin.x -= 3;
        frame.size = {frame.size.width + 6, digitHeight};
        digits_[static_cast<size_t>(bit)]->setFrame(frame);
    }
    for (const auto &[place, label] : places_) {
        const auto frame = frameOf(place);
        const double end = frame.origin.x + frame.size.width;
        label->setFrame(
            {place % 32 == 0 ? end - 20 : frame.origin.x, frame.origin.y + digitHeight - 1, 20, 12}
        );
    }
}

// MARK: Past

std::shared_ptr<PastView> PastView::create(Handlers handlers) {
    std::shared_ptr<PastView> view(new PastView);
    view->handlers_ = std::move(handlers);
    view->setBackgroundColor(tintedGray(27, 0.13));
    view->scroll_ = std::make_shared<ScrollView>();
    view->scroll_->setAlwaysBounceVertical(true);
    view->addSubview(view->scroll_);
    view->nothing_ = std::make_shared<Label>();
    view->nothing_->setText(tr("No History"));
    view->nothing_->setFont(Font::systemFont(12));
    view->nothing_->setTextColor(Color::secondaryLabel());
    view->nothing_->setTextAlignment(TextAlignment::Center);
    view->addSubview(view->nothing_);
    view->line_ = std::make_shared<View>();
    view->line_->setBackgroundColor(Color::separator());
    view->addSubview(view->line_);
    return view;
}

void PastView::show(const std::vector<PastCalculation> &past, int64_t now) {
    if (past == past_) {
        return;
    }
    past_ = past;
    for (const auto &row : rows_) {
        row->removeFromSuperview();
    }
    for (const auto &[index, day] : days_) {
        day->removeFromSuperview();
    }
    rows_.clear();
    days_.clear();
    std::string last;
    for (size_t index = 0; index < past_.size(); ++index) {
        const auto &[time, record] = past_[index];
        if (const std::string day = dayText(time, now); day != last) {
            last = day;
            const auto label = std::make_shared<Label>();
            label->setText(day);
            label->setFont(Font::systemFont(11, FontWeight::Semibold));
            label->setTextColor(Color::secondaryLabel());
            scroll_->addSubview(label);
            days_.emplace_back(index, label);
            const auto line = std::make_shared<View>();
            line->setBackgroundColor(Color::separator());
            label->addSubview(line);
        }
        const Formula formula = handlers_.formula(record);
        const auto row = std::make_shared<Control>();
        row->layer()->setCornerRadius(8);
        row->setAccessibilityLabel(textOf(formula) + " = " + record.result);
        const auto above = FormulaView::create(11, FormulaView::Side::Left, Color::secondaryLabel());
        above->setFormula(formula);
        row->addSubview(above);
        const auto below = FormulaView::create(12, FormulaView::Side::Left, Color::label(), 0.7);
        below->setFormula({{record.result}});
        row->addSubview(below);
        const auto line = std::make_shared<View>();
        line->setBackgroundColor(Color::separator());
        row->addSubview(line);
        row->addAction(
            [this, index](const auto &) {
                // It may take away the one that was pressed.
                const auto open = handlers_.open;
                open(index);
            },
            ControlEvent::TouchUpInside
        );
        row->addInteraction(
            std::make_shared<ContextMenuInteraction>(std::static_pointer_cast<PastView>(shared_from_this()))
        );
        scroll_->addSubview(row);
        rows_.push_back(row);
    }
    nothing_->setHidden(!past_.empty());
    setNeedsLayout();
}

void PastView::setTop(double top) {
    if (top_ != top) {
        top_ = top;
        setNeedsLayout();
    }
}

std::shared_ptr<ContextMenuConfiguration>
PastView::configurationForMenuAtLocation(ContextMenuInteraction &interaction, Point) {
    const auto row = std::ranges::find(rows_, interaction.view());
    if (row == rows_.end()) {
        return nullptr;
    }
    const auto index = static_cast<size_t>(row - rows_.begin());
    return ContextMenuConfiguration::create(
        "past", [this, index, record = past_[index].record](const auto &) {
            const auto add = [](const char *title, const char *image, std::function<void()> act) {
                return Action::create(
                    title,
                    Image::systemNamed(
                        image, ImageSymbolConfiguration::withPointSize(14, ImageSymbolWeight::Medium)
                    ),
                    "",
                    [act = std::move(act)](Action &) { act(); }
                );
            };
            const auto remove = add(tr("Delete"), "trash", [this, index] {
                const auto act = handlers_.remove;
                act(index);
            });
            remove->setAttributes(MenuElementAttributes::Destructive);
            return Menu::create(
                {add(tr("Copy Expression"),
                     "doc.on.doc",
                     [this, record] { handlers_.copy(Calculation::plainExpression(record)); }),
                 add(tr("Copy Result"),
                     "doc.on.doc",
                     [this, record] { handlers_.copy(Calculation::plainResult(record)); }),
                 remove}
            );
        }
    );
}

void PastView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double pixel = 1 / std::max(1.0, traitCollection().displayScale);
    line_->setFrame({size.width - pixel, 0, pixel, size.height});
    nothing_->setFrame({0, top_, size.width, 40});
    scroll_->setFrame({0, top_, size.width - pixel, std::max(0.0, size.height - top_)});
    const double width = size.width - 2 * rowMargin;
    double y = 0;
    auto day = days_.begin();
    for (size_t index = 0; index < rows_.size(); ++index) {
        if (day != days_.end() && day->first == index) {
            day->second->setFrame({rowMargin + rowInset, y, width - rowInset, dayLine});
            day->second->subviews().back()->setFrame({-rowMargin - rowInset, dayLine - 0.5, size.width, 0.5});
            y += dayHeight;
            ++day;
        }
        rows_[index]->setFrame({rowMargin, y, width, rowHeight});
        rows_[index]->subviews()[0]->setFrame({rowInset, 16, width - 2 * rowInset, 16});
        rows_[index]->subviews()[1]->setFrame({rowInset, 31, width - 2 * rowInset, 16});
        const bool isLast =
            index + 1 == rows_.size() ||
            std::ranges::any_of(days_, [index](const auto &each) { return each.first == index + 1; });
        rows_[index]->subviews()[2]->setFrame(
            {rowInset, rowHeight - 0.5, width - 2 * rowInset, isLast ? 0 : 0.5}
        );
        y += rowHeight;
    }
    scroll_->setContentSize({size.width - pixel, y + rowMargin});
}

} // namespace dewmorph
