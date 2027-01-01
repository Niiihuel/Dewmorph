//
//  Created by niihuel on 2027/1/1.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Menus/TileSymbols.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <cmath>
#include <functional>
#include <map>
#include <numbers>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Path;
using lightmorph::path::Vec2;

// In a tile whose side is 1.
class Pen {
    public:
    Path path;

    void line(Vec2 from, Vec2 to) {
        path.moveToPoint(from);
        path.addLineToPoint(to);
    }

    void curve(Vec2 from, Vec2 control, Vec2 to) {
        path.moveToPoint(from);
        path.addQuadCurveToPoint(to, control);
    }

    void oval(Vec2 center, double across, double up) {
        path.appendPath(Path::ellipse({center.x - across, center.y - up, 2 * across, 2 * up}));
    }

    void box(double x, double y, double width, double height, double radius) {
        path.appendPath(Path::roundedRectangle({x, y, width, height}, radius));
    }

    // The left half of a disc, or the right one.
    void half(Vec2 center, double radius, bool isLeft) {
        const double reach = (isLeft ? -1 : 1) * radius * 4 / 3;
        path.moveToPoint({center.x, center.y - radius});
        path.addCurveToPoint(
            {center.x, center.y + radius},
            {center.x + reach, center.y - radius},
            {center.x + reach, center.y + radius}
        );
        path.closeSubpath();
    }
};

Vec2 around(Vec2 center, double radius, double turn) {
    const double angle = 2 * std::numbers::pi * turn;
    return {center.x + radius * std::sin(angle), center.y - radius * std::cos(angle)};
}

void drawGear(Pen &pen, Vec2 center, double size) {
    constexpr int teeth = 20;
    pen.oval(center, 0.29 * size, 0.29 * size);
    pen.oval(center, 0.06 * size, 0.06 * size);
    for (int tooth = 0; tooth < teeth; ++tooth) {
        const double turn = static_cast<double>(tooth) / teeth;
        pen.line(around(center, 0.29 * size, turn), around(center, 0.36 * size, turn));
    }
    for (const double turn : {0.25, 0.5833, 0.9167}) {
        pen.line(around(center, 0.06 * size, turn), around(center, 0.29 * size, turn));
    }
}

void drawGlobe(Pen &pen, Vec2 center, double radius) {
    pen.oval(center, radius, radius);
    pen.oval(center, radius * 0.45, radius);
    pen.line({center.x - radius, center.y}, {center.x + radius, center.y});
    for (const double side : {-1.0, 1.0}) {
        const double y = center.y + side * radius * 0.55;
        const double half = radius * 0.83;
        pen.curve({center.x - half, y}, {center.x, y - side * radius * 0.25}, {center.x + half, y});
    }
}

class Drawing final : public View {
    public:
    explicit Drawing(double side) : side_(side) {}

    void stroke(const std::string &name, double width, const std::function<void(Pen &)> &draw) {
        const auto view = add(name, std::nullopt, draw);
        StrokeStyle style;
        style.lineWidth = width * side_;
        style.lineCap = lightmorph::path::LineCap::Round;
        style.lineJoin = lightmorph::path::LineJoin::Round;
        view->setStrokeStyle(style);
        view->setStroke(Color::white());
    }

    void fill(const std::string &name, const Color &color, const std::function<void(Pen &)> &draw) {
        add(name, color, draw);
    }

    void image(const char *name, double size, double x, double y) {
        const auto view = std::make_shared<ImageView>(
            Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(side_ * size))
        );
        view->setContentGravity(lightmorph::ContentGravity::Center);
        view->setTintColor(Color::white());
        view->setFrame({x * side_, y * side_, side_, side_});
        addSubview(view);
    }

    private:
    std::shared_ptr<ShapeView>
    add(const std::string &name, std::optional<Color> color, const std::function<void(Pen &)> &draw) {
        const auto view = ShapeView::create(
            Shape::custom(
                "tile " + name,
                [draw](lightmorph::Rect rect, const std::vector<double> &) {
                    Pen pen;
                    draw(pen);
                    pen.path.applyTransform(
                        rect.size.width, 0, 0, rect.size.height, rect.origin.x, rect.origin.y
                    );
                    return pen.path;
                }
            ),
            color ? std::optional<ShapeView::Paint>(*color) : std::nullopt
        );
        view->setFrame({0, 0, side_, side_});
        addSubview(view);
        return view;
    }

    const double side_;
};

using Draw = std::function<void(Drawing &, const Color &color)>;

const Vec2 middle{0.5, 0.5};

} // namespace

