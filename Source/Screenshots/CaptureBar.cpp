//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/CaptureBar.h"
#include "Language/Language.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Notifications/NotificationCard.h"
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::path::Vec2;

// All of this is measured on Apple's picture of the bar in macOS 26, in points.
constexpr double cornerRadius = 14;
constexpr double middle = CaptureBar::height / 2;
constexpr double closeCenter = 23;
constexpr double closeSize = 17;
constexpr double firstMode = 43;
constexpr lightmorph::Size modeSize{46, 38};
constexpr double modeRadius = 9;
constexpr double modePitch = 50;
constexpr double recordPitch = 59;
constexpr double lineHeight = 24;
// From the last mode to the line, and from the line to what is next.
constexpr double beforeLine = 8;
constexpr double afterLine = 16;
constexpr double optionsWidth = 78;
constexpr double optionsRadius = 9;
constexpr double takeWidth = 82;
constexpr double takeRadius = 10;
constexpr double gap = 6;
constexpr double edge = 8;
constexpr double textSize = 14;
constexpr float dim = 0.56F;
constexpr float chosenAlpha = 0.1F;

constexpr lightmorph::Size iconSize{29, 22.5};
constexpr double iconLine = 2;
// Half of the line is at each side of the outline.
constexpr double iconRadius = 4.4;
// Of the disc of those that record, over the lower right corner of the icon, which leaves it room.
constexpr double discSide = 12.5;
constexpr double discFill = 7.2;
constexpr double discLine = 1.4;
constexpr lightmorph::Point discCenter{27.6, 18.6};
constexpr double discRight = 5;
constexpr double recordRise = 2;

Color gray() {
    return Color::label().withAlphaComponent(dim);
}

std::shared_ptr<ShapeView> makeLines(std::string name, Shape::Builder draw, double width, bool isRound) {
    const auto view = ShapeView::create(Shape::custom(std::move(name), std::move(draw)), std::nullopt);
    view->setStroke(gray());
    StrokeStyle style;
    style.lineWidth = width;
    if (isRound) {
        style.lineCap = lightmorph::path::LineCap::Round;
    }
    view->setStrokeStyle(style);
    view->setFrame({0, 0, iconSize.width, iconSize.height});
    return view;
}

std::shared_ptr<View> makeFilled(lightmorph::Rect frame, double radius) {
    const auto view = std::make_shared<View>();
    view->setBackgroundColor(gray());
    view->layer()->setCornerRadius(radius);
    view->setFrame(frame);
    return view;
}

// The outline of a window, up to where the disc is.
lightmorph::Path outline(bool isCut) {
    constexpr double left = iconLine / 2;
    constexpr double top = iconLine / 2;
    constexpr double right = iconSize.width - iconLine / 2;
    constexpr double bottom = iconSize.height - iconLine / 2;
    // Of the curve that is nearest to a quarter of a circle.
    constexpr double pull = iconRadius * 0.4477;
    lightmorph::Path path;
    if (isCut) {
        path.moveToPoint(Vec2(right, 10.7));
    } else {
        path.moveToPoint(Vec2(right - iconRadius, bottom));
        path.addCurveToPoint(
            Vec2(right, bottom - iconRadius), Vec2(right - pull, bottom), Vec2(right, bottom - pull)
        );
    }
    path.addLineToPoint(Vec2(right, top + iconRadius));
    path.addCurveToPoint(Vec2(right - iconRadius, top), Vec2(right, top + pull), Vec2(right - pull, top));
    path.addLineToPoint(Vec2(left + iconRadius, top));
    path.addCurveToPoint(Vec2(left, top + iconRadius), Vec2(left + pull, top), Vec2(left, top + pull));
    path.addLineToPoint(Vec2(left, bottom - iconRadius));
    path.addCurveToPoint(
        Vec2(left + iconRadius, bottom), Vec2(left, bottom - pull), Vec2(left + pull, bottom)
    );
    if (isCut) {
        path.addLineToPoint(Vec2(20.2, bottom));
    } else {
        path.closeSubpath();
    }
    return path;
}

