//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/StatusIcons.h"
#include "Morphglass/Views/Canvas/Canvas.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <algorithm>

namespace dewmorph {
namespace {
using namespace morphglass;

// Of the symbol, in parts of its point size: where its arcs have their center, over its bottom edge, and how
// far from there the first one and the first two reach.
constexpr double arcsCenter = 0.046;
constexpr double firstReach = 0.343;
constexpr double secondReach = 0.523;
constexpr double wholeReach = 1;

constexpr double dim = 0.3;

// Of what there is to see, at the corner of the bell or beside the switches.
constexpr double dotSide = 6;
constexpr double dotGap = 5;

// Of Apple's, whose body is 1.95 times as wide as it is tall. The bolt goes a little over its edges.
const lightmorph::Rect body{0, 0.5, 23.5, 12};
constexpr double bodyRadius = 4;
const lightmorph::Rect terminal{24.4, 4.4, 1.6, 4.2};
// In parts of the height of the body, from its middle: half of the bolt, which is the same turned around.
constexpr double boltHalf[][2]{{0.17, -0.49}, {0.045, -0.105}, {0.33, -0.09}};
// What its corners are rounded with, and the gap around it, in points.
constexpr double boltRound = 0.7;
constexpr double boltGap = 0.95;
constexpr double fullLevel = 0.995;
constexpr double lowLevel = 0.2;
// The numbers of the battery, and the room after them.
constexpr double levelSize = 12;
constexpr double levelGap = 4;

// hyprland_short.svg, in absolute points: where it starts, its curves, and the box that they take.
constexpr double logoStart[]{681.6, 325.1};
constexpr double logoCurves[][6]{
    {675.5, 316.4, 669.8, 308.2, 664.2, 299.9}, {656.1, 288.2, 645.3, 273.2, 632.7, 255.9},
    {603.9, 216.1, 559.0, 154.9, 528.6, 104.6}, {528.6, 230.5, 528.6, 230.5, 528.6, 230.5},
    {559.9, 275.4, 590.3, 315.9, 606.5, 339.5}, {642.0, 391.3, 683.2, 446.5, 707.6, 501.7},
    {780.9, 667.7, 677.7, 830.0, 498.5, 832.0}, {495.3, 832.0, 495.3, 832.0, 495.3, 832.0},
    {494.8, 832.0, 494.4, 831.9, 493.9, 831.9}, {493.5, 831.9, 493.0, 832.0, 492.6, 832.0},
    {489.4, 832.0, 489.4, 832.0, 489.4, 832.0}, {310.1, 830.0, 207.0, 667.7, 280.3, 501.7},
    {304.7, 446.5, 345.8, 391.3, 381.4, 339.5}, {397.6, 315.9, 427.9, 275.4, 459.2, 230.5},
    {459.2, 104.6, 459.2, 104.6, 459.2, 104.6}, {428.9, 154.9, 383.9, 216.1, 355.2, 255.9},
    {342.6, 273.2, 331.7, 288.2, 323.7, 299.9}, {318.0, 308.2, 312.3, 316.4, 306.3, 325.1},
    {273.4, 372.3, 239.5, 421.1, 216.3, 473.4}, {193.8, 524.3, 184.0, 576.3, 187.0, 628.0},
    {190.0, 678.0, 205.6, 726.3, 232.1, 767.4}, {258.3, 808.1, 295.1, 841.9, 338.6, 865.0},
    {383.5, 888.9, 434.0, 901.3, 488.6, 901.9}, {489.9, 901.9, 491.2, 901.9, 492.6, 901.9},
    {493.0, 901.9, 493.5, 901.9, 493.9, 901.9}, {494.4, 901.9, 494.8, 901.9, 495.3, 901.9},
    {496.6, 901.9, 497.9, 901.9, 499.2, 901.9}, {553.8, 901.3, 604.3, 888.9, 649.2, 865.0},
    {692.7, 841.9, 729.5, 808.1, 755.7, 767.4}, {782.2, 726.3, 797.8, 678.0, 800.8, 628.0},
    {803.8, 576.3, 794.0, 524.3, 771.5, 473.4}, {748.3, 421.1, 714.4, 372.3, 681.6, 325.1},
};
const lightmorph::Rect logoBox{184, 104.6, 619.8, 797.3};

std::shared_ptr<ImageView> makeSymbol(const char *name, double pointSize, ImageSymbolWeight weight) {
    const auto view = std::make_shared<ImageView>();
    view->setImage(Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(pointSize, weight)));
    return view;
}

void drawBattery(GraphicsContext &context, const BatteryState &state) {
    const Color color = batteryColor(state);
    const Color rest = inkColor().withAlphaComponent(dim);
    // Something is always seen of it.
    const double end = std::max(2.0, body.size.width * state.level);
    const auto part = [&](double from, double to, const Color &paint) {
        auto one = context;
        one.clip(Shape::rectangle().path({from, 0, to - from, BatteryIcon::size.height}));
        one.fill(body, {bodyRadius, bodyRadius, bodyRadius, bodyRadius}, paint);
    };
    part(0, end, color);
    if (end < body.size.width) {
        part(end, body.size.width, rest);
    }
    const double round = terminal.size.width;
    context.fill(terminal, {0, 0, round, round}, state.level < fullLevel ? rest : color);
    if (!state.isPluggedIn) {
        return;
    }
    lightmorph::Path bolt;
    for (const double side : {1.0, -1.0}) {
        for (const auto &[x, y] : boltHalf) {
            const lightmorph::path::Vec2 point{
                body.size.width / 2 + side * x * body.size.height,
                BatteryIcon::size.height / 2 + side * y * body.size.height
            };
            bolt.empty() ? bolt.moveToPoint(point) : bolt.addLineToPoint(point);
        }
    }
    bolt.closeSubpath();
    const auto draw = [&](GraphicsContext one, double line) {
        StrokeStyle style;
        style.lineWidth = line;
        style.lineJoin = lightmorph::path::LineJoin::Round;
        one.stroke(bolt, inkColor(), style);
        one.fill(bolt, inkColor());
    };
    // What is behind the icon is seen around it.
    auto cut = context;
    cut.setBlendMode(GraphicsContext::BlendMode::DestinationOut);
    draw(cut, boltRound + 2 * boltGap);
    draw(context, boltRound);
}

} // namespace

