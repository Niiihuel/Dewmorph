//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Welcome/Greetings.h"
#include <algorithm>
#include <charconv>
#include <string_view>

namespace dewmorph {
namespace {
using lightmorph::Path;
using morphglass::WelcomeGreeting;

struct Point {
    double x = 0;
    double y = 0;
    // The pen turns there, instead of going around it.
    bool isCorner = false;
};

// A character in a square of 100, or a joined word whose small letters are that tall. Each stroke is the
// points that the pen goes through, with a "!" after a corner, and a "/" is between two of them.
struct Drawing {
    std::string_view strokes;
    // Where it begins, in the same units.
    double start = 0;
};

void addStroke(const std::vector<Point> &points, Path &path) {
    path.moveToPoint({points.front().x, points.front().y});
    for (size_t index = 1; index < points.size(); ++index) {
        const Point &from = points[index - 1];
        const Point &to = points[index];
        const Point &before = index > 1 && !from.isCorner ? points[index - 2] : from;
        const Point &after = index + 1 < points.size() && !to.isCorner ? points[index + 1] : to;
        path.addCurveToPoint(
            {to.x, to.y},
            {from.x + (to.x - before.x) / 6, from.y + (to.y - before.y) / 6},
            {to.x - (after.x - from.x) / 6, to.y - (after.y - from.y) / 6}
        );
    }
}

// With the line at `base`, and in the units of the handwriting, where a small letter is 1 tall.
Path drawn(std::initializer_list<Drawing> drawings, double base, double wide, double high) {
    Path path;
    for (const auto &[strokes, start] : drawings) {
        std::vector<Point> points;
        const char *at = strokes.data();
        const char *const end = at + strokes.size();
        while (at < end) {
            if (*at == '/') {
                addStroke(points, path);
                points.clear();
                ++at;
            } else if (*at == ' ') {
                ++at;
            } else {
                Point point;
                at = std::from_chars(at, end, point.x).ptr + 1;
                at = std::from_chars(at, end, point.y).ptr;
                point.isCorner = at < end && *at == '!';
                at += point.isCorner;
                points.push_back({(start + point.x) * wide, (point.y - base) * high, point.isCorner});
            }
        }
        addStroke(points, path);
    }
    return path;
}

// Of a square of 100, in small letters.
constexpr double square = 0.027;

Path chinese() {
    return drawn(
        {{"30,6 24,24 8,50/22,36 22,95/52,6 48,20 37,38/45,26 70,26 92,25! 84,40/66,40 67,70 65,90! "
          "55,83/51,52 47,64 38,77/80,51 87,62 95,75"},
         {"27,6 20,30 11,54! 26,68 42,90/38,34 31,64 6,92/3,37 24,35 46,34/54,16 72,16 90,15! 83,27 "
          "72,38! 75,60 73,89! 61,83/49,55 74,54 98,52",
          112}},
        92,
        square,
        square
    );
}

Path japanese() {
    return drawn(
        {{"25,22 50,27 74,20! 64,32/23,64 32,82 56,88 80,83"},
         {"52,8 30,52 12,92! 26,64 40,52 49,62 53,84 66,90 80,78 91,58", 100},
         {"20,14 13,50 18,88! 27,68/46,30 62,32 82,28/46,66 51,81 66,86 88,81", 208},
         {"14,31 50,29 82,23/46,8 38,38 26,64! 48,49 70,49 80,64 68,85 38,94", 312},
         {"18,14 11,50 16,90! 25,70/42,34 66,36 90,30/68,12 70,50 71,76 58,91 44,83 54,73 72,76 92,91", 412}},
        90,
        square * 0.9,
        square * 0.9
    );
}

Path korean() {
    return drawn(
        {{"28,8 15,13 9,28 15,43 28,48 41,43 47,28 41,13 28,8!/69,3 69,60/69,30 91,30/27,68 27,91! 88,91"},
         {"13,10 13,47! 48,44/50,18 75,18/50,34 75,34/75,3 75,57/52,62 37,67 31,79 37,91 52,96 67,91 "
          "73,79 67,67 52,62!",
          108}},
        92,
        square,
        square
    );
}

Path russian() {
    return drawn(
        {{"-18,72 -4,38 8,0! 0,100! 14,42 38,2 54,16 52,76 66,99 88,68 104,0! 86,190! 102,50 130,2 148,18 "
          "144,76 158,99 180,70 200,0! 190,72 204,99 228,78 246,0! 236,76 250,99 272,68 306,-40 306,-92 "
          "286,-84 270,30 288,98 322,80 318,44 292,42! 326,60 356,42 380,18 368,0 350,14 346,66 366,99 "
          "392,68 412,0! 402,100! 416,42 436,2 450,16 444,100! 458,42 478,2 492,16 488,76 502,99 524,70"}},
        100,
        0.018,
        0.0105
    );
}

} // namespace

std::vector<WelcomeGreeting> greetings(const std::string &language) {
    std::vector<WelcomeGreeting> all{
        {"hello", "Get Started"},
        {"hola", "Comenzar"},
        {"bonjour", "Commencer"},
        {"你好", "开始", chinese()},
        {"ciao", "Inizia"},
        {"こんにちは", "はじめる", japanese()},
        {"olá", "Começar"},
        {"привет", "Начать", russian()},
        {"hallo", "Los geht’s"},
        {"안녕", "시작하기", korean()},
        {"hej", "Kom igång"},
        {"merhaba", "Başla"}
    };
    if (language == "es") {
        std::swap(all[0], all[1]);
    }
    return all;
}

} // namespace dewmorph
