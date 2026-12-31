//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <filesystem>
#include <memory>
#include <string>

namespace dewmorph {

// What was dropped on the island, until it is dragged somewhere else.
struct ShelfItem {
    // "file:///..." or "https://...". Empty when it is a text.
    std::string uri;
    std::string text{};
    // As it is shown.
    std::string name{};
    const char *symbol = "doc.fill";
    // Of a file that is one.
    std::shared_ptr<const morphglass::Image> picture{};

    static ShelfItem ofFile(const std::filesystem::path &file);

    // It may be a link.
    static ShelfItem ofText(const std::string &text);

    // Empty when it is not a file.
    std::filesystem::path file() const;

    bool isPicture() const;

    bool isSame(const ShelfItem &other) const {
        return uri == other.uri && text == other.text;
    }
};

} // namespace dewmorph