// The four corners, two dashes above and below and one at each side.
lightmorph::Path dashes(bool isCut) {
    constexpr double left = iconLine / 2;
    constexpr double top = iconLine / 2;
    constexpr double right = iconSize.width - iconLine / 2;
    constexpr double bottom = iconSize.height - iconLine / 2;
    constexpr double pull = iconRadius * 0.4477;
    constexpr double reach = 5.2;
    lightmorph::Path path;
    const auto corner = [&](double x, double y, double toX, double toY) {
        path.moveToPoint(Vec2(x, y + toY * reach));
        path.addLineToPoint(Vec2(x, y + toY * iconRadius));
        path.addCurveToPoint(Vec2(x + toX * iconRadius, y), Vec2(x, y + toY * pull), Vec2(x + toX * pull, y));
        path.addLineToPoint(Vec2(x + toX * reach, y));
    };
    const auto dash = [&](double fromX, double fromY, double toX, double toY) {
        path.moveToPoint(Vec2(fromX, fromY));
        path.addLineToPoint(Vec2(toX, toY));
    };
    corner(left, top, 1, 1);
    corner(right, top, -1, 1);
    corner(left, bottom, 1, -1);
    dash(8.1, top, 13.6, top);
    dash(15.4, top, 20.9, top);
    dash(8.1, bottom, 13.6, bottom);
    dash(left, 8.1, left, 14.4);
    if (isCut) {
        dash(15.4, bottom, 20.2, bottom);
        dash(right, 8.1, right, 10.7);
    } else {
        dash(15.4, bottom, 20.9, bottom);
        dash(right, 8.1, right, 14.4);
        corner(right, bottom, -1, -1);
    }
    return path;
}

std::shared_ptr<View> makeIcon(CaptureMode mode, bool records) {
    const auto icon = std::make_shared<View>();
    icon->setBounds({0, 0, iconSize.width + (records ? discRight : 0), iconSize.height});
    if (mode == CaptureMode::Part) {
        icon->addSubview(makeLines(
            records ? tr("Dashes With Disc") : tr("Dashes"),
            [records](lightmorph::Rect, const auto &) { return dashes(records); },
            iconLine,
            false
        ));
    } else {
        icon->addSubview(makeLines(
            records ? tr("Window With Disc") : tr("Window"),
            [records](lightmorph::Rect, const auto &) { return outline(records); },
            iconLine,
            false
        ));
    }
    if (mode == CaptureMode::Screen) {
        // Its menu bar and its dock.
        icon->addSubview(makeFilled({iconLine, 4.2, iconSize.width - 2 * iconLine, 1.6}, 0));
        icon->addSubview(makeFilled({5.2, 14.7, records ? 14.4 : 18.4, 3.8}, 1));
    } else if (mode == CaptureMode::Window) {
        for (const double x : {5.4, 9.0, 12.6}) {
            icon->addSubview(makeFilled({x - 1, 4.4, 2, 2}, 1));
        }
    }
    if (records) {
        const auto ring = ShapeView::create(Shape::circle(), std::nullopt);
        ring->setStroke(gray());
        StrokeStyle style;
        style.lineWidth = discLine;
        style.isInside = true;
        ring->setStrokeStyle(style);
        ring->setFrame({discCenter.x - discSide / 2, discCenter.y - discSide / 2, discSide, discSide});
        icon->addSubview(ring);
        icon->addSubview(makeFilled(
            {discCenter.x - discFill / 2, discCenter.y - discFill / 2, discFill, discFill}, discFill / 2
        ));
    }
    icon->setUserInteractionEnabled(false);
    return icon;
}

