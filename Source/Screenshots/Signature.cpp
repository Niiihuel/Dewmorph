//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// How wide the line is for the speed of the hand comes from Signature Pad.
// Copyright (c) 2018 Szymon Nowak, MIT: see Licenses/SignaturePad.txt.

#include "Screenshots/Signature.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <glib.h>
#include <numbers>
#include <sstream>

namespace dewmorph {
namespace {
using lightmorph::Path;
using lightmorph::Point;
using lightmorph::Rect;
using lightmorph::path::Vec2;
using Dot = Signature::Dot;

constexpr double thinnest = 1;
constexpr double thickest = 3.4;
// Of the last speed, in the one that is taken.
constexpr double speedWeight = 0.7;
// Between two dots of the curve.
constexpr double step = 2;
constexpr const char *fileName = "signatures";

Dot between(const Dot &a, const Dot &b, double part) {
    return {
        {a.point.x + (b.point.x - a.point.x) * part, a.point.y + (b.point.y - a.point.y) * part},
        a.width + (b.width - a.width) * part
    };
}

// It turns at the dots, and goes through the middle of each two.
std::vector<Dot> smoothed(const std::vector<Dot> &dots) {
    std::vector<Dot> result{dots.front()};
    for (size_t index = 1; index < dots.size(); ++index) {
        const Dot start = result.back();
        const Dot &turn = dots[index];
        const Dot end = index + 1 < dots.size() ? between(turn, dots[index + 1], 0.5) : turn;
        const double length = std::hypot(end.point.x - start.point.x, end.point.y - start.point.y);
        const int steps = std::max(1, static_cast<int>(std::ceil(length / step)));
        for (int each = 1; each <= steps; ++each) {
            const double part = static_cast<double>(each) / steps;
            result.push_back(between(between(start, turn, part), between(turn, end, part), part));
        }
    }
    return result;
}

// In the direction of the sides of the line, or what both cover would be empty.
void addDisc(Path &path, const Dot &dot) {
    constexpr int sides = 12;
    for (int side = 0; side < sides; ++side) {
        const double angle = 2 * std::numbers::pi * side / sides;
        const Vec2 at(
            dot.point.x + dot.width / 2 * std::cos(angle), dot.point.y + dot.width / 2 * std::sin(angle)
        );
        side == 0 ? path.moveToPoint(at) : path.addLineToPoint(at);
    }
    path.closeSubpath();
}

} // namespace

Dot Pen::move(Point point, double time) {
    if (time_ >= 0) {
        const double passed = std::max(time - time_, 0.001) * 1000;
        speed_ = speedWeight * std::hypot(point.x - last_.x, point.y - last_.y) / passed +
                 (1 - speedWeight) * speed_;
    }
    const double width = time_ < 0 ? (thinnest + thickest) / 2 : std::max(thickest / (speed_ + 1), thinnest);
    last_ = point;
    time_ = time;
    return {point, width};
}

Rect boxOf(const Signature &signature) {
    double left = INFINITY;
    double top = INFINITY;
    double right = -INFINITY;
    double bottom = -INFINITY;
    for (const auto &stroke : signature.strokes) {
        for (const auto &[point, width] : stroke) {
            left = std::min(left, point.x - width / 2);
            top = std::min(top, point.y - width / 2);
            right = std::max(right, point.x + width / 2);
            bottom = std::max(bottom, point.y + width / 2);
        }
    }
    return left > right ? Rect{} : Rect{left, top, right - left, bottom - top};
}

Path outlineOf(const Signature &signature) {
    Path path;
    for (const auto &stroke : signature.strokes) {
        if (stroke.empty()) {
            continue;
        }
        const auto dots = smoothed(stroke);
        // One side forward, and the other one back.
        std::vector<Vec2> sides;
        std::vector<Vec2> back;
        double before = 0;
        for (size_t index = 0; index < dots.size(); ++index) {
            const Point from = dots[index - std::min<size_t>(index, 1)].point;
            const Point to = dots[std::min(index + 1, dots.size() - 1)].point;
            const double angle = std::atan2(to.y - from.y, to.x - from.x);
            const auto &[point, width] = dots[index];
            const double x = std::sin(angle) * width / 2;
            const double y = -std::cos(angle) * width / 2;
            sides.emplace_back(point.x + x, point.y + y);
            back.emplace_back(point.x - x, point.y - y);
            // Its ends are round, and so is where it turns at once.
            if (index == 0 || index + 1 == dots.size() || std::cos(angle - before) < 0.7) {
                addDisc(path, dots[index]);
            }
            before = angle;
        }
        sides.insert(sides.end(), back.rbegin(), back.rend());
        path.moveToPoint(sides.front());
        for (size_t index = 1; index < sides.size(); ++index) {
            path.addLineToPoint(sides[index]);
        }
        path.closeSubpath();
    }
    return path;
}

// Each stroke is a line of the file, with three numbers for a dot, and an empty line ends a signature.
std::vector<Signature> keptSignatures(const std::filesystem::path &folder) {
    std::ifstream file(folder / fileName);
    std::vector<Signature> signatures;
    Signature signature;
    for (std::string line; std::getline(file, line);) {
        std::istringstream numbers(line);
        numbers.imbue(std::locale::classic());
        std::vector<Dot> stroke;
        for (Dot dot; numbers >> dot.point.x >> dot.point.y >> dot.width;) {
            stroke.push_back(dot);
        }
        if (!stroke.empty()) {
            signature.strokes.push_back(std::move(stroke));
        } else if (!signature.strokes.empty()) {
            signatures.push_back(std::exchange(signature, {}));
        }
    }
    return signatures;
}

void keep(const std::vector<Signature> &signatures, const std::filesystem::path &folder) {
    std::ostringstream text;
    text.imbue(std::locale::classic());
    for (const auto &signature : signatures) {
        for (const auto &stroke : signature.strokes) {
            for (const auto &[point, width] : stroke) {
                text << point.x << ' ' << point.y << ' ' << width << ' ';
            }
            text << '\n';
        }
        text << '\n';
    }
    const std::string content = text.str();
    std::error_code ignored;
    std::filesystem::create_directories(folder, ignored);
    g_autoptr(GError) error = nullptr;
    // It writes another one and puts it in its place.
    if (!g_file_set_contents_full(
            (folder / fileName).c_str(),
            content.data(),
            static_cast<gssize>(content.size()),
            G_FILE_SET_CONTENTS_CONSISTENT,
            0600,
            &error
        )) {
        std::fprintf(stderr, "Dewmorph: the signatures are not kept: %s\n", error->message);
    }
}

} // namespace dewmorph
