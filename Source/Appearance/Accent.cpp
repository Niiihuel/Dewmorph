//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Appearance/Accent.h"
#include "Language/Language.h"
#include <algorithm>

namespace dewmorph {
namespace {

size_t chosen = 0;

// As those of a Mac.
morphglass::Color shade(uint32_t light, uint32_t dark) {
    const auto made = [](uint32_t code) {
        const auto part = [code](int shift) { return static_cast<float>(code >> shift & 0xFF) / 255; };
        return morphglass::Color(part(16), part(8), part(0));
    };
    return morphglass::Color::dynamic([light = made(light), dark = made(dark)](const auto &traits) {
        return traits.userInterfaceStyle == morphglass::UserInterfaceStyle::Dark ? dark : light;
    });
}

} // namespace

const std::vector<Accent> &allAccents() {
    using morphglass::Color;
    static const std::vector<Accent> all{
        {"blue", tr("Blue"), shade(0x007AFF, 0x007AFF)},
        {"purple", tr("Purple"), shade(0x953D96, 0xA550A7)},
        {"pink", tr("Pink"), shade(0xF74F9E, 0xF74F9E)},
        {"red", tr("Red"), shade(0xE0383E, 0xFF5257)},
        {"orange", tr("Orange"), shade(0xF7821B, 0xF7821B)},
        {"yellow", tr("Yellow"), shade(0xFFC726, 0xFFC600)},
        {"green", tr("Green"), shade(0x62BA46, 0x62BA46)},
        {"teal", tr("Teal"), Color::systemTeal()},
        {"slate", tr("Graphite"), shade(0x989898, 0x8C8C8C)}
    };
    return all;
}

void setAccent(const std::string &name) {
    const auto &all = allAccents();
    const auto found = std::ranges::find(all, name, &Accent::name);
    chosen = found == all.end() ? 0 : static_cast<size_t>(found - all.begin());
}

const Accent &accent() {
    return allAccents()[chosen];
}

} // namespace dewmorph
