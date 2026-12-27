//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Menus/MenuPanel.h"
#include "Island/Rim.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Status/StatusIcons.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

// After the menus of a Mac's menu bar.
constexpr double cornerRadius = 16;
constexpr double margin = 6;
constexpr double textInset = 10;
constexpr double textSize = 13;
constexpr double smallTextSize = 11;
constexpr double rowRadius = cornerRadius - margin;
constexpr double circleSide = 26;
constexpr double circleSymbol = 13;
constexpr double textAfterCircle = 44;
constexpr double markSide = 16;
constexpr double markSymbol = 11;
constexpr double switchScale = 0.72;
constexpr double fieldHeight = 28;

Color white(double alpha) {
    return Color::white().withAlphaComponent(alpha);
}

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, double alpha) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(white(alpha));
    label->setUserInteractionEnabled(false);
    return label;
}

} // namespace

class MenuPanel::Line : public Control {
    public:
    virtual double height() const = 0;

    virtual void install() = 0;

    void setItem(const MenuItem &item) {
        item_ = item;
        setEnabled(item.isEnabled);
        update();
        setNeedsLayout();
    }

    const MenuItem &item() const {
        return item_;
    }

    protected:
    virtual void update() {}

    MenuItem item_;
};

// The ones that are not pressed: a title, a header, or the line between two groups.
class MenuPanel::TextLine final : public Line {
    public:
    double height() const override {
        switch (item_.kind) {
            case MenuItem::Kind::Title:
                return 32;
            case MenuItem::Kind::Header:
                return 22;
            default:
                return 11;
        }
    }

    void install() override {
        title_ = makeLabel(textSize, FontWeight::Semibold, 1);
        detail_ = makeLabel(textSize, FontWeight::Regular, 0.6);
        detail_->setTextAlignment(TextAlignment::Right);
        line_ = std::make_shared<View>();
        line_->setBackgroundColor(white(0.14));
        addSubview(title_);
        addSubview(detail_);
        addSubview(line_);
    }

    protected:
    void update() override {
        const bool isHeader = item_.kind == MenuItem::Kind::Header;
        title_->setFont(
            isHeader ? Font::systemFont(smallTextSize, FontWeight::Medium)
                     : Font::systemFont(textSize, FontWeight::Semibold)
        );
        title_->setTextColor(white(isHeader ? 0.6 : 1));
        title_->setText(item_.title);
        detail_->setText(item_.detail);
        line_->setHidden(item_.kind != MenuItem::Kind::Line);
        if (item_.action && !switch_) {
            switch_ = std::make_shared<Switch>();
            // As a Mac has them.
            switch_->setOnTintColor(Color::systemBlue());
            switch_->setOn(item_.isOn);
            switch_->addAction(
                [this](const auto &) {
                    const auto action = item_.action;
                    action();
                },
                ControlEvent::ValueChanged
            );
            addSubview(switch_);
        }
        if (switch_) {
            switch_->setAccessibilityLabel(item_.title);
            if (switch_->isOn() != item_.isOn) {
                switch_->setOn(item_.isOn, true);
            }
        }
    }

    void layoutSubviews() override {
        Line::layoutSubviews();
        const auto size = bounds().size;
        const double width = size.width - 2 * textInset;
        title_->setFrame({textInset, 0, width, size.height});
        detail_->setFrame({textInset, 0, width, size.height});
        line_->setFrame({textInset, size.height / 2, width, 0.5});
        if (switch_) {
            const auto fitting = switch_->sizeThatFits(size);
            switch_->setBounds({0, 0, fitting.width, fitting.height});
            switch_->setTransform(lightmorph::Transform3D::scale(switchScale, switchScale));
            switch_->setCenter({size.width - textInset - fitting.width * switchScale / 2, size.height / 2});
        }
    }

    private:
    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> detail_;
    std::shared_ptr<View> line_;
    std::shared_ptr<Switch> switch_;
};

class MenuPanel::RowLine final : public Line {
    public:
    double height() const override {
        return hasCircle() ? 36 : 28;
    }

    void install() override {
        layer()->setCornerRadius(rowRadius);
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        circle_ = std::make_shared<View>();
        circle_->layer()->setCornerRadius(circleSide / 2);
        circle_->setUserInteractionEnabled(false);
        title_ = makeLabel(textSize, FontWeight::Regular, 1);
        detail_ = makeLabel(smallTextSize, FontWeight::Regular, 0.6);
        mark_ = std::make_shared<ImageView>();
        mark_->setContentGravity(lightmorph::ContentGravity::Center);
        mark_->setUserInteractionEnabled(false);
        addSubview(circle_);
        addSubview(title_);
        addSubview(detail_);
        addSubview(mark_);
        addAction(
            [this](const auto &) {
                if (item_.action) {
                    // It may take this line away.
                    const auto action = item_.action;
                    action();
                }
            },
            ControlEvent::TouchUpInside
        );
        const auto hover = std::make_shared<HoverGestureRecognizer>();
        hover->addTarget(std::static_pointer_cast<RowLine>(shared_from_this()), &RowLine::hover);
        addGestureRecognizer(hover);
    }

