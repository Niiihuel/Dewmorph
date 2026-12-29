//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include "Services/Kept.h"
#include <filesystem>
#include <vector>

namespace dewmorph {

// Written by hand, with a line that is thinner where the hand was faster.
struct Signature {
    struct Dot {
        lightmorph::Point point;
        // Of the line there.
        double width = 0;

        bool operator==(const Dot &) const = default;
    };

    std::vector<std::vector<Dot>> strokes{};

    bool operator==(const Signature &) const = default;
};

// Follows the hand. A stroke begins with a new one.
class Pen {
    public:
    // In points, and seconds.
    Signature::Dot move(lightmorph::Point point, double time);

    private:
    lightmorph::Point last_{};
    double time_ = -1;
    double speed_ = 0;
};

lightmorph::Rect boxOf(const Signature &signature);

// What the line covers, to be filled.
lightmorph::Path outlineOf(const Signature &signature);

std::vector<Signature> keptSignatures(const std::filesystem::path &folder = keptFolder());

// Only who signs can read them.
void keep(const std::vector<Signature> &signatures, const std::filesystem::path &folder = keptFolder());

} // namespace dewmorph
