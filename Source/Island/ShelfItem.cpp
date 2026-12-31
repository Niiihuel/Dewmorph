//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Island/ShelfItem.h"
#include <gio/gio.h>
#include <string_view>

namespace dewmorph {

ShelfItem ShelfItem::ofFile(const std::filesystem::path &file) {
    g_autoptr(GFile) place = g_file_new_for_path(file.c_str());
    g_autofree char *uri = g_file_get_uri(place);
    ShelfItem item{.uri = uri, .name = file.filename().string()};
    std::error_code error;
    if (std::filesystem::is_directory(file, error)) {
        item.symbol = "folder.fill";
        return item;
    }
    g_autofree char *type = g_content_type_guess(file.c_str(), nullptr, 0, nullptr);
    const std::string_view kind = type;
    item.symbol = kind.starts_with("image/")   ? "photo.fill"
                  : kind.starts_with("video/") ? "video.fill"
                  : kind.starts_with("audio/") ? "music.note"
                  : kind.starts_with("text/")  ? "text.alignleft"
                                               : "doc.fill";
    return item;
}

ShelfItem ShelfItem::ofText(const std::string &text) {
    const size_t first = text.find_first_not_of(" \t\r\n");
    const std::string line =
        first == text.npos ? "" : text.substr(first, text.find_first_of("\r\n", first) - first);
    const bool isLink = (line.starts_with("https://") || line.starts_with("http://")) &&
                        line.find(' ') == line.npos &&
                        text.find_first_not_of("\r\n", first + line.size()) == text.npos;
    if (isLink) {
        return {.uri = line, .name = line.substr(line.find("//") + 2), .symbol = "link"};
    }
    return {.uri = "", .text = text, .name = line, .symbol = "text.alignleft"};
}

std::filesystem::path ShelfItem::file() const {
    g_autofree char *path =
        uri.starts_with("file:") ? g_filename_from_uri(uri.c_str(), nullptr, nullptr) : nullptr;
    return path ? path : "";
}

bool ShelfItem::isPicture() const {
    return std::string_view(symbol) == "photo.fill";
}

} // namespace dewmorph
