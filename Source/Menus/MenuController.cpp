//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Menus/MenuController.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Status/StatusIcons.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double margin = 8;
constexpr double rowRadius = 10;
constexpr double textInset = 10;
constexpr double textSize = 15;
constexpr double smallTextSize = 12;
constexpr double circleSide = 28;
constexpr double circleSymbol = 14;
constexpr double textAfterCircle = 48;
constexpr double markSide = 16;
constexpr double markSymbol = 12;
constexpr double switchScale = 0.76;
constexpr double fieldHeight = 30;
constexpr float disabledAlpha = 0.4F;
// What the kit gives the edges of its lists: how far they fade, and a context menu's room for the corners.
constexpr double edgeFade = 44;
constexpr double indicatorInset = 24;
// A popover's, when its size changes.
constexpr double resizeDuration = 0.4;
constexpr double resizeBounce = 0.15;

std::shared_ptr<Label> makeLabel(double size, FontWeight weight) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setUserInteractionEnabled(false);
    return label;
}

} // namespace

class MenuController::Line : public Control {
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

    // Before it is installed.
    void setOnGlass(bool isOnGlass) {
        isOnGlass_ = isOnGlass;
    }

    protected:
    virtual void update() {}

    // Where text and symbols go to have a color: over the material, one that comes from what is behind it.
    const std::shared_ptr<View> &vibrant(VibrancyEffectStyle style) {
        auto &view = vibrant_[style];
        if (!view) {
            view = std::make_shared<VisualEffectView>(
                isOnGlass_ ? nullptr : VibrancyEffect::effectForBlurEffect(material(), style)
            );
            if (isOnGlass_) {
                view->contentView()->setTextShouldRenderWithTintColor(true);
                view->contentView()->setTintColor(
                    style == VibrancyEffectStyle::SecondaryLabel  ? Color::secondaryLabel()
                    : style == VibrancyEffectStyle::TertiaryLabel ? Color::tertiaryLabel()
                                                                  : Color::label()
                );
            }
            view->setUserInteractionEnabled(false);
            view->setFrame(bounds());
            addSubview(view);
        }
        return view->contentView();
    }

    void layoutSubviews() override {
        Control::layoutSubviews();
        for (const auto &[style, view] : vibrant_) {
            view->setFrame(bounds());
        }
    }

    MenuItem item_;
    bool isOnGlass_ = false;

    private:
    std::map<VibrancyEffectStyle, std::shared_ptr<VisualEffectView>> vibrant_;
};

// The ones that are not pressed: a title, a header, or the line between two groups.
class MenuController::TextLine final : public Line {
    public:
    explicit TextLine(MenuItem::Kind kind) {
        item_.kind = kind;
    }

    double height() const override {
        switch (item_.kind) {
            case MenuItem::Kind::Title:
                return 36;
            case MenuItem::Kind::Header:
                return 24;
            default:
                return 11;
        }
    }

    void install() override {
        if (item_.kind == MenuItem::Kind::Line) {
            line_ = std::make_shared<View>();
            line_->setBackgroundColor(isOnGlass_ ? Color::separator() : Color::white());
            vibrant(VibrancyEffectStyle::Separator)->addSubview(line_);
            return;
        }
        const bool isHeader = item_.kind == MenuItem::Kind::Header;
        title_ = isHeader ? makeLabel(smallTextSize, FontWeight::Medium)
                          : makeLabel(textSize, FontWeight::Semibold);
        vibrant(isHeader ? VibrancyEffectStyle::SecondaryLabel : VibrancyEffectStyle::Label)
            ->addSubview(title_);
        detail_ = makeLabel(textSize, FontWeight::Regular);
        detail_->setTextAlignment(TextAlignment::Right);
        vibrant(VibrancyEffectStyle::SecondaryLabel)->addSubview(detail_);
    }

