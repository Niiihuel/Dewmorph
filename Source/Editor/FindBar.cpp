//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Editor/FindBar.h"
#include "Appearance/Accent.h"
#include "Language/Language.h"
#include "Files/FilesParts.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TextField/TextField.h"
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
constexpr double boxSide = 14;
constexpr double ring = 2;
constexpr double buttonMargin = 10;

std::shared_ptr<Label> makeLabel(const char *text, double size) {
    const auto label = std::make_shared<Label>();
    label->setText(text);
    label->setFont(Font::systemFont(size));
    label->setTextAlignment(TextAlignment::Center);
    label->setUserInteractionEnabled(false);
    return label;
}

double widthOf(const Control &button) {
    return std::ceil(button.subviews().front()->sizeThatFits({}).width) + 2 * buttonMargin;
}

} // namespace

class FindBar::Field final : public TextField {
    public:
    std::function<void(bool isShifted)> enter;
    std::function<void()> leave;

    using TextField::setContentInsets;

    bool handleKeyEvent(const KeyEvent &event) override {
        if (event.pressed && !hasMarkedText() && (event.key == Key::Return || event.key == Key::Escape)) {
            event.key == Key::Return ? enter(event.modifiers & Shift) : leave();
            return true;
        }
        return TextField::handleKeyEvent(event);
    }
};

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
    for (size_t index = 0; index < self->fields_.size(); ++index) {
        const auto field = std::make_shared<Field>();
        const char *name = index ? tr("Replace") : tr("Find");
        field->setBorderStyle(TextFieldBorderStyle::None);
        field->setFont(Font::systemFont(11));
        field->setPlaceholder(name);
        field->setAccessibilityLabel(name);
        field->setContentInsets(index ? 10 : 25, 8);
        field->setBackgroundColor(windowField());
        field->layer()->setCornerRadius(side / 2);
        // In a look of its own around it, as the one that is being written in has.
        const auto halo = std::make_shared<View>();
        halo->layer()->setCornerRadius(side / 2 + ring);
        halo->setBackgroundColor(Color::separator());
        self->addSubview(halo);
        field->addAction(
            [halo](const auto &) { halo->setBackgroundColor(accentColor().withAlphaComponent(0.6F)); },
            ControlEvent::EditingDidBegin
        );
        field->addAction(
            [halo](const auto &) { halo->setBackgroundColor(Color::clear()); }, ControlEvent::EditingDidEnd
        );
        halo->setBackgroundColor(Color::clear());
        field->enter = [self, index](bool isShifted) {
            index ? self->replace(false) : self->next(isShifted);
        };
        field->leave = [self] { self->close(); };
        self->addSubview(field);
        self->fields_[index] = field;
    }
    self->fields_[0]->addAction([self](const auto &) { self->search(); }, ControlEvent::EditingChanged);
    const auto glass = makeSymbol("magnifyingglass", 10, Color::secondaryLabel());
    glass->setUserInteractionEnabled(false);
    glass->setFrame({inset, 0, 12, side});
    self->fields_[0]->addSubview(glass);
    self->count_ = makeLabel("", 11);
    self->count_->setTextColor(Color::secondaryLabel());
    self->count_->setTextAlignment(TextAlignment::Right);
    self->fields_[0]->addSubview(self->count_);

    self->previous_ = self->addButton(tr("Previous"), "chevron.backward", [self] { self->next(true); });
    self->next_ = self->addButton(tr("Next"), "chevron.forward", [self] { self->next(false); });
    self->between_ = std::make_shared<View>();
    self->between_->setBackgroundColor(Color::separator());
    self->addSubview(self->between_);
    self->done_ = self->addButton(tr("Done"), nullptr, [self] { self->close(); });
    self->replace_ = self->addButton(tr("Replace"), nullptr, [self] { self->replace(false); });
    self->replaceAll_ = self->addButton(tr("All"), nullptr, [self] { self->replace(true); });

    self->choice_ = std::make_shared<Control>();
    self->choice_->setAccessibilityLabel(tr("Replace"));
    const auto box = std::make_shared<View>();
    box->setUserInteractionEnabled(false);
    box->layer()->setCornerRadius(4);
    self->choice_->addSubview(box);
    self->mark_ = makeSymbol("checkmark", 9, Color::white());
    box->addSubview(self->mark_);
    self->choiceName_ = makeLabel(tr("Replace"), 11);
    self->choice_->addSubview(self->choiceName_);
    self->choice_->addAction(
        [self](const auto &) {
            self->isReplacing_ = !self->isReplacing_;
            self->update();
            self->changeHeight_();
        },
        ControlEvent::TouchUpInside
    );
    self->addSubview(self->choice_);
    self->line_ = std::make_shared<View>();
    self->line_->setBackgroundColor(windowLine());
    self->addSubview(self->line_);
    self->update();
    return bar;
}

