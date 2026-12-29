//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include "Morphglass/Colors/Color.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/Font/Font.h"
#include "Screenshots/Signature.h"
#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace morphglass {
class GraphicsContext;
}

namespace dewmorph {

// Something drawn on a picture, in the points of the picture.
struct Annotation {
    enum class Kind : uint8_t { Pen, Highlight, Arrow, Line, Rectangle, Oval, Loupe, Text, Signature, Crop };

    Kind kind = Kind::Pen;
    // Where a line by hand goes, the top left corner of a text, or two ends: of a line, or of a box.
    std::vector<lightmorph::Point> points{};
    morphglass::Color color = morphglass::Color::black();
    // Of a rectangle or an oval.
    std::optional<morphglass::Color> fill{};
    // Of the line.
    double size = 0;
    std::string text{};
    // Of a text, which has one.
    std::optional<morphglass::Font> font{};
    bool isUnderlined = false;
    bool isStruck = false;
    std::shared_ptr<const Signature> signature{};
    // Of a loupe: how many times larger what is under it is.
    double zoom = 1;
    // Of a text or a signature: how many quarters of a turn to the left it has.
    int turns = 0;

    bool operator==(const Annotation &) const = default;
};

// How a picture goes to something else.
enum class Sharing : uint8_t { Copy, Open, Mail };

// A picture with what was done to it: first it turns, with what is drawn, and is cropped at the end.
struct Markup {
    // In the points of the picture as it is turned, as the crop.
    std::vector<Annotation> marks{};
    std::optional<lightmorph::Rect> crop{};
    // Quarters, to the left.
    int turns = 0;

    bool operator==(const Markup &) const = default;
};

std::shared_ptr<const morphglass::Image>
turned(const std::shared_ptr<const morphglass::Image> &picture, int turns);

// One more quarter to the left, for a picture that is this large before it.
Markup turnedLeft(Markup markup, lightmorph::Size picture);

lightmorph::Rect boxOf(const Annotation &mark);

// To the nearest point of what goes from one to the other.
double distance(lightmorph::Point point, lightmorph::Point start, lightmorph::Point end);

// Whether it is drawn there, or this near. What is inside of a shape with nothing in it is not.
bool isOn(const Annotation &mark, lightmorph::Point point, double reach);

// Which sides of the box each of its handles takes: -1 for the first one of the axis, and 1 for the last one.
inline constexpr std::array<lightmorph::Point, 8> handleSides{
    {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}}
};

// The two ends of a line or an arrow, or those of the box. A text has none, and a loupe one for its size and
// another one, which goes around it, for its zoom.
std::vector<lightmorph::Point> handlesOf(const Annotation &mark);

Annotation moved(Annotation mark, lightmorph::Point by);

// With one of its handles moved.
Annotation stretched(Annotation mark, size_t handle, lightmorph::Point by);

// A loupe shows this picture. It can be null without them.
void draw(
    std::span<const Annotation> marks,
    const std::shared_ptr<const morphglass::Image> &picture,
    morphglass::GraphicsContext &context
);

// With the pixels that the picture has. Null when there is no memory for it.
std::shared_ptr<const morphglass::Image>
flatten(const std::shared_ptr<const morphglass::Image> &picture, const Markup &markup);

} // namespace dewmorph