std::shared_ptr<View> makeTileSymbol(const std::string &name, const Color &color, double side) {
    static const std::map<std::string, Draw> all{
        {"own.gear",
         [](Drawing &to, const Color &) {
             to.stroke("gear", 0.05, [](Pen &pen) { drawGear(pen, middle, 1); });
         }},
        {"own.gear.badge",
         [](Drawing &to, const Color &color) {
             to.stroke("gear", 0.05, [](Pen &pen) { drawGear(pen, middle, 1); });
             to.fill("gear gap", color, [](Pen &pen) { pen.oval({0.74, 0.27}, 0.17, 0.17); });
             to.fill("gear dot", Color::white(), [](Pen &pen) { pen.oval({0.74, 0.27}, 0.1, 0.1); });
         }},
        {"own.globe",
         [](Drawing &to, const Color &) {
             to.stroke("globe", 0.05, [](Pen &pen) { drawGlobe(pen, middle, 0.34); });
         }},
        {"own.globe.stand",
         [](Drawing &to, const Color &) {
             to.stroke("globe stand", 0.05, [](Pen &pen) {
                 drawGlobe(pen, {0.5, 0.38}, 0.25);
                 pen.line({0.5, 0.63}, {0.5, 0.76});
                 pen.line({0.22, 0.81}, {0.78, 0.81});
             });
             to.fill("globe foot", Color::white(), [](Pen &pen) { pen.oval({0.5, 0.81}, 0.06, 0.06); });
         }},
        {"own.flower",
         [](Drawing &to, const Color &) {
             to.stroke("flower", 0.045, [](Pen &pen) {
                 for (int petal = 0; petal < 8; ++petal) {
                     pen.oval(around(middle, 0.235, petal / 8.0), 0.11, 0.11);
                 }
                 pen.oval(middle, 0.12, 0.12);
             });
         }},
        {"own.bell.badge",
         [](Drawing &to, const Color &color) {
             to.image("bell.fill", 0.68, 0, 0);
             to.fill("bell gap", color, [](Pen &pen) { pen.oval({0.68, 0.29}, 0.17, 0.17); });
             to.fill("bell dot", Color::white(), [](Pen &pen) { pen.oval({0.68, 0.29}, 0.11, 0.11); });
         }},
        {"own.appearance",
         [](Drawing &to, const Color &color) {
             to.stroke("appearance", 0.06, [](Pen &pen) { pen.oval(middle, 0.32, 0.32); });
             to.fill("appearance light", Color::white(), [](Pen &pen) {
                 pen.half(middle, 0.32, true);
                 pen.half(middle, 0.15, false);
             });
             to.fill("appearance dark", color, [](Pen &pen) { pen.half(middle, 0.15, true); });
         }},
        {"own.display",
         [](Drawing &to, const Color &) {
             to.stroke("display", 0.06, [](Pen &pen) {
                 pen.box(0.19, 0.23, 0.62, 0.43, 0.06);
                 pen.line({0.36, 0.79}, {0.64, 0.79});
             });
             to.fill("display light", Color::white().withAlphaComponent(0.55F), [](Pen &pen) {
                 pen.box(0.22, 0.26, 0.56, 0.37, 0.03);
             });
             to.fill("display foot", Color::white(), [](Pen &pen) { pen.box(0.43, 0.68, 0.14, 0.1, 0); });
         }},
        {"own.lock.dots",
         [](Drawing &to, const Color &) {
             to.image("lock.fill", 0.5, 0, -0.12);
             to.fill("lock dots", Color::white(), [](Pen &pen) {
                 for (const double x : {0.26, 0.42, 0.58, 0.74}) {
                     pen.oval({x, 0.78}, 0.05, 0.05);
                 }
             });
         }},
        {"own.ethernet", [](Drawing &to, const Color &) {
             to.stroke("ethernet", 0.06, [](Pen &pen) {
                 for (const double side : {-1.0, 1.0}) {
                     pen.line({0.5 + side * 0.23, 0.36}, {0.5 + side * 0.36, 0.5});
                     pen.line({0.5 + side * 0.36, 0.5}, {0.5 + side * 0.23, 0.64});
                 }
             });
             to.fill("ethernet dots", Color::white(), [](Pen &pen) {
                 for (const double x : {0.37, 0.5, 0.63}) {
                     pen.oval({x, 0.5}, 0.035, 0.035);
                 }
             });
         }}
    };
    const auto found = all.find(name);
    if (found == all.end()) {
        return nullptr;
    }
    const auto drawing = std::make_shared<Drawing>(side);
    drawing->setUserInteractionEnabled(false);
    drawing->setFrame({0, 0, side, side});
    found->second(*drawing, color);
    return drawing;
}

} // namespace dewmorph