std::shared_ptr<Control>
FindBar::addButton(const char *title, const char *symbol, std::function<void()> act) {
    const auto button = std::make_shared<Control>();
    button->setAccessibilityLabel(title);
    button->setBackgroundColor(Color::tertiarySystemFill());
    button->layer()->setCornerRadius(5);
    if (symbol) {
        button->addSubview(makeSymbol(symbol, 9, Color::label()));
    } else {
        button->addSubview(makeLabel(title, 11));
    }
    button->addAction([act = std::move(act)](const auto &) { act(); }, ControlEvent::TouchUpInside);
    addSubview(button);
    return button;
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
    for (const auto &button : {previous_, next_, replace_, replaceAll_}) {
        button->setEnabled(found > 0);
        button->subviews().front()->setAlpha(found > 0 ? 1 : 0.35);
    }
    choice_->setHidden(!text_->isEditable());
    choice_->subviews().front()->setBackgroundColor(
        isReplacing_ ? accentColor() : Color::tertiarySystemFill()
    );
    choice_->setAccessibilityTraits(
        isReplacing_ ? AccessibilityTraits::Button | AccessibilityTraits::Selected
                     : AccessibilityTraits::Button
    );
    mark_->setHidden(!isReplacing_);
    setNeedsLayout();
}

void FindBar::layoutSubviews() {
    View::layoutSubviews();
    const double width = bounds().size.width;
    const double name = std::ceil(choiceName_->sizeThatFits({}).width);
    double end = width - inset;
    const double choice = boxSide + gap + name;
    choice_->setFrame({end - choice, top, choice, side});
    choice_->subviews().front()->setFrame({0, (side - boxSide) / 2, boxSide, boxSide});
    mark_->setFrame({0, 0, boxSide, boxSide});
    choiceName_->setFrame({boxSide + gap, 0, name, side});
    end -= choice + gap;
    const double done = std::max(doneWidth, widthOf(*done_));
    done_->setFrame({end - done, top, done, side});
    end -= done + gap;
    next_->setFrame({end - stepWidth, top, stepWidth, side});
    previous_->setFrame({end - 2 * stepWidth, top, stepWidth, side});
    between_->setFrame({end - stepWidth - 0.5, top + 5, 1, side - 10});
    end -= 2 * stepWidth + gap;
    const auto place = [&](size_t index, double y) {
        fields_[index]->setFrame({inset, y, std::max(0.0, end - inset), side});
        const auto &all = subviews();
        const auto halo = *(std::ranges::find(all, std::static_pointer_cast<View>(fields_[index])) - 1);
        halo->setFrame({inset - ring, y - ring, std::max(0.0, end - inset) + 2 * ring, side + 2 * ring});
    };
    place(0, top);
    place(1, top + rowsStep);
    count_->setFrame({std::max(0.0, end - inset - 110), 0, 100, side});
    const double one = widthOf(*replace_);
    replace_->setFrame({end + gap, top + rowsStep, one, side});
    replaceAll_->setFrame({end + gap + one + gap, top + rowsStep, widthOf(*replaceAll_), side});
    for (const auto &button : {previous_, next_, done_, replace_, replaceAll_}) {
        button->subviews().front()->setFrame(button->bounds());
    }
    line_->setFrame({0, height() - 0.5, width, 0.5});
}

} // namespace dewmorph