// A cross in a disc.
std::shared_ptr<View> makeCross() {
    const auto disc = makeFilled({0, 0, closeSize, closeSize}, closeSize / 2);
    const auto lines = makeLines(
        tr("Cross"),
        [](lightmorph::Rect rect, const auto &) {
            constexpr double reach = 2.8;
            const double center = rect.size.width / 2;
            lightmorph::Path path;
            for (const double way : {-1.0, 1.0}) {
                path.moveToPoint(Vec2(center - reach, center - way * reach));
                path.addLineToPoint(Vec2(center + reach, center + way * reach));
            }
            return path;
        },
        1.4,
        true
    );
    lines->setStroke(Color::systemBackground());
    lines->setFrame(disc->bounds());
    disc->addSubview(lines);
    disc->setUserInteractionEnabled(false);
    return disc;
}

const char *nameOf(CaptureMode mode, bool records) {
    switch (mode) {
        case CaptureMode::Screen:
            return records ? tr("Record Entire Screen") : tr("Capture Entire Screen");
        case CaptureMode::Window:
            return records ? tr("Record Selected Window") : tr("Capture Selected Window");
        case CaptureMode::Part:
            break;
    }
    return records ? tr("Record Selected Portion") : tr("Capture Selected Portion");
}

std::shared_ptr<Label> makeText(std::string text, Color color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(textSize, FontWeight::Medium));
    label->setTextColor(std::move(color));
    label->setText(std::move(text));
    label->setUserInteractionEnabled(false);
    return label;
}

std::shared_ptr<Button> makeButton(double radius) {
    const auto button = std::make_shared<Button>();
    ButtonConfiguration configuration;
    configuration.cornerRadius = radius;
    button->setConfiguration(configuration);
    return button;
}

void centerIn(View &view, lightmorph::Size room) {
    const auto fitting = view.sizeThatFits({200, 200});
    const lightmorph::Size size{std::ceil(fitting.width), std::ceil(fitting.height)};
    view.setBounds({0, 0, size.width, size.height});
    view.setCenter({room.width / 2, room.height / 2});
}

} // namespace

std::shared_ptr<CaptureBar> CaptureBar::create(
    const std::optional<std::string> &group, Actions actions, bool hasWindows, bool canRecord
) {
    const auto bar = makeGlass<CaptureBar>(group);
    bar->layer()->setCornerRadius(cornerRadius);
    bar->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    bar->actions_ = std::move(actions);
    const auto &content = bar->contentView();

    const auto close = makeButton(closeSize);
    close->setAccessibilityLabel(tr("Close"));
    // Larger than what is seen of it.
    const lightmorph::Size closeRoom{firstMode - 6, modeSize.height};
    close->setFrame(
        {closeCenter - closeRoom.width / 2, middle - closeRoom.height / 2, closeRoom.width, closeRoom.height}
    );
    const auto cross = makeCross();
    cross->setCenter({closeRoom.width / 2, closeRoom.height / 2});
    close->addSubview(cross);
    close->addAction(
        [self = bar.get()](const auto &) {
            // It takes this away.
            const auto end = self->actions_.close;
            end();
        },
        ControlEvent::TouchUpInside
    );
    content->addSubview(close);

    double left = bar->addModes(false, hasWindows, firstMode);
    bar->addLine(left);
    if (canRecord) {
        left = bar->addModes(true, hasWindows, left + afterLine);
        bar->addLine(left);
    }

    bar->options_ = makeButton(optionsRadius);
    bar->options_->setAccessibilityLabel(tr("Options"));
    bar->options_->setFrame({left + gap, middle - modeSize.height / 2, optionsWidth, modeSize.height});
    const auto options = makeText(tr("Options"), gray());
    centerIn(*options, bar->options_->bounds().size);
    options->setCenter({options->center().x - 6, options->center().y});
    const auto arrow = std::make_shared<ImageView>(Image::systemNamed(
        "chevron.down", ImageSymbolConfiguration::withPointSize(9, ImageSymbolWeight::Semibold)
    ));
    arrow->setTintColor(gray());
    arrow->setUserInteractionEnabled(false);
    centerIn(*arrow, bar->options_->bounds().size);
    arrow->setCenter({options->center().x + options->bounds().size.width / 2 + 10, arrow->center().y});
    bar->options_->addSubview(options);
    bar->options_->addSubview(arrow);
    // With the press, as the menus of the header.
    bar->options_->addAction(
        [self = bar.get()](const auto &) { self->actions_.openOptions(); }, ControlEvent::TouchDown
    );
    content->addSubview(bar->options_);

    bar->take_ = std::make_shared<Button>();
    const auto place = bar->options_->frame();
    bar->take_->setFrame(
        {place.origin.x + place.size.width + gap, place.origin.y, takeWidth, modeSize.height}
    );
    // The background of a configuration goes over what is put in the button.
    const auto blue = std::make_shared<View>();
    blue->setBackgroundColor(Color::systemBlue());
    blue->layer()->setCornerRadius(takeRadius);
    blue->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    blue->setUserInteractionEnabled(false);
    blue->setFrame(bar->take_->bounds());
    bar->take_->addSubview(blue);
    bar->takeTitle_ = makeText("", Color::white());
    bar->take_->addSubview(bar->takeTitle_);
    bar->take_->addAction(
        [self = bar.get()](const auto &) {
            const auto take = self->actions_.take;
            take();
        },
        ControlEvent::TouchUpInside
    );
    content->addSubview(bar->take_);
    bar->setMode(CaptureMode::Screen, false);
    return bar;
}

