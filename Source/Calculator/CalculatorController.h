//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Calculator/CalculatorViews.h"
#include "Calculator/Units.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Services/Kept.h"

namespace morphglass {
class BarButtonItem;
class Button;
class Menu;
class SegmentedControl;
} // namespace morphglass

namespace dewmorph {

struct CalculatorActions {
    // The least that the window can be, and what it has from now on.
    std::function<void(lightmorph::Size least, lightmorph::Size size)> resize;
    std::function<void()> close;
};

// The calculator of a Mac: basic, scientific and that of a programmer, which can convert from a unit to
// another, with what was calculated before at its side.
class CalculatorController final : public morphglass::ViewController,
                                   public morphglass::ContextMenuInteractionDelegate {
    public:
    enum class Mode : uint8_t { Basic, Scientific, Programmer };

    static std::shared_ptr<morphglass::NavigationController>
    create(const std::shared_ptr<CalculatorController> &calculator);

    // In the folder is what is kept from one time to the next.
    explicit CalculatorController(CalculatorActions actions, std::filesystem::path folder = keptFolder());

    // Of the window, for what is seen in it.
    lightmorph::Size usualSize() const;

    // One of the keys, or of what the menu has.
    void press(const std::string &key);

    void setMode(Mode mode);

    void setConverting(bool isConverting);

    void setShowsPast(bool shows);

    void setShowsBits(bool shows);

    Mode mode() const {
        return mode_;
    }

    const Calculation &calculation() const {
        return calculation_;
    }

    const std::vector<PastCalculation> &past() const {
        return past_;
    }

    // The other one of the two that are converted.
    std::string converted() const;

    std::shared_ptr<CalculatorKey> key(const std::string &name) const;

    const std::shared_ptr<PastView> &pastView() const {
        return pastView_;
    }

    const std::shared_ptr<BitsView> &bits() const {
        return bits_;
    }

    std::shared_ptr<morphglass::ContextMenuConfiguration> configurationForMenuAtLocation(
        morphglass::ContextMenuInteraction &interaction, lightmorph::Point location
    ) override;

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    private:
    class Window;

    bool type(const morphglass::KeyEvent &event);

    void addKeys(morphglass::ViewController &window);

    void makeKeys();

    void placeKeys(lightmorph::Rect room, size_t columns);

    // Where the keys begin, in a window of the usual size.
    double usualTop() const;

    void update();

    void updateBar();

    void updateMenu();

    void changeSize();

    // What is asked of the calculator besides its keys, with what it changes.
    void change(const std::function<void()> &change);

    void copy();

    void paste();

    void restore(size_t index);

    // Writes in the other one of the two.
    void swap(bool isUpper);

    void setUnit(bool isUpper, size_t kind, size_t unit);

    std::shared_ptr<morphglass::Menu> unitMenu(bool isUpper);

    void save();

    const CalculatorActions actions_;
    const std::filesystem::path folder_;
    Calculation calculation_;
    Mode mode_ = Mode::Basic;
    bool isSecond_ = false;
    bool isConverting_ = false;
    bool showsPast_ = false;
    bool showsBits_ = true;
    bool isUnicode_ = false;
    std::vector<PastCalculation> past_;
    // The kind of the units, the upper one, the lower one, and which of them is written.
    size_t unitKind_;
    std::array<size_t, 2> units_{0, 1};
    size_t written_ = 0;

    std::vector<std::shared_ptr<CalculatorKey>> keys_;
    std::shared_ptr<morphglass::View> display_;
    std::shared_ptr<FormulaView> above_;
    std::shared_ptr<FormulaView> shown_;
    std::shared_ptr<morphglass::Label> radians_;
    std::shared_ptr<morphglass::View> line_;
    std::array<std::shared_ptr<morphglass::Control>, 2> fields_;
    std::array<std::shared_ptr<FormulaView>, 2> values_;
    std::array<std::shared_ptr<morphglass::Button>, 2> unitButtons_;
    std::shared_ptr<morphglass::Control> swap_;
    std::shared_ptr<morphglass::View> middle_;
    std::shared_ptr<morphglass::Label> character_;
    std::shared_ptr<morphglass::SegmentedControl> code_;
    std::shared_ptr<morphglass::SegmentedControl> base_;
    std::shared_ptr<morphglass::Button> bitsButton_;
    std::shared_ptr<BitsView> bits_;
    std::shared_ptr<PastView> pastView_;
    std::shared_ptr<morphglass::BarButtonItem> menuButton_;
};

} // namespace dewmorph
