//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Calculator/PastCalculations.h"
#include "Morphglass/Colors/Color.h"
#include "Morphglass/Menus/ContextMenuInteraction/ContextMenuInteraction.h"
#include "Morphglass/Text/Font/Font.h"
#include "Morphglass/Views/Control/Control.h"
#include <array>
#include <functional>

namespace morphglass {
class ImageView;
class Label;
class ScrollView;
class ShapeView;
class TapGestureRecognizer;
} // namespace morphglass

namespace dewmorph {

// A calculation in one line, with its powers raised. It gets smaller to fit, and what still does not is lost
// at its beginning, as what is written goes at its end.
class FormulaView final : public morphglass::View {
    public:
    enum class Side : uint8_t { Left, Middle, Right };

    static std::shared_ptr<FormulaView>
    create(double size, Side side, const morphglass::Color &color, double leastScale = 1);

    void setFormula(const Formula &formula);

    void setSize(double size);

    void setColor(const morphglass::Color &color);

    protected:
    void layoutSubviews() override;

    private:
    FormulaView() = default;

    void showColors();

    Formula formula_;
    double size_ = 0;
    double leastScale_ = 1;
    Side side_ = Side::Right;
    morphglass::Color color_ = morphglass::Color::label();
    std::vector<std::shared_ptr<morphglass::Label>> labels_;
};

// One of the keys, as round as its shorter side.
class CalculatorKey final : public morphglass::Control {
    public:
    static std::shared_ptr<CalculatorKey> create(const std::string &name);

    // What it does, which another one can take the place of.
    void setName(const std::string &name);

    const std::string &name() const {
        return name_;
    }

    void setFace(const Formula &face);

    // As any other function, among those of a programmer.
    void setQuiet();

    // As one that stays pressed.
    void setLit(bool isLit);

    // As if it had been pressed, when it is the keyboard that does.
    void flash();

    protected:
    void layoutSubviews() override;

    void stateDidChange() override;

    private:
    CalculatorKey() = default;

    void showStyle();

    std::string name_;
    bool isLit_ = false;
    bool isQuiet_ = false;
    bool wasHighlighted_ = false;
    double iconSize_ = 0;
    std::shared_ptr<morphglass::ShapeView> shape_;
    std::shared_ptr<morphglass::View> light_;
    std::shared_ptr<FormulaView> face_;
    std::shared_ptr<morphglass::ImageView> icon_;
};

// A few to choose one of, in orange as that of a Mac.
class BaseSwitch final : public morphglass::View {
    public:
    static std::shared_ptr<BaseSwitch>
    create(const std::vector<std::string> &names, std::function<void(size_t index)> choose);

    void setChosen(size_t chosen);

    protected:
    void layoutSubviews() override;

    private:
    BaseSwitch() = default;

    std::vector<std::shared_ptr<morphglass::Control>> parts_;
    std::vector<std::shared_ptr<morphglass::View>> lines_;
};

// The 64 of a number, that a press changes.
class BitsView final : public morphglass::View {
    public:
    static std::shared_ptr<BitsView> create(std::function<void(int bit)> flip);

    void setBits(uint64_t bits);

    // The middle of one, for whom presses it.
    lightmorph::Point pointOf(int bit) const;

    protected:
    void layoutSubviews() override;

    private:
    BitsView() = default;

    void press(morphglass::TapGestureRecognizer &tap);

    lightmorph::Rect frameOf(int bit) const;

    std::function<void(int)> flip_;
    std::array<std::shared_ptr<morphglass::Label>, 64> digits_;
    std::vector<std::pair<int, std::shared_ptr<morphglass::Label>>> places_;
};

// What was calculated before, by days.
class PastView final : public morphglass::View, public morphglass::ContextMenuInteractionDelegate {
    public:
    struct Handlers {
        std::function<Formula(const Calculation::Record &record)> formula;
        std::function<void(size_t index)> open;
        std::function<void(const std::string &text)> copy;
        std::function<void(size_t index)> remove;
    };

    static std::shared_ptr<PastView> create(Handlers handlers);

    void show(const std::vector<PastCalculation> &past, int64_t now);

    // Under the bar.
    void setTop(double top);

    const std::vector<std::shared_ptr<morphglass::Control>> &rows() const {
        return rows_;
    }

    std::shared_ptr<morphglass::ContextMenuConfiguration> configurationForMenuAtLocation(
        morphglass::ContextMenuInteraction &interaction, lightmorph::Point location
    ) override;

    protected:
    void layoutSubviews() override;

    private:
    PastView() = default;

    Handlers handlers_;
    double top_ = 0;
    std::vector<PastCalculation> past_;
    std::shared_ptr<morphglass::ScrollView> scroll_;
    std::shared_ptr<morphglass::Label> nothing_;
    std::shared_ptr<morphglass::View> line_;
    std::vector<std::shared_ptr<morphglass::Control>> rows_;
    // Over the row that each one goes before.
    std::vector<std::pair<size_t, std::shared_ptr<morphglass::Label>>> days_;
};

} // namespace dewmorph