Color inkColor() {
    return Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Light ? Color::black() : Color::white();
    });
}

Color batteryColor(const BatteryState &state) {
    if (state.mode == "power-saver") {
        return Color::systemYellow();
    }
    if (state.isPluggedIn) {
        return state.isCharging || state.isFull ? Color::systemGreen() : inkColor();
    }
    return state.level <= lowLevel ? Color::systemRed() : inkColor();
}

std::shared_ptr<WiFiIcon> WiFiIcon::create(double pointSize) {
    std::shared_ptr<WiFiIcon> icon(new WiFiIcon());
    icon->pointSize_ = pointSize;
    icon->setUserInteractionEnabled(false);
    icon->all_ = makeSymbol("wifi", pointSize, ImageSymbolWeight::Semibold);
    icon->reach_ = std::make_shared<View>();
    icon->reach_->setClipsToBounds(true);
    icon->reached_ = makeSymbol("wifi", pointSize, ImageSymbolWeight::Semibold);
    icon->addSubview(icon->all_);
    icon->addSubview(icon->reach_);
    icon->reach_->addSubview(icon->reached_);
    icon->setStrength(3);
    return icon;
}

lightmorph::Size WiFiIcon::sizeThatFits(lightmorph::Size size) const {
    return reached_->sizeThatFits(size);
}

void WiFiIcon::setStrength(int strength) {
    strength_ = strength;
    setNeedsLayout();
}

