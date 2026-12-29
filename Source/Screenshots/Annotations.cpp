//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/Annotations.h"
#include "Images/Pixels.h"
#include "Morphglass/Views/Canvas/Canvas.h"
#include "Typeset/TextLayout.h"
#include <algorithm>
#include <cairo.h>
#include <cmath>
#include <numbers>
#include <ranges>

namespace dewmorph {
namespace {
using lightmorph::Path;
using lightmorph::Point;
using lightmorph::Rect;
using lightmorph::path::Vec2;
using morphglass::Color;
using Kind = Annotation::Kind;

// Of the lines of a text, in sizes of its letters, as the kit draws them.
constexpr double underlinePosition = 0.1;
constexpr double textLine = 0.05;
constexpr double loupeBorder = 1;
constexpr double farthestZoom = 6;
// Where the handle for the size of a loupe is, and how far from it the other one begins and ends.
constexpr double sizeAngle = std::numbers::pi / 4;
constexpr double zoomGap = std::numbers::pi / 6;
constexpr double zoomTurn = 2 * (std::numbers::pi - zoomGap);
// Of the head of an arrow, for a line of this width, and half of its angle.
constexpr double headLength = 4;
constexpr double shortestHead = 6;
constexpr double headAngle = 0.55;

Vec2 at(Point point) {
    return {point.x, point.y};
}

Point middleOf(const Rect &box) {
    return {box.origin.x + box.size.width / 2, box.origin.y + box.size.height / 2};
}

Path outlineOf(const Annotation &mark) {
    const auto &points = mark.points;
    const Point first = points.front();
    const Point last = points.back();
    Path path;
    switch (mark.kind) {
        case Kind::Pen:
        case Kind::Highlight:
            path.moveToPoint(at(first));
            // It turns at the points and goes through the middle of each two, for a line without corners. One
            // that goes back has one.
            for (size_t index = 1; index + 1 < points.size(); ++index) {
                const Point turn = points[index];
                const Point before = points[index - 1];
                const Point next = points[index + 1];
                const Vec2 middle((turn.x + next.x) / 2, (turn.y + next.y) / 2);
                if ((turn.x - before.x) * (next.x - turn.x) + (turn.y - before.y) * (next.y - turn.y) > 0) {
                    path.addQuadCurveToPoint(middle, at(turn));
                } else {
                    path.addLineToPoint(at(turn));
                    path.addLineToPoint(middle);
                }
            }
            // A press alone is a dot.
            path.addLineToPoint(points.size() > 1 ? at(last) : Vec2(last.x + 0.01, last.y));
            break;
        case Kind::Arrow: {
            const double back = std::atan2(first.y - last.y, first.x - last.x);
            const double length = shortestHead + headLength * mark.size;
            const auto side = [&](double angle) {
                return Vec2(
                    last.x + length * std::cos(back + angle), last.y + length * std::sin(back + angle)
                );
            };
            path.moveToPoint(side(-headAngle));
            path.addLineToPoint(at(last));
            path.addLineToPoint(side(headAngle));
            [[fallthrough]];
        }
        case Kind::Line:
            path.moveToPoint(at(first));
            path.addLineToPoint(at(last));
            break;
        case Kind::Rectangle:
            path = Path::rectangle(boxOf(mark));
            break;
        case Kind::Oval:
        case Kind::Loupe:
            path = Path::ellipse(boxOf(mark));
            break;
        case Kind::Signature: {
            path = outlineOf(*mark.signature);
            const Rect own = boxOf(*mark.signature);
            const Rect box = boxOf(mark);
            const bool isAside = mark.turns % 2 != 0;
            const double x = (isAside ? box.size.height : box.size.width) / own.size.width;
            const double y = (isAside ? box.size.width : box.size.height) / own.size.height;
            path.applyTransform(
                x,
                0,
                0,
                y,
                -x * (own.origin.x + own.size.width / 2),
                -y * (own.origin.y + own.size.height / 2)
            );
            for (int turn = 0; turn < mark.turns; ++turn) {
                path.applyTransform(0, -1, 1, 0, 0, 0);
            }
            const Point middle = middleOf(box);
            path.applyTransform(1, 0, 0, 1, middle.x, middle.y);
            break;
        }
        case Kind::Text:
        case Kind::Crop:
            break;
    }
    return path;
}

std::shared_ptr<const typeset::TextLayout> layoutOf(const Annotation &mark) {
    const auto color = mark.color.components();
    return typeset::TextLayout::create(
        typeset::AttributedString(
            mark.text,
            {.font = mark.font->typesetFont(),
             .foregroundColor = {color.red, color.green, color.blue, color.alpha}}
        )
    );
}

void setColor(cairo_t *context, const Color &color) {
    const auto parts = color.components();
    cairo_set_source_rgba(context, parts.red, parts.green, parts.blue, parts.alpha);
}

void addPath(cairo_t *context, const Path &path) {
    cairo_new_path(context);
    path.enumerateElements([context](lightmorph::path::Verb verb, const Vec2 *points, size_t) {
        using lightmorph::path::Verb;
        switch (verb) {
            case Verb::Move:
                cairo_move_to(context, points[0].x, points[0].y);
                break;
            case Verb::Line:
                cairo_line_to(context, points[0].x, points[0].y);
                break;
            case Verb::Quad: {
                // Cairo has cubic curves only.
                double x = 0;
                double y = 0;
                cairo_get_current_point(context, &x, &y);
                const auto &[control, end] = std::pair(points[0], points[1]);
                cairo_curve_to(
                    context,
                    x + (control.x - x) * 2 / 3,
                    y + (control.y - y) * 2 / 3,
                    end.x + (control.x - end.x) * 2 / 3,
                    end.y + (control.y - end.y) * 2 / 3,
                    end.x,
                    end.y
                );
                break;
            }
            case Verb::Cubic:
                cairo_curve_to(
                    context, points[0].x, points[0].y, points[1].x, points[1].y, points[2].x, points[2].y
                );
                break;
            case Verb::Close:
                cairo_close_path(context);
                break;
        }
        return true;
    });
}

void drawText(cairo_t *context, const Annotation &mark, double scale) {
    const auto layout = layoutOf(mark);
    const auto bitmap = layout ? layout->rasterize(layout->size(), scale) : nullptr;
    if (!bitmap) {
        return;
    }
    cairo_surface_t *letters = cairo_image_surface_create_for_data(
        const_cast<unsigned char *>(bitmap->pixels().data()),
        CAIRO_FORMAT_ARGB32,
        static_cast<int>(bitmap->width()),
        static_cast<int>(bitmap->height()),
        static_cast<int>(bitmap->bytesPerRow())
    );
    const auto size = layout->size();
    const Point middle = middleOf(boxOf(mark));
    cairo_save(context);
    cairo_translate(context, middle.x, middle.y);
    cairo_rotate(context, -mark.turns * std::numbers::pi / 2);
    cairo_translate(context, -size.width / 2, -size.height / 2);
    const auto addLine = [&](double y) {
        const auto &line = layout->lines().front();
        setColor(context, mark.color);
        cairo_rectangle(
            context, line.baseline.x, line.baseline.y + y, line.width, textLine * mark.font->pointSize()
        );
        cairo_fill(context);
    };
    if (mark.isUnderlined) {
        addLine(underlinePosition * mark.font->pointSize());
    }
    if (mark.isStruck) {
        addLine(-(mark.font->xHeight() + textLine * mark.font->pointSize()) / 2);
    }
    cairo_scale(context, 1 / scale, 1 / scale);
    cairo_set_source_surface(context, letters, 0, 0);
    cairo_paint(context);
    cairo_restore(context);
    cairo_surface_destroy(letters);
}

// What is there by now, larger.
void drawLoupe(cairo_t *context, const Annotation &mark, double scale) {
    cairo_surface_t *surface = cairo_get_target(context);
    cairo_surface_t *under = cairo_surface_create_similar_image(
        surface,
        CAIRO_FORMAT_ARGB32,
        cairo_image_surface_get_width(surface),
        cairo_image_surface_get_height(surface)
    );
    cairo_t *copy = cairo_create(under);
    cairo_set_source_surface(copy, surface, 0, 0);
    cairo_paint(copy);
    cairo_destroy(copy);
    const Point middle = middleOf(boxOf(mark));
    const Path rim = outlineOf(mark);
    cairo_save(context);
    addPath(context, rim);
    cairo_clip(context);
    cairo_translate(context, middle.x, middle.y);
    cairo_scale(context, mark.zoom / scale, mark.zoom / scale);
    cairo_set_source_surface(context, under, -middle.x * scale, -middle.y * scale);
    cairo_paint(context);
    cairo_restore(context);
    cairo_surface_destroy(under);
    addPath(context, rim);
    setColor(context, Color::gray());
    cairo_set_line_width(context, loupeBorder);
    cairo_stroke(context);
}

double zoomAngle(double zoom) {
    return sizeAngle - zoomGap - (zoom - 1) / (farthestZoom - 1) * zoomTurn;
}

} // namespace

std::shared_ptr<const morphglass::Image>
turned(const std::shared_ptr<const morphglass::Image> &picture, int turns) {
    const auto size = picture->pixelSize();
    auto width = static_cast<size_t>(size.width);
    auto height = static_cast<size_t>(size.height);
    std::vector<uint8_t> bytes;
    if (turns == 0 || !picture->source()->rasterize(width, height, size, bytes)) {
        return picture;
    }
    std::vector<uint32_t> values(width * height);
    std::memcpy(values.data(), bytes.data(), values.size() * 4);
    std::vector<uint32_t> next(values.size());
    for (int turn = 0; turn < turns; ++turn) {
        for (size_t y = 0; y < height; ++y) {
            for (size_t x = 0; x < width; ++x) {
                next[(width - 1 - x) * height + y] = values[y * width + x];
            }
        }
        std::swap(values, next);
        std::swap(width, height);
    }
    return morphglass::Image::fromSource(
        std::make_shared<Pixels>(width, height, std::move(values), picture->source()->isOpaque()),
        picture->scale()
    );
}

Markup turnedLeft(Markup markup, lightmorph::Size picture) {
    const auto turn = [&](const Rect &box) {
        return Rect{
            box.origin.y, picture.width - box.origin.x - box.size.width, box.size.height, box.size.width
        };
    };
    for (Annotation &mark : markup.marks) {
        if (mark.kind == Kind::Text) {
            mark.points = {turn(boxOf(mark)).origin};
        } else {
            for (Point &point : mark.points) {
                point = {point.y, picture.width - point.x};
            }
        }
        mark.turns = (mark.turns + 1) % 4;
    }
    if (markup.crop) {
        markup.crop = turn(*markup.crop);
    }
    markup.turns = (markup.turns + 1) % 4;
    return markup;
}

Rect boxOf(const Annotation &mark) {
    if (mark.kind == Kind::Text) {
        const auto layout = layoutOf(mark);
        const auto size = layout ? layout->size() : typeset::Size{};
        const bool isAside = mark.turns % 2 != 0;
        return {
            mark.points[0].x,
            mark.points[0].y,
            isAside ? size.height : size.width,
            isAside ? size.width : size.height
        };
    }
    const auto [left, right] = std::ranges::minmax(mark.points | std::views::transform(&Point::x));
    const auto [top, bottom] = std::ranges::minmax(mark.points | std::views::transform(&Point::y));
    return {left, top, right - left, bottom - top};
}

double distance(Point point, Point start, Point end) {
    const Point along{end.x - start.x, end.y - start.y};
    const double length = along.x * along.x + along.y * along.y;
    const double part = ((point.x - start.x) * along.x + (point.y - start.y) * along.y) / length;
    const double at = length == 0 ? 0 : std::clamp(part, 0.0, 1.0);
    return std::hypot(start.x + at * along.x - point.x, start.y + at * along.y - point.y);
}

bool isOn(const Annotation &mark, Point point, double reach) {
    if (mark.kind != Kind::Pen && mark.kind != Kind::Highlight && mark.kind != Kind::Arrow &&
        mark.kind != Kind::Line) {
        const Rect box = boxOf(mark);
        const auto isIn = [&](double more) {
            const double across = box.size.width / 2 + more;
            const double down = box.size.height / 2 + more;
            if (across <= 0 || down <= 0) {
                return false;
            }
            // From the middle to the sides.
            const double x = std::abs(point.x - box.origin.x - box.size.width / 2) / across;
            const double y = std::abs(point.y - box.origin.y - box.size.height / 2) / down;
            return mark.kind == Kind::Oval || mark.kind == Kind::Loupe ? std::hypot(x, y) <= 1
                                                                       : std::max(x, y) <= 1;
        };
        const bool isShape = mark.kind == Kind::Rectangle || mark.kind == Kind::Oval;
        const double line = isShape ? mark.size / 2 : 0;
        return isIn(reach + line) && (!isShape || mark.fill || !isIn(-reach - line));
    }
    for (size_t index = 0; index < mark.points.size(); ++index) {
        const Point start = mark.points[index - std::min<size_t>(index, 1)];
        if (distance(point, start, mark.points[index]) <= reach + mark.size / 2) {
            return true;
        }
    }
    return false;
}

std::vector<Point> handlesOf(const Annotation &mark) {
    if (mark.kind == Kind::Text) {
        return {};
    }
    if (mark.kind == Kind::Arrow || mark.kind == Kind::Line) {
        return mark.points;
    }
    const Rect box = boxOf(mark);
    if (mark.kind == Kind::Loupe) {
        const Point middle = middleOf(box);
        const auto around = [&](double angle) {
            return Point{
                middle.x + box.size.width / 2 * std::cos(angle),
                middle.y + box.size.width / 2 * std::sin(angle)
            };
        };
        return {around(sizeAngle), around(zoomAngle(mark.zoom))};
    }
    std::vector<Point> handles;
    for (const Point side : handleSides) {
        handles.push_back(
            {box.origin.x + box.size.width * (side.x + 1) / 2,
             box.origin.y + box.size.height * (side.y + 1) / 2}
        );
    }
    return handles;
}

Annotation moved(Annotation mark, Point by) {
    for (Point &point : mark.points) {
        point = {point.x + by.x, point.y + by.y};
    }
    return mark;
}

Annotation stretched(Annotation mark, size_t handle, Point by) {
    if (mark.kind == Kind::Arrow || mark.kind == Kind::Line) {
        Point &end = mark.points[handle];
        end = {end.x + by.x, end.y + by.y};
        return mark;
    }
    if (mark.kind == Kind::Loupe) {
        const Rect box = boxOf(mark);
        const Point middle = middleOf(box);
        const Point from = handlesOf(mark)[handle];
        const double x = from.x + by.x - middle.x;
        const double y = from.y + by.y - middle.y;
        if (handle == 0) {
            const double radius = std::max(std::hypot(x, y), 8.0);
            mark.points = {{middle.x - radius, middle.y - radius}, {middle.x + radius, middle.y + radius}};
        } else {
            // How far it is from its start, to the left.
            const double turn =
                std::remainder(sizeAngle - std::atan2(y, x) - std::numbers::pi, 2 * std::numbers::pi);
            const double part = std::clamp((turn + zoomTurn / 2) / zoomTurn, 0.0, 1.0);
            mark.zoom = 1 + part * (farthestZoom - 1);
        }
        return mark;
    }
    const auto stretch = [](double value, double start, double length, double side, double by) {
        if (side == 0 || length == 0) {
            return value;
        }
        const double fixed = side < 0 ? start + length : start;
        // It can turn over, but not end flat, which no handle would undo.
        const double now = length + side * by;
        return fixed + (value - fixed) * (std::abs(now) < 1 ? 1 : now) / length;
    };
    const Rect box = boxOf(mark);
    const Point side = handleSides[handle];
    for (Point &point : mark.points) {
        point = {
            stretch(point.x, box.origin.x, box.size.width, side.x, by.x),
            stretch(point.y, box.origin.y, box.size.height, side.y, by.y)
        };
    }
    return mark;
}

void draw(
    std::span<const Annotation> marks,
    const std::shared_ptr<const morphglass::Image> &picture,
    morphglass::GraphicsContext &context
) {
    for (size_t index = 0; index < marks.size(); ++index) {
        const Annotation &mark = marks[index];
        const Path path = outlineOf(mark);
        const morphglass::StrokeStyle line{
            .lineWidth = mark.size,
            .lineCap = lightmorph::path::LineCap::Round,
            .lineJoin = lightmorph::path::LineJoin::Round
        };
        if (mark.kind == Kind::Text) {
            auto own = context;
            auto upright = mark;
            upright.turns = 0;
            const auto size = boxOf(upright).size;
            const Point middle = middleOf(boxOf(mark));
            own.translateBy(middle.x, middle.y);
            own.rotateBy(-mark.turns * std::numbers::pi / 2);
            own.draw(
                morphglass::AttributedString(
                    mark.text,
                    {.font = mark.font,
                     .foregroundColor = mark.color,
                     .underline = mark.isUnderlined,
                     .strikethrough = mark.isStruck}
                ),
                Point{-size.width / 2, -size.height / 2},
                {0, 0}
            );
        } else if (mark.kind == Kind::Signature) {
            context.fill(path, mark.color);
        } else if (mark.kind == Kind::Loupe) {
            const Rect box = boxOf(mark);
            const Point middle = middleOf(box);
            // It shows those before it, which can be loupes: only the ones that it can see.
            std::vector<Annotation> under;
            for (const Annotation &other : marks.first(index)) {
                const Rect its = boxOf(other);
                const double reach = box.size.width / 2 / mark.zoom + other.size * headLength + shortestHead;
                if (std::abs(middleOf(its).x - middle.x) <= its.size.width / 2 + reach &&
                    std::abs(middleOf(its).y - middle.y) <= its.size.height / 2 + reach) {
                    under.push_back(other);
                }
            }
            auto own = context;
            own.clip(path);
            own.translateBy(middle.x, middle.y);
            own.scaleBy(mark.zoom, mark.zoom);
            own.translateBy(-middle.x, -middle.y);
            const auto whole = picture->size();
            own.draw(picture, Rect{0, 0, whole.width, whole.height});
            draw(under, picture, own);
            context.stroke(path, Color::gray(), {.lineWidth = loupeBorder});
        } else if (mark.kind == Kind::Highlight) {
            // What is clear in the layer would leave black there.
            const auto whole = picture ? picture->size() : lightmorph::Size{};
            auto own = context;
            own.setBlendMode(morphglass::GraphicsContext::BlendMode::Multiply);
            own.drawLayer([&](morphglass::GraphicsContext &layer) {
                layer.fill(Path::rectangle({-1, -1, whole.width + 2, whole.height + 2}), Color::white());
                layer.stroke(path, mark.color, line);
            });
        } else {
            if (mark.fill) {
                context.fill(path, *mark.fill);
            }
            context.stroke(path, mark.color, line);
        }
    }
}

std::shared_ptr<const morphglass::Image>
flatten(const std::shared_ptr<const morphglass::Image> &original, const Markup &markup) {
    const auto turnedPicture = turned(original, markup.turns);
    const morphglass::Image &picture = *turnedPicture;
    const auto size = picture.pixelSize();
    const auto width = static_cast<size_t>(size.width);
    const auto height = static_cast<size_t>(size.height);
    const double scale = picture.scale();
    const bool isOpaque = picture.source()->isOpaque();
    std::vector<uint8_t> bytes;
    if (!picture.source()->rasterize(width, height, size, bytes)) {
        return nullptr;
    }
    cairo_surface_t *surface = cairo_image_surface_create_for_data(
        bytes.data(),
        isOpaque ? CAIRO_FORMAT_RGB24 : CAIRO_FORMAT_ARGB32,
        static_cast<int>(width),
        static_cast<int>(height),
        static_cast<int>(width * 4)
    );
    cairo_t *context = cairo_create(surface);
    cairo_scale(context, scale, scale);
    cairo_set_line_cap(context, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(context, CAIRO_LINE_JOIN_ROUND);
    for (const Annotation &mark : markup.marks) {
        if (mark.kind == Kind::Text) {
            drawText(context, mark, scale);
        } else if (mark.kind == Kind::Loupe) {
            drawLoupe(context, mark, scale);
        } else if (mark.kind == Kind::Signature) {
            addPath(context, outlineOf(mark));
            setColor(context, mark.color);
            cairo_fill(context);
        } else {
            addPath(context, outlineOf(mark));
            if (mark.fill) {
                setColor(context, *mark.fill);
                cairo_fill_preserve(context);
            }
            setColor(context, mark.color);
            cairo_set_line_width(context, mark.size);
            cairo_set_operator(
                context, mark.kind == Kind::Highlight ? CAIRO_OPERATOR_MULTIPLY : CAIRO_OPERATOR_OVER
            );
            cairo_stroke(context);
            cairo_set_operator(context, CAIRO_OPERATOR_OVER);
        }
    }
    cairo_destroy(context);
    cairo_surface_flush(surface);
    cairo_surface_destroy(surface);

    const Rect kept = markup.crop.value_or(Rect{0, 0, size.width / scale, size.height / scale});
    const auto pixel = [scale](double at, size_t length) {
        return std::min(static_cast<size_t>(std::lround(std::max(at, 0.0) * scale)), length);
    };
    const size_t left = std::min(pixel(kept.origin.x, width), width - 1);
    const size_t top = std::min(pixel(kept.origin.y, height), height - 1);
    const size_t wide = std::max<size_t>(pixel(kept.origin.x + kept.size.width, width), left + 1) - left;
    const size_t high = std::max<size_t>(pixel(kept.origin.y + kept.size.height, height), top + 1) - top;
    std::vector<uint32_t> values(wide * high);
    for (size_t y = 0; y < high; ++y) {
        std::memcpy(values.data() + y * wide, bytes.data() + 4 * ((top + y) * width + left), 4 * wide);
    }
    return morphglass::Image::fromSource(
        std::make_shared<Pixels>(wide, high, std::move(values), isOpaque), scale
    );
}

} // namespace dewmorph
