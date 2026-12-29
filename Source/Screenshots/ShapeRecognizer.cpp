//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// How a stroke is measured, and how near it has to be, come from Neat's Recognizer and Geometry.
// Copyright (c) 2026 Monsef Kounka, MIT: see Licenses/Neat.txt.

#include "Screenshots/ShapeRecognizer.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace dewmorph {
namespace {
using lightmorph::Point;
using lightmorph::Rect;
using Kind = Annotation::Kind;
using Points = std::vector<Point>;

constexpr size_t sampleCount = 64;
// Of what is straight, for the distance between its ends.
constexpr double straightness = 0.06;
// Between the ends of what is closed, for its length.
constexpr double closedGap = 0.2;
constexpr double degree = std::numbers::pi / 180;
constexpr double levelAngle = 7 * degree;

double between(Point a, Point b) {
    return std::hypot(b.x - a.x, b.y - a.y);
}

double lengthOf(const Points &points) {
    double length = 0;
    for (size_t index = 1; index < points.size(); ++index) {
        length += between(points[index - 1], points[index]);
    }
    return length;
}

// As far from each other, for a fast and a slow hand to look the same.
Points resampled(const Points &points, double length) {
    const double step = length / static_cast<double>(sampleCount - 1);
    Points result{points.front()};
    double passed = 0;
    for (size_t index = 1; index < points.size(); ++index) {
        const Point from = points[index - 1];
        const double part = between(from, points[index]);
        while (part > 0 && passed + part >= step * static_cast<double>(result.size()) &&
               result.size() < sampleCount - 1) {
            const double at = (step * static_cast<double>(result.size()) - passed) / part;
            result.push_back(
                {from.x + (points[index].x - from.x) * at, from.y + (points[index].y - from.y) * at}
            );
        }
        passed += part;
    }
    result.push_back(points.back());
    return result;
}

double farthest(const Point *first, const Point *last, size_t *where = nullptr) {
    double most = 0;
    for (const Point *point = first; point <= last; ++point) {
        if (const double away = distance(*point, *first, *last); away > most) {
            most = away;
            if (where) {
                *where = static_cast<size_t>(point - first);
            }
        }
    }
    return most;
}

// Its corners: Ramer, Douglas and Peucker's. The last point is not added.
void addCorners(const Point *first, const Point *last, double tolerance, Points &corners) {
    size_t where = 0;
    if (farthest(first, last, &where) > tolerance) {
        addCorners(first, first + where, tolerance, corners);
        addCorners(first + where, last, tolerance, corners);
    } else {
        corners.push_back(*first);
    }
}

Rect boxAround(const Points &points) {
    return boxOf({.points = points});
}

Points cornersOf(const Rect &box) {
    return {box.origin, {box.origin.x + box.size.width, box.origin.y + box.size.height}};
}

// With equal sides when they almost are.
Rect evened(Rect box, double most) {
    const double width = box.size.width;
    const double height = box.size.height;
    if (std::max(width, height) >= most * std::min(width, height)) {
        return box;
    }
    const double side = (width + height) / 2;
    return {box.origin.x + (width - side) / 2, box.origin.y + (height - side) / 2, side, side};
}

// About its middle, to what is level, upright or halfway.
Points leveled(Point a, Point b) {
    const double angle = std::atan2(b.y - a.y, b.x - a.x);
    const double nearest = std::round(angle / (45 * degree)) * 45 * degree;
    if (std::abs(angle - nearest) >= levelAngle) {
        return {a, b};
    }
    const Point middle{(a.x + b.x) / 2, (a.y + b.y) / 2};
    const double x = std::cos(nearest) * between(a, b) / 2;
    const double y = std::sin(nearest) * between(a, b) / 2;
    return {{middle.x - x, middle.y - y}, {middle.x + x, middle.y + y}};
}

// A straight line, and at its end a small head to both of its sides.
std::optional<Points> arrowOf(const Points &points, double length) {
    const Rect box = boxAround(points);
    Points corners;
    addCorners(&points.front(), &points.back(), 0.04 * std::hypot(box.size.width, box.size.height), corners);
    if (corners.size() < 3) {
        return {};
    }
    const Point start = corners[0];
    const Point tip = corners[1];
    const double shaft = between(start, tip);
    if (shaft < 0.4 * length) {
        return {};
    }
    double left = 0;
    double right = 0;
    bool isPast = false;
    for (const Point point : points) {
        isPast = isPast || (point.x == tip.x && point.y == tip.y);
        if (!isPast) {
            continue;
        }
        const Point from{point.x - tip.x, point.y - tip.y};
        const double ahead = (from.x * (tip.x - start.x) + from.y * (tip.y - start.y)) / shaft;
        const double aside = (from.y * (tip.x - start.x) - from.x * (tip.y - start.y)) / shaft;
        if (ahead > straightness * shaft || std::hypot(from.x, from.y) > shaft / 2) {
            return {};
        }
        left = std::min(left, aside);
        right = std::max(right, aside);
    }
    const double least = 0.04 * shaft;
    return left < -least && right > least ? std::optional(Points{start, tip}) : std::nullopt;
}

// Four corners, with sides that are straight, and level or upright.
bool isRectangle(const Points &loop, double across) {
    // It has to begin at a corner: that is the farthest one from where it was begun.
    const auto far =
        std::ranges::max_element(loop, {}, [&](Point point) { return between(point, loop.front()); });
    Points corners;
    addCorners(&loop.front(), &*far, 0.07 * across, corners);
    addCorners(&*far, &loop.back(), 0.07 * across, corners);
    // Where it was begun is in the middle of a side, or the pen waited at a corner.
    for (size_t index = 0; index < corners.size() && corners.size() > 3;) {
        const Point before = corners[(index + corners.size() - 1) % corners.size()];
        const Point after = corners[(index + 1) % corners.size()];
        if (between(before, corners[index]) < 0.08 * across ||
            distance(corners[index], before, after) < 0.05 * across) {
            corners.erase(corners.begin() + static_cast<ptrdiff_t>(index));
        } else {
            ++index;
        }
    }
    if (corners.size() != 4) {
        return false;
    }
    const auto next = [&](size_t index) { return corners[(index + 1) % corners.size()]; };
    for (size_t index = 0; index < corners.size(); ++index) {
        const Point side{next(index).x - corners[index].x, next(index).y - corners[index].y};
        const double tilt = std::atan2(
            std::min(std::abs(side.x), std::abs(side.y)), std::max(std::abs(side.x), std::abs(side.y))
        );
        if (tilt > 15 * degree) {
            return false;
        }
    }
    // Or it is a curve.
    return std::ranges::all_of(loop, [&](Point point) {
        double nearest = across;
        for (size_t index = 0; index < corners.size(); ++index) {
            nearest = std::min(nearest, distance(point, corners[index], next(index)));
        }
        return nearest < straightness * across;
    });
}

bool isOval(const Points &loop, const Rect &box) {
    double error = 0;
    for (const Point point : loop) {
        const double x = (point.x - box.origin.x) / box.size.width * 2 - 1;
        const double y = (point.y - box.origin.y) / box.size.height * 2 - 1;
        error += std::abs(x * x + y * y - 1);
    }
    return error / static_cast<double>(loop.size()) < 0.2;
}

} // namespace