void WiFiIcon::setOn(bool on) {
    if (std::exchange(isOn_, on) == on) {
        return;
    }
    all_->setImage(
        Image::systemNamed(
            on ? "wifi" : "wifi.slash",
            ImageSymbolConfiguration::withPointSize(pointSize_, ImageSymbolWeight::Semibold)
        )
    );
    setNeedsLayout();
}

void WiFiIcon::layoutSubviews() {
    View::layoutSubviews();
    const auto place = [this](View &view, lightmorph::Point middle) {
        const auto size = view.sizeThatFits({100, 100});
        view.setFrame({middle.x - size.width / 2, middle.y - size.height / 2, size.width, size.height});
    };
    const auto size = bounds().size;
    place(*all_, {size.width / 2, size.height / 2});
    all_->setAlpha(isOn_ && strength_ < 3 ? dim : 1);
    reach_->setHidden(!isOn_ || strength_ <= 0 || strength_ >= 3);
    const double radius = pointSize_ * (strength_ == 1   ? firstReach
                                        : strength_ == 2 ? secondReach
                                                         : wholeReach);
    const double fitting = reached_->sizeThatFits({100, 100}).height;
    const lightmorph::Point center{size.width / 2, (size.height + fitting) / 2 - pointSize_ * arcsCenter};
    reach_->setFrame({center.x - radius, center.y - radius, 2 * radius, 2 * radius});
    reach_->layer()->setCornerRadius(radius);
    place(*reached_, {radius, size.height / 2 - center.y + radius});
}

std::shared_ptr<BellIcon> BellIcon::create(double pointSize) {
    std::shared_ptr<BellIcon> icon(new BellIcon());
    icon->setUserInteractionEnabled(false);
    icon->pointSize_ = pointSize;
    icon->bell_ = std::make_shared<ImageView>();
    icon->setQuiet(false);
    icon->dot_ = std::make_shared<View>();
    icon->dot_->setBackgroundColor(Color::systemRed());
    icon->dot_->layer()->setCornerRadius(dotSide / 2);
    icon->addSubview(icon->bell_);
    icon->addSubview(icon->dot_);
    icon->setMarked(false);
    return icon;
}

void BellIcon::setMarked(bool isMarked) {
    dot_->setHidden(!isMarked);
}

void BellIcon::setQuiet(bool isQuiet) {
    bell_->setImage(
        Image::systemNamed(
            isQuiet ? "moon.fill" : "bell.fill",
            ImageSymbolConfiguration::withPointSize(pointSize_, ImageSymbolWeight::Semibold)
        )
    );
}

lightmorph::Size BellIcon::sizeThatFits(lightmorph::Size size) const {
    return bell_->sizeThatFits(size);
}

void BellIcon::layoutSubviews() {
    View::layoutSubviews();
    bell_->setFrame(bounds());
    dot_->setFrame({bounds().size.width - dotSide + 1, -1, dotSide, dotSide});
}

std::shared_ptr<ControlsIcon> ControlsIcon::create(double pointSize) {
    std::shared_ptr<ControlsIcon> icon(new ControlsIcon());
    icon->switches_ = std::make_shared<ImageView>(Image::systemNamed(
        "switch.2", ImageSymbolConfiguration::withPointSize(pointSize, ImageSymbolWeight::Semibold)
    ));
    icon->dot_ = std::make_shared<View>();
    icon->dot_->layer()->setCornerRadius(dotSide / 2);
    icon->addSubview(icon->switches_);
    icon->addSubview(icon->dot_);
    icon->setDot({});
    return icon;
}

void ControlsIcon::setDot(std::optional<Color> color) {
    dot_->setHidden(!color);
    if (color) {
        dot_->setBackgroundColor(*color);
    }
}

