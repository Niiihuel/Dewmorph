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

} // namespace

const std::vector<Accent> &allAccents() {
    using morphglass::Color;
    static const std::vector<Accent> all{
        {"blue", tr("Blue"), Color::systemBlue()},
        {"purple", tr("Purple"), Color::systemPurple()},
        {"pink", tr("Pink"), Color::systemPink()},
        {"red", tr("Red"), Color::systemRed()},
        {"orange", tr("Orange"), Color::systemOrange()},
        {"yellow", tr("Yellow"), Color::systemYellow()},
        {"green", tr("Green"), Color::systemGreen()},
        {"teal", tr("Teal"), Color::systemTeal()},
        {"slate", tr("Graphite"), Color::systemGray()}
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
