//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Editor/FindBar.h"
#include "Appearance/Accent.h"
#include "Language/Language.h"
#include "Files/FilesParts.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SearchTextField/SearchTextField.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TextView/TextView.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

// Those of a Mac.
constexpr double rowHeight = 32;
constexpr double rowsStep = 27;
constexpr double inset = 7;
constexpr double top = 5;
constexpr double side = 22;
constexpr double gap = 6;
constexpr double stepWidth = 22;
constexpr double doneWidth = 49.5;
constexpr double ring = 2;
constexpr double textSize = 11;
constexpr double radius = 5;
// The kit's has text of 13 points.
constexpr double choiceScale = 11.0 / 13;

// A field of the kit that tells of these two keys.
template <typename Kind> class Keyed final : public Kind {
    public:
    std::function<void(bool isShifted)> enter;
    std::function<void()> leave;

    bool handleKeyEvent(const KeyEvent &event) override {
        if (event.pressed && !this->hasMarkedText() &&
            (event.key == Key::Return || event.key == Key::Escape)) {
            event.key == Key::Return ? enter(event.modifiers & Shift) : leave();
            return true;
        }
        return Kind::handleKeyEvent(event);
    }
};

std::shared_ptr<const Image> arrow(const char *name) {
    return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(9, ImageSymbolWeight::Medium));
}

// The replacement has no magnifying glass, and begins where its glass leaves off.
class ReplacementField : public TextField {
    public:
    ReplacementField() {
        setContentInsets(10, 8);
    }
};

} // namespace

std::shared_ptr<FindBar>
FindBar::create(const std::shared_ptr<TextView> &text, std::function<void()> changeHeight) {
    std::shared_ptr<FindBar> bar(new FindBar);
    auto *self = bar.get();
    self->text_ = text;
    self->changeHeight_ = std::move(changeHeight);
    self->session_ = FindInteraction::forTextView(text)->session();
    self->setBackgroundColor(windowBar());
    self->setClipsToBounds(true);
    self->setHidden(true);
    const auto add = [self](size_t index, const auto &field, const char *name, auto enter) {
        field->setBorderStyle(TextFieldBorderStyle::None);
        field->setFont(Font::systemFont(textSize));
        field->setPlaceholder(name);
        field->setAccessibilityLabel(name);
        field->setBackgroundColor(windowField());
        field->layer()->setCornerRadius(side / 2);
        // In a look of its own around it, as the one that is being written in has.
        const auto halo = std::make_shared<View>();
        halo->layer()->setCornerRadius(side / 2 + ring);
        self->addSubview(halo);
        field->addAction(
            [halo](const auto &) { halo->setBackgroundColor(accentColor().withAlphaComponent(0.6F)); },
            ControlEvent::EditingDidBegin
        );
        field->addAction(
            [halo](const auto &) { halo->setBackgroundColor(Color::clear()); }, ControlEvent::EditingDidEnd
        );
        field->enter = std::move(enter);
        field->leave = [self] { self->close(); };
        self->addSubview(field);
        self->fields_[index] = field;
    };
    const auto looked = std::make_shared<Keyed<SearchTextField>>();
    looked->setSymbolPointSize(textSize);
    // How many there are is in its place.
    looked->setClearButtonMode(TextFieldViewMode::Never);
    self->count_ = std::make_shared<Label>();
    self->count_->setFont(Font::systemFont(textSize));
    self->count_->setTextColor(Color::secondaryLabel());
    looked->setRightView(self->count_);
    add(0, looked, tr("Find"), [self](bool isShifted) { self->next(isShifted); });
    looked->addAction([self](const auto &) { self->search(); }, ControlEvent::EditingChanged);
    add(1, std::make_shared<Keyed<ReplacementField>>(), tr("Replace"), [self](bool) {
        self->replace(false);
    });

    self->steps_ = std::make_shared<SegmentedControl>();
    self->steps_->setPreferredStyle(SegmentedControlStyle::Mac);
    self->steps_->setMomentary(true);
    self->steps_->setSegments(
        {{.title = tr("Previous"), .image = arrow("chevron.backward")},
         {.title = tr("Next"), .image = arrow("chevron.forward")}}
    );
    self->steps_->addAction(
        [self](const auto &) {
            if (const auto step = self->steps_->selectedSegmentIndex()) {
                self->next(*step == 0);
            }
        },
        ControlEvent::ValueChanged
    );
    self->addSubview(self->steps_);
    self->done_ = makeTextButton(tr("Done"), textSize, radius, [self] { self->close(); });
    self->replace_ = makeTextButton(tr("Replace"), textSize, radius, [self] { self->replace(false); });
    self->replaceAll_ = makeTextButton(tr("All"), textSize, radius, [self] { self->replace(true); });
    self->choice_ = std::make_shared<Switch>();
    self->choice_->setPreferredStyle(SwitchStyle::Checkbox);
    self->choice_->setTitle(tr("Replace"));
    self->choice_->setAccessibilityLabel(tr("Replace"));
    self->choice_->setOnTintColor(accentColor());
    self->choice_->setTransform(lightmorph::Transform3D::scale(choiceScale, choiceScale));
    self->choice_->addAction(
        [self](const auto &) {
            self->isReplacing_ = self->choice_->isOn();
            self->update();
            self->changeHeight_();
        },
        ControlEvent::ValueChanged
    );
    for (const std::shared_ptr<View> &each :
         std::initializer_list<std::shared_ptr<View>>{self->done_, self->replace_, self->replaceAll_, self->choice_}) {
        self->addSubview(each);
    }
    self->line_ = std::make_shared<View>();
    self->line_->setBackgroundColor(windowLine());
    self->addSubview(self->line_);
    self->update();
    return bar;
}