    protected:
    void update() override {
        title_->setText(item_.title);
        detail_->setText(item_.detail);
        setAccessibilityLabel(item_.title);
        setAccessibilityValue(item_.detail);
        circle_->setHidden(!hasCircle());
        circle_->setBackgroundColor(item_.isOn ? Color::systemBlue() : white(0.16));
        if (item_.strength) {
            if (!wifi_) {
                wifi_ = WiFiIcon::create(circleSymbol);
                circle_->addSubview(wifi_);
            }
            wifi_->setStrength(*item_.strength);
        } else if (hasCircle() && item_.symbol != symbolName_) {
            if (!symbol_) {
                symbol_ = std::make_shared<ImageView>();
                symbol_->setContentGravity(lightmorph::ContentGravity::Center);
                symbol_->setTintColor(Color::white());
                circle_->addSubview(symbol_);
            }
            symbolName_ = item_.symbol;
            symbol_->setImage(
                Image::systemNamed(symbolName_, ImageSymbolConfiguration::withPointSize(circleSymbol))
            );
        }
        const bool waits = item_.mark == MenuItem::Mark::Progress;
        if (waits && !progress_) {
            progress_ = std::make_shared<ActivityIndicatorView>();
            progress_->setColor(white(0.8));
            progress_->setUserInteractionEnabled(false);
            addSubview(progress_);
        }
        if (progress_) {
            waits ? progress_->startAnimating() : progress_->stopAnimating();
        }
        const bool checks = item_.mark == MenuItem::Mark::Check;
        mark_->setHidden(!checks && item_.mark != MenuItem::Mark::Lock);
        mark_->setTintColor(white(checks ? 1 : 0.5));
        mark_->setImage(
            Image::systemNamed(
                checks ? "checkmark" : "lock.fill",
                ImageSymbolConfiguration::withPointSize(
                    markSymbol, checks ? ImageSymbolWeight::Semibold : ImageSymbolWeight::Regular
                )
            )
        );
        stateDidChange();
    }

    void stateDidChange() override {
        Line::stateDidChange();
        setAlpha(isEnabled() ? 1 : 0.4);
        setBackgroundColor(
            isHighlighted()           ? white(0.2)
            : hovered_ && isEnabled() ? white(0.1)
                                      : Color::clear()
        );
    }

    void layoutSubviews() override {
        Line::layoutSubviews();
        const auto size = bounds().size;
        circle_->setFrame({textInset, (size.height - circleSide) / 2, circleSide, circleSide});
        if (wifi_) {
            wifi_->setFrame({0, 0, circleSide, circleSide});
        }
        if (symbol_) {
            symbol_->setFrame({0, 0, circleSide, circleSide});
        }
        // A check is where a menu has it, and the rest at the end.
        const bool checks = item_.mark == MenuItem::Mark::Check;
        const double end = size.width - textInset - markSide;
        const double left = hasCircle() ? textAfterCircle : textInset + markSide + 6;
        const lightmorph::Rect mark{
            checks && !hasCircle() ? textInset : end, (size.height - markSide) / 2, markSide, markSide
        };
        mark_->setFrame(mark);
        if (progress_) {
            const auto fitting = progress_->sizeThatFits(size);
            progress_->setBounds({0, 0, fitting.width, fitting.height});
            progress_->setTransform(
                lightmorph::Transform3D::scale(markSide / fitting.width, markSide / fitting.height)
            );
            progress_->setCenter({end + markSide / 2, size.height / 2});
        }
        const double width = end - 4 - left;
        const bool isAlone = item_.detail.empty();
        title_->setFrame({left, isAlone ? 0.0 : 3.0, width, isAlone ? size.height : 17.0});
        detail_->setFrame({left, 19, width, 14});
    }

    private:
    bool hasCircle() const {
        return item_.strength || !item_.symbol.empty();
    }

    void hover(HoverGestureRecognizer &gesture) {
        hovered_ = gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
        stateDidChange();
    }

    std::shared_ptr<View> circle_;
    std::shared_ptr<WiFiIcon> wifi_;
    std::shared_ptr<ImageView> symbol_;
    std::string symbolName_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> detail_;
    std::shared_ptr<ImageView> mark_;
    std::shared_ptr<ActivityIndicatorView> progress_;
    bool hovered_ = false;
};

class MenuPanel::PasswordLine final : public Line {
    public:
    double height() const override {
        return fieldHeight + 8;
    }

