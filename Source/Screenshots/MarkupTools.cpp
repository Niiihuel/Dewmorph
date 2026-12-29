//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/MarkupTools.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using morphglass::Color;
using morphglass::Font;
using morphglass::FontWeight;
using Kind = Annotation::Kind;

// As they are kept. The first two are one more than what they say, since 0 is what was never kept.
constexpr const char *kindName = "MarkupTool";
constexpr const char *weightName = "MarkupWeight";
constexpr const char *colorName = "MarkupColor";
constexpr const char *highlightName = "MarkupHighlight";
constexpr const char *fillName = "MarkupFill";
constexpr const char *fontName = "MarkupFont";
constexpr const char *fontSizeName = "MarkupFontSize";
constexpr const char *boldName = "MarkupBold";
constexpr const char *italicName = "MarkupItalic";
constexpr const char *underlineName = "MarkupUnderline";
constexpr const char *strikeName = "MarkupStrikethrough";

// A byte for each component, the alpha first. 0 is no color.
int64_t packed(const Color &color) {
    const auto parts = color.components();
    int64_t result = 0;
    for (const float part : {parts.alpha, parts.red, parts.green, parts.blue}) {
        result = result << 8 | std::lround(std::clamp(part, 0.F, 1.F) * 255);
    }
    return result;
}

std::optional<Color> unpacked(int64_t kept) {
    const auto part = [kept](int shift) { return static_cast<float>(kept >> shift & 0xff) / 255; };
    return kept ? std::optional(Color(part(16), part(8), part(0), part(24))) : std::nullopt;
}

} // namespace

Font styled(const Font &font, bool isBold, bool isItalic) {
    const auto system = Font::systemFont(font.pointSize());
    const auto upright = font.familyName() == system.familyName()
                             ? system
                             : Font::ofFamily(font.familyName(), font.pointSize()).value_or(system);
    const auto result = upright.withWeight(isBold ? FontWeight::Bold : FontWeight::Medium);
    return isItalic ? result.withItalic() : result;
}

bool isBold(const Font &font) {
    return font.weight() >= FontWeight::Semibold;
}

MarkupTools keptMarkupTools(const std::filesystem::path &folder) {
    const auto number = [&](const char *name) { return kept(name, folder); };
    MarkupTools tools;
    if (const auto kind = number(kindName) - 1; kind >= 0 && kind <= static_cast<int64_t>(Kind::Loupe)) {
        tools.kind = static_cast<Kind>(kind);
    }
    if (const auto weight = number(weightName) - 1; weight >= 0) {
        tools.weight = std::min(static_cast<size_t>(weight), MarkupTools::weights - 1);
    }
    tools.color = unpacked(number(colorName)).value_or(tools.color);
    tools.highlight = unpacked(number(highlightName)).value_or(tools.highlight);
    tools.fill = unpacked(number(fillName));
    if (const auto size = number(fontSizeName); size > 0) {
        const auto letters = Font::systemFont(static_cast<double>(std::min<int64_t>(size, 1000)));
        const std::string family = keptText(fontName, folder);
        // One that is not there any more is the system's.
        tools.font = styled(
            family.empty() ? letters : Font::ofFamily(family, letters.pointSize()).value_or(letters),
            number(boldName) != 0,
            number(italicName) != 0
        );
    }
    tools.isUnderlined = number(underlineName) != 0;
    tools.isStruck = number(strikeName) != 0;
    return tools;
}

void keep(const MarkupTools &tools, const std::filesystem::path &folder) {
    const std::string family = tools.font.familyName();
    keep(
        {{kindName, static_cast<int64_t>(tools.kind) + 1},
         {weightName, static_cast<int64_t>(tools.weight) + 1},
         {colorName, packed(tools.color)},
         {highlightName, packed(tools.highlight)},
         {fillName, tools.fill ? packed(*tools.fill) : 0},
         {fontSizeName, std::lround(tools.font.pointSize())},
         {boldName, isBold(tools.font)},
         {italicName, tools.font.isItalic()},
         {underlineName, tools.isUnderlined},
         {strikeName, tools.isStruck}},
        folder,
        {{fontName, family == Font::systemFont(24).familyName() ? "" : family}}
    );
}

} // namespace dewmorph