std::optional<Annotation> recognize(const Annotation &stroke) {
    const double length = lengthOf(stroke.points);
    if (stroke.points.size() < 3 || length <= 0) {
        return {};
    }
    const auto as = [&](Kind kind, Points points) {
        Annotation shape = stroke;
        shape.kind = kind;
        shape.points = std::move(points);
        return shape;
    };
    const Points points = resampled(stroke.points, length);
    const Point first = points.front();
    const Point last = points.back();
    if (between(first, last) > closedGap * length) {
        if (farthest(&points.front(), &points.back()) < straightness * between(first, last)) {
            return as(Kind::Line, leveled(first, last));
        }
        const auto arrow = arrowOf(points, length);
        return arrow ? std::optional(as(Kind::Arrow, *arrow)) : std::nullopt;
    }

    // Who closes something passes over its start, or begins out of it: it is from where both ends meet.
    size_t begin = 0;
    size_t end = points.size() - 1;
    for (size_t from = 0; from < points.size() / 4; ++from) {
        for (size_t to = points.size() * 3 / 4; to < points.size(); ++to) {
            if (between(points[from], points[to]) < between(points[begin], points[end])) {
                begin = from;
                end = to;
            }
        }
    }
    Points loop(
        points.begin() + static_cast<ptrdiff_t>(begin), points.begin() + static_cast<ptrdiff_t>(end) + 1
    );
    loop.push_back(loop.front());
    const Rect box = boxAround(loop);
    if (std::min(box.size.width, box.size.height) < 0.1 * std::max(box.size.width, box.size.height)) {
        return {};
    }
    // A square is almost round too.
    if (isRectangle(loop, std::hypot(box.size.width, box.size.height))) {
        return as(Kind::Rectangle, cornersOf(evened(box, 1.14)));
    }
    if (isOval(loop, box)) {
        return as(Kind::Oval, cornersOf(evened(box, 1.25)));
    }
    return {};
}

} // namespace dewmorph