    void install() override {
        field_ = std::make_shared<TextField>();
        field_->setSecureTextEntry(true);
        field_->setFont(Font::systemFont(textSize));
        field_->setBackgroundColor(white(0.12));
        field_->layer()->setCornerRadius(8);
        field_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        const auto space = std::make_shared<View>();
        space->setFrame({0, 0, 8, fieldHeight});
        field_->setLeftView(space);
        field_->addAction(
            [this](const auto &) {
                if (const std::string password = field_->text(); !password.empty()) {
                    const auto enter = item_.enter;
                    enter(password);
                }
            },
            ControlEvent::PrimaryActionTriggered
        );
        addSubview(field_);
    }

    protected:
    void update() override {
        field_->setPlaceholder(item_.title);
    }

    void didMoveToWindow() override {
        Line::didMoveToWindow();
        if (window()) {
            field_->becomeFirstResponder();
        }
    }

    void layoutSubviews() override {
        Line::layoutSubviews();
        const double left = textAfterCircle - 6;
        field_->setFrame({left, 2, bounds().size.width - left - textInset, fieldHeight});
    }

    private:
    std::shared_ptr<TextField> field_;
};

std::shared_ptr<MenuPanel> MenuPanel::create() {
    const auto panel = std::make_shared<MenuPanel>();
    panel->setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
    panel->surface_ = std::make_shared<View>();
    panel->surface_->setClipsToBounds(true);
    panel->surface_->layer()->setCornerRadius(cornerRadius);
    panel->surface_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    // Darker than the island all the way, since there is text down to its bottom.
    panel->background_ = GradientView::create(
        Gradient::linear(
            {{Color::black().withAlphaComponent(0.92), 0}, {Color::black().withAlphaComponent(0.66), 1}}
        )
    );
    panel->scroll_ = std::make_shared<ScrollView>();
    panel->scroll_->setShowsHorizontalScrollIndicator(false);
    panel->scroll_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    panel->rim_ = makeRim(cornerRadius);
    panel->surface_->addSubview(panel->background_);
    panel->surface_->addSubview(panel->scroll_);
    panel->surface_->addSubview(panel->rim_);
    panel->addSubview(panel->surface_);
    panel->install();
    return panel;
}

std::shared_ptr<MenuPanel::Line> MenuPanel::make(MenuItem::Kind kind) {
    std::shared_ptr<Line> line;
    switch (kind) {
        case MenuItem::Kind::Row:
            line = std::make_shared<RowLine>();
            break;
        case MenuItem::Kind::Password:
            line = std::make_shared<PasswordLine>();
            break;
        default:
            line = std::make_shared<TextLine>();
            break;
    }
    line->install();
    return line;
}

std::shared_ptr<View> MenuPanel::line(const std::string &id) const {
    const auto found = std::ranges::find(lines_, id, [](const auto &line) { return line->item().id; });
    return found != lines_.end() ? *found : nullptr;
}

void MenuPanel::setPlace(lightmorph::Point corner, double room) {
    corner_ = corner;
    room_ = room;
    place();
}

void MenuPanel::setItems(std::vector<MenuItem> items) {
    const auto before = std::exchange(lines_, {});
    const auto position = [](const std::vector<std::shared_ptr<Line>> &lines) {
        double y = margin;
        for (const auto &line : lines) {
            y += line->height();
        }
        return y;
    };
    std::vector<std::shared_ptr<Line>> added;
    for (const MenuItem &item : items) {
        const auto known = std::ranges::find_if(before, [&](const auto &line) {
            return line->item().id == item.id && line->item().kind == item.kind;
        });
        const auto line = known != before.end() ? *known : make(item.kind);
        line->setItem(item);
        if (known == before.end()) {
            line->setFrame({margin, position(lines_), width - 2 * margin, line->height()});
            line->setAlpha(0);
            added.push_back(line);
        }
        lines_.push_back(line);
    }
    items_ = std::move(items);
    for (const auto &line : before) {
        if (std::ranges::find(lines_, line) == lines_.end()) {
            line->removeFromSuperview();
        }
    }
    for (const auto &line : added) {
        scroll_->addSubview(line);
    }
    const auto change = [&] {
        double y = margin;
        for (const auto &line : lines_) {
            line->setFrame({margin, y, width - 2 * margin, line->height()});
            y += line->height();
        }
        contentHeight_ = y + margin;
        for (const auto &line : added) {
            line->setAlpha(line->isEnabled() ? 1 : 0.4);
        }
        place();
    };
    if (isRevealed() && !traitCollection().accessibilityReduceMotion) {
        View::animate(
            0.25, 0, AnimationOptions(AnimationCurve::EaseInOut, 1, false, false, false, true), change
        );
    } else {
        change();
    }
}

void MenuPanel::place() {
    scroll_->setContentSize({width, contentHeight_});
    const double height = std::min(contentHeight_, room_);
    setFrame({corner_.x - width, corner_.y, width, height});
}

void MenuPanel::layoutSubviews() {
    RevealView::layoutSubviews();
    surface_->setFrame(bounds());
    background_->setFrame(bounds());
    scroll_->setFrame(bounds());
    rim_->setFrame(bounds());
}

} // namespace dewmorph