double FindBar::height() const {
    return !isOpen_ ? 0 : rowHeight + (isReplacing_ ? rowsStep : 0);
}

void FindBar::open(bool replaces) {
    isReplacing_ = (replaces || isReplacing_) && text_->isEditable();
    isOpen_ = true;
    setHidden(false);
    // What is selected is what is looked for, if it is in one line.
    const std::string selected = text_->textInRange(text_->selectedTextRange());
    if (!selected.empty() && selected.find('\n') == std::string::npos) {
        fields_[0]->setText(selected);
    }
    search();
    changeHeight_();
    fields_[0]->becomeFirstResponder();
    fields_[0]->setSelectedTextRange({0, fields_[0]->textLength()});
}

void FindBar::close() {
    if (isOpen_) {
        isOpen_ = false;
        setHidden(true);
        session_->end();
        changeHeight_();
        text_->becomeFirstResponder();
    }
}

void FindBar::search() {
    session_->search(std::string(fields_[0]->text()), {});
    update();
}

void FindBar::next(bool backwards) {
    session_->highlightNext(backwards);
}

void FindBar::replace(bool all) {
    if (text_->isEditable()) {
        const std::string text(fields_[1]->text());
        all ? session_->replaceAll(text) : session_->replaceCurrent(text);
    }
}

void FindBar::textDidChange() {
    if (isOpen_) {
        search();
    }
}

void FindBar::update() {
    const size_t found = session_->resultCount();
    const bool isWritten = !fields_[0]->text().empty();
    count_->setText(isWritten ? found ? std::to_string(found) : tr("Not Found") : "");
    for (const std::shared_ptr<Control> &control :
         std::initializer_list<std::shared_ptr<Control>>{steps_, replace_, replaceAll_}) {
        control->setEnabled(found > 0);
    }
    choice_->setHidden(!text_->isEditable());
    choice_->setOn(isReplacing_);
    fields_[0]->setNeedsLayout();
    setNeedsLayout();
}

void FindBar::layoutSubviews() {
    View::layoutSubviews();
    const double width = bounds().size.width;
    double end = width - inset;
    const auto choice = choice_->sizeThatFits({});
    choice_->setBounds({0, 0, choice.width, choice.height});
    choice_->setCenter({end - choice.width * choiceScale / 2, top + side / 2});
    end -= std::ceil(choice.width * choiceScale) + gap;
    const auto widthOf = [](const Button &button) { return std::ceil(button.sizeThatFits({}).width); };
    const double done = std::max(doneWidth, widthOf(*done_));
    done_->setFrame({end - done, top, done, side});
    end -= done + gap;
    steps_->setFrame({end - 2 * stepWidth, top, 2 * stepWidth, side});
    end -= 2 * stepWidth + gap;
    const auto place = [&](size_t index, double y) {
        fields_[index]->setFrame({inset, y, std::max(0.0, end - inset), side});
        const auto &all = subviews();
        const auto halo = *(std::ranges::find(all, std::static_pointer_cast<View>(fields_[index])) - 1);
        halo->setFrame({inset - ring, y - ring, std::max(0.0, end - inset) + 2 * ring, side + 2 * ring});
    };
    place(0, top);
    place(1, top + rowsStep);
    const double one = widthOf(*replace_);
    replace_->setFrame({end + gap, top + rowsStep, one, side});
    replaceAll_->setFrame({end + gap + one + gap, top + rowsStep, widthOf(*replaceAll_), side});
    line_->setFrame({0, height() - 0.5, width, 0.5});
}

} // namespace dewmorph