    protected:
    void update() override {
        if (line_) {
            return;
        }
        title_->setText(item_.title);
        detail_->setText(item_.detail);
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
        if (line_) {
            line_->setFrame({textInset, size.height / 2, width, 0.5});
            return;
        }
        title_->setFrame({textInset, 0, width, size.height});
        detail_->setFrame({textInset, 0, width, size.height});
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

class MenuController::RowLine final : public Line {
    public:
    double height() const override {
        return hasCircle() ? 40 : 32;
    }

    void install() override {
        layer()->setCornerRadius(rowRadius);
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        circle_ = std::make_shared<View>();
        circle_->layer()->setCornerRadius(circleSide / 2);
        circle_->setUserInteractionEnabled(false);
        title_ = makeLabel(textSize, FontWeight::Regular);
        detail_ = makeLabel(smallTextSize, FontWeight::Regular);
        mark_ = std::make_shared<ImageView>();
        mark_->setContentGravity(lightmorph::ContentGravity::Center);
        mark_->setUserInteractionEnabled(false);
        addSubview(circle_);
        vibrant(VibrancyEffectStyle::Label)->addSubview(title_);
        vibrant(VibrancyEffectStyle::SecondaryLabel)->addSubview(detail_);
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
        circle_->setBackgroundColor(item_.isOn ? Color::systemBlue() : Color::secondarySystemFill());
        circle_->setTintColor(item_.isOn ? Color::white() : Color::label());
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
            progress_->setColor(Color::white());
            vibrant(VibrancyEffectStyle::SecondaryLabel)->addSubview(progress_);
        }
        if (progress_) {
            waits ? progress_->startAnimating() : progress_->stopAnimating();
        }
        const bool checks = item_.mark == MenuItem::Mark::Check;
        mark_->setHidden(!checks && item_.mark != MenuItem::Mark::Lock);
        if (!mark_->isHidden()) {
            vibrant(checks ? VibrancyEffectStyle::Label : VibrancyEffectStyle::TertiaryLabel)
                ->addSubview(mark_);
        }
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
        setAlpha(isEnabled() ? 1 : disabledAlpha);
        setBackgroundColor(
            isHighlighted()           ? Color::secondarySystemFill()
            : hovered_ && isEnabled() ? Color::tertiarySystemFill()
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
        title_->setFrame({left, isAlone ? 0.0 : 3.0, width, isAlone ? size.height : 19.0});
        detail_->setFrame({left, 21, width, 15});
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

class MenuController::PasswordLine final : public Line {
    public:
    double height() const override {
        return fieldHeight + 8;
    }

    void install() override {
        field_ = std::make_shared<TextField>();
        field_->setSecureTextEntry(true);
        field_->setFont(Font::systemFont(textSize));
        field_->setBackgroundColor(Color::tertiarySystemFill());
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

void MenuController::viewDidLoad() {
    ViewController::viewDidLoad();
    scroll_ = std::make_shared<ScrollView>();
    scroll_->setShowsHorizontalScrollIndicator(false);
    scroll_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    scroll_->setScrollIndicatorInsets({indicatorInset, 0, indicatorInset, 0});
    scroll_->setDelegate(std::static_pointer_cast<MenuController>(shared_from_this()));
    content_ = std::make_shared<View>();
    scroll_->addSubview(content_);
    view()->addSubview(scroll_);
}

const std::shared_ptr<const BlurEffect> &MenuController::material() {
    // The nearest to a Mac's menu, and it can be read before the compositor blurs what is behind.
    static const std::shared_ptr<const BlurEffect> effect =
        BlurEffect::effectWithStyle(BlurEffectStyle::SystemThickMaterial);
    return effect;
}

void MenuController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    // The arrow is in the safe area.
    const auto safe = view()->safeAreaInsets();
    const auto size = view()->bounds().size;
    scroll_->setFrame(
        {safe.left,
         safe.top,
         std::max(0.0, size.width - safe.left - safe.right),
         std::max(0.0, size.height - safe.top - safe.bottom)}
    );
    fadeEdges();
}

void MenuController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    scroll_->flashScrollIndicators();
}

void MenuController::fadeEdges() {
    const double height = scroll_->bounds().size.height;
    const double above = scroll_->contentOffset().y;
    const double below = scroll_->contentSize().height - height - above;
    if (height < 2 * edgeFade || std::max(above, below) < 0.5) {
        content_->setMask(nullptr);
        return;
    }
    // At an end only the margin beside the line fades.
    const double top = std::clamp(margin + above, margin, edgeFade) / height;
    const double bottom = std::clamp(margin + below, margin, edgeFade) / height;
    auto gradient = Gradient::linear(
        {{Color::clear(), 0}, {Color::black(), top}, {Color::black(), 1 - bottom}, {Color::clear(), 1}}
    );
    if (fade_) {
        fade_->setGradient(std::move(gradient));
    } else {
        fade_ = GradientView::create(std::move(gradient));
    }
    fade_->setFrame({0, above, width, height});
    content_->setMask(fade_);
}

std::shared_ptr<MenuController::Line> MenuController::make(MenuItem::Kind kind) const {
    std::shared_ptr<Line> line;
    switch (kind) {
        case MenuItem::Kind::Row:
            line = std::make_shared<RowLine>();
            break;
        case MenuItem::Kind::Password:
            line = std::make_shared<PasswordLine>();
            break;
        default:
            line = std::make_shared<TextLine>(kind);
            break;
    }
    line->setOnGlass(isOnGlass_);
    line->install();
    return line;
}

std::shared_ptr<View> MenuController::line(const std::string &id) const {
    const auto found = std::ranges::find(lines_, id, [](const auto &line) { return line->item().id; });
    return found != lines_.end() ? *found : nullptr;
}

void MenuController::setItems(std::vector<MenuItem> items) {
    const auto root = view();
    const auto before = std::exchange(lines_, {});
    const auto place = [](View &line, double y, double height) {
        line.setFrame({margin, y, width - 2 * margin, height});
    };
    std::vector<std::shared_ptr<Line>> added;
    double end = margin;
    for (const MenuItem &item : items) {
        const auto known = std::ranges::find_if(before, [&](const auto &line) {
            return line->item().id == item.id && line->item().kind == item.kind;
        });
        const auto line = known != before.end() ? *known : make(item.kind);
        line->setItem(item);
        if (known == before.end()) {
            place(*line, end, line->height());
            line->setAlpha(0);
            content_->addSubview(line);
            added.push_back(line);
        }
        lines_.push_back(line);
        end += line->height();
    }
    items_ = std::move(items);
    for (const auto &line : before) {
        if (std::ranges::find(lines_, line) == lines_.end()) {
            line->removeFromSuperview();
        }
    }
    const auto change = [&] {
        double y = margin;
        for (const auto &line : lines_) {
            place(*line, y, line->height());
            y += line->height();
        }
        for (const auto &line : added) {
            line->setAlpha(line->isEnabled() ? 1 : disabledAlpha);
        }
    };
    if (root->window() && !root->traitCollection().accessibilityReduceMotion) {
        View::animateSpring(resizeDuration, resizeBounce, 0, 0, {}, change);
    } else {
        change();
    }
    content_->setFrame({0, 0, width, end + margin});
    scroll_->setContentSize({width, end + margin});
    // The field took the keyboard before there was room to scroll to it.
    for (const auto &line : added) {
        if (line->item().kind == MenuItem::Kind::Password) {
            auto shown = line->frame();
            shown.size.height += margin;
            scroll_->scrollRectToVisible(shown, true);
        }
    }
    fadeEdges();
    setPreferredContentSize({width, std::min(end + margin, maximumHeight)});
}

} // namespace dewmorph
