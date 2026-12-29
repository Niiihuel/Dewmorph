//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Screenshots/Annotations.h"
#include "Services/Kept.h"

namespace dewmorph {

// What the bar of the editor has chosen, from one screenshot to the next.
struct MarkupTools {
    // What a drag draws: by hand, or one shape.
    Annotation::Kind kind = Annotation::Kind::Pen;
    morphglass::Color color{morphglass::Color::systemRed().components()};
    // Of the highlighter, which has its own.
    morphglass::Color highlight{morphglass::Color::systemYellow().components()};
    // Of what is inside of a shape.
    std::optional<morphglass::Color> fill{};
    // How thick lines are, from 0.
    size_t weight = 1;
    morphglass::Font font = morphglass::Font::systemFont(24, morphglass::FontWeight::Medium);
    bool isUnderlined = false;
    bool isStruck = false;

    bool operator==(const MarkupTools &) const = default;

    static constexpr size_t weights = 4;
};

// The same letters, bold or slanted.
morphglass::Font styled(const morphglass::Font &font, bool isBold, bool isItalic);

bool isBold(const morphglass::Font &font);

MarkupTools keptMarkupTools(const std::filesystem::path &folder = keptFolder());

void keep(const MarkupTools &tools, const std::filesystem::path &folder = keptFolder());

} // namespace dewmorph