double CaptureBar::addModes(bool records, bool hasWindows, double left) {
    const double pitch = records ? recordPitch : modePitch;
    for (const CaptureMode mode : {CaptureMode::Screen, CaptureMode::Window, CaptureMode::Part}) {
        if (mode == CaptureMode::Window && !hasWindows) {
            continue;
        }
        const auto button = makeButton(modeRadius);
        button->setConfigurationUpdateHandler([](const std::shared_ptr<Button> &button) {
            auto configuration = *button->configuration();
            configuration.backgroundColor =
                button->isSelected() ? Color::label().withAlphaComponent(chosenAlpha) : Color::clear();
            button->setConfiguration(configuration);
        });
        button->setAccessibilityLabel(nameOf(mode, records));
        button->setFrame({left, middle - modeSize.height / 2, modeSize.width, modeSize.height});
        const auto icon = makeIcon(mode, records);
        icon->setCenter({modeSize.width / 2, modeSize.height / 2 - (records ? recordRise : 0)});
        button->addSubview(icon);
        button->addAction(
            [this, mode, records](const auto &) { actions_.choose(mode, records); },
            ControlEvent::TouchUpInside
        );
        contentView()->addSubview(button);
        modes_.push_back({mode, records, button});
        left += pitch;
    }
    return left - pitch + modeSize.width + beforeLine;
}

void CaptureBar::addLine(double x) {
    const auto line = std::make_shared<View>();
    line->setBackgroundColor(Color::separator());
    line->setFrame({x, middle - lineHeight / 2, 1, lineHeight});
    contentView()->addSubview(line);
}

void CaptureBar::setMode(CaptureMode mode, bool records) {
    mode_ = mode;
    records_ = records;
    for (const Mode &each : modes_) {
        each.button->setSelected(each.mode == mode && each.records == records);
    }
    setSeconds({});
}

void CaptureBar::setSeconds(std::optional<int> seconds) {
    const std::string title = seconds ? std::to_string(*seconds) : records_ ? tr("Record") : tr("Capture");
    takeTitle_->setText(title);
    take_->setAccessibilityLabel(title);
    centerIn(*takeTitle_, take_->bounds().size);
    take_->setHidden(mode_ == CaptureMode::Window && !seconds);
    take_->setUserInteractionEnabled(!seconds);
    options_->setUserInteractionEnabled(!seconds);
    for (const Mode &each : modes_) {
        each.button->setUserInteractionEnabled(!seconds);
    }
}

double CaptureBar::width() const {
    const auto last = take_->isHidden() ? options_->frame() : take_->frame();
    return last.origin.x + last.size.width + edge;
}

} // namespace dewmorph