lightmorph::Size ControlsIcon::sizeThatFits(lightmorph::Size size) const {
    auto fitting = switches_->sizeThatFits(size);
    fitting.width = std::ceil(fitting.width) + (dot_->isHidden() ? 0 : dotGap + dotSide);
    return fitting;
}

void ControlsIcon::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const auto fitting = switches_->sizeThatFits(size);
    switches_->setFrame({0, 0, std::ceil(fitting.width), size.height});
    dot_->setFrame({size.width - dotSide, (size.height - dotSide) / 2, dotSide, dotSide});
}

std::shared_ptr<BatteryIcon> BatteryIcon::create() {
    std::shared_ptr<BatteryIcon> icon(new BatteryIcon());
    icon->setUserInteractionEnabled(false);
    icon->level_ = std::make_shared<Label>();
    icon->level_->setFont(Font::systemFont(levelSize, FontWeight::Medium));
    icon->level_->setTextColor(inkColor());
    icon->level_->setHidden(true);
    icon->addSubview(icon->level_);
    icon->battery_ = Canvas::create([self = icon.get()](GraphicsContext &context, lightmorph::Size) {
        drawBattery(context, self->state_);
    });
    icon->addSubview(icon->battery_);
    icon->setState({.level = 1});
    return icon;
}

void BatteryIcon::setState(const BatteryState &state) {
    state_ = state;
    battery_->setNeedsDisplay();
    level_->setText(std::to_string(std::lround(state.level * 100)) + "%");
    setNeedsLayout();
}

void BatteryIcon::setShowsLevel(bool shows) {
    level_->setHidden(!shows);
    setNeedsLayout();
}

lightmorph::Size BatteryIcon::sizeThatFits(lightmorph::Size) const {
    const double room = level_->isHidden() ? 0 : std::ceil(level_->sizeThatFits({100, 100}).width) + levelGap;
    return {room + size.width, size.height};
}

void BatteryIcon::layoutSubviews() {
    View::layoutSubviews();
    const auto fitting = level_->sizeThatFits({100, 100});
    level_->setFrame({0, (size.height - fitting.height) / 2, std::ceil(fitting.width), fitting.height});
    battery_->setFrame({sizeThatFits({}).width - size.width, 0, size.width, size.height});
}

std::shared_ptr<View> makeStopIcon(double side) {
    const auto icon = ShapeView::create(Shape::circle(), std::nullopt);
    icon->setStroke(inkColor());
    StrokeStyle line;
    line.lineWidth = 1.5;
    line.isInside = true;
    icon->setStrokeStyle(line);
    icon->setBounds({0, 0, side, side});
    const auto square = std::make_shared<View>();
    square->setBackgroundColor(inkColor());
    square->layer()->setCornerRadius(1);
    const double inner = side * 0.4;
    square->setFrame({(side - inner) / 2, (side - inner) / 2, inner, inner});
    icon->addSubview(square);
    return icon;
}

std::shared_ptr<View> makeHyprlandLogo(double height) {
    const auto logo = ShapeView::create(
        Shape::custom(
            "Hyprland",
            [](lightmorph::Rect rect, const std::vector<double> &) {
                const double scale = rect.size.height / logoBox.size.height;
                const double left = rect.origin.x + (rect.size.width - logoBox.size.width * scale) / 2;
                const auto point = [&](const double *at) {
                    return lightmorph::path::Vec2(
                        left + (at[0] - logoBox.origin.x) * scale,
                        rect.origin.y + (at[1] - logoBox.origin.y) * scale
                    );
                };
                lightmorph::Path path;
                path.moveToPoint(point(logoStart));
                for (const auto &curve : logoCurves) {
                    path.addCurveToPoint(point(curve + 4), point(curve), point(curve + 2));
                }
                path.closeSubpath();
                return path;
            }
        ),
        inkColor()
    );
    logo->setUserInteractionEnabled(false);
    logo->setBounds({0, 0, height * logoBox.size.width / logoBox.size.height, height});
    return logo;
}

} // namespace dewmorph
