//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/StatusIcons.h"
#include "Morphglass/Views/ImageView/ImageView.h"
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

const lightmorph::Rect body{0, 0, 22, 12};
constexpr double bodyRadius = 3.8;
constexpr double chargeInset = 2;
constexpr double chargeRadius = 2;
const lightmorph::Rect terminal{23, 4, 1.4, 4};
constexpr double lowLevel = 0.2;

std::shared_ptr<ImageView> makeSymbol(const char *name, double pointSize, ImageSymbolWeight weight) {
    const auto view = std::make_shared<ImageView>();
    view->setImage(Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(pointSize, weight)));
    view->setTintColor(Color::white());
    return view;
}

} // namespace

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

std::shared_ptr<BatteryIcon> BatteryIcon::create() {
    std::shared_ptr<BatteryIcon> icon(new BatteryIcon());
    icon->setUserInteractionEnabled(false);
    const auto outline = ShapeView::create(Shape::roundedRectangle(bodyRadius), std::nullopt);
    outline->setStroke(Color::white().withAlphaComponent(0.5));
    StrokeStyle line;
    line.isInside = true;
    outline->setStrokeStyle(line);
    outline->setFrame(body);
    icon->addSubview(outline);
    const auto end = std::make_shared<View>();
    end->setBackgroundColor(Color::white().withAlphaComponent(0.5));
    end->layer()->setCornerRadius(terminal.size.width / 2);
    end->setFrame(terminal);
    icon->addSubview(end);
    icon->charge_ = std::make_shared<View>();
    icon->charge_->layer()->setCornerRadius(chargeRadius);
    icon->charge_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    icon->addSubview(icon->charge_);

    // White over a black one that is a little larger, to be seen over any level.
    icon->bolt_ = std::make_shared<View>();
    icon->bolt_->setFrame(body);
    for (const auto &[pointSize, color] :
         {std::pair{14.5, Color::black()}, std::pair{11.0, Color::white()}}) {
        const auto bolt = makeSymbol("bolt.fill", pointSize, ImageSymbolWeight::Regular);
        bolt->setTintColor(color);
        const auto fitting = bolt->sizeThatFits({100, 100});
        bolt->setFrame(
            {(body.size.width - fitting.width) / 2,
             (body.size.height - fitting.height) / 2,
             fitting.width,
             fitting.height}
        );
        icon->bolt_->addSubview(bolt);
    }
    icon->addSubview(icon->bolt_);
    icon->setLevel(1, false, false);
    return icon;
}

void BatteryIcon::setLevel(double level, bool isPluggedIn, bool savesPower) {
    const double width = body.size.width - 2 * chargeInset;
    // Something is always seen of it.
    charge_->setFrame(
        {chargeInset, chargeInset, std::max(1.5, width * level), body.size.height - 2 * chargeInset}
    );
    charge_->setBackgroundColor(
        savesPower                          ? Color::systemYellow()
        : level <= lowLevel && !isPluggedIn ? Color::systemRed()
                                            : Color::white()
    );
    bolt_->setHidden(!isPluggedIn);
}

} // namespace dewmorph
