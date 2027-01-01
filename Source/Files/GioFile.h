//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <algorithm>
#include <gio/gio.h>
#include <memory>
#include <string>

// What the files are read and changed with, for the sources that do it.
namespace dewmorph {

// Of `user.xdg.tags`, with commas between them.
inline constexpr const char *tagsAttribute = "xattr::xdg.tags";

// Not by way of GIO, which writes what is not ASCII in another way.
inline constexpr const char *commentAttribute = "user.xdg.comment";

struct Release {
    void operator()(gpointer object) const {
        g_object_unref(object);
    }
};

using File = std::unique_ptr<GFile, Release>;
using Info = std::unique_ptr<GFileInfo, Release>;

struct Error {
    GError *error = nullptr;

    Error() = default;

    Error(const Error &) = delete;

    Error &operator=(const Error &) = delete;

    ~Error() {
        g_clear_error(&error);
    }

    bool is(GIOErrorEnum code) const {
        return g_error_matches(error, G_IO_ERROR, code);
    }

    std::string text() const {
        return error ? error->message : "";
    }
};

inline std::string taken(char *text) {
    std::string own = text ? text : "";
    g_free(text);
    return own;
}

inline File fileOf(const std::string &uri) {
    return File(g_file_new_for_uri(uri.c_str()));
}

inline std::string uriOf(const File &file) {
    return taken(g_file_get_uri(file.get()));
}

inline std::string attribute(const Info &info, const char *name) {
    const char *text = g_file_info_has_attribute(info.get(), name)
                           ? g_file_info_get_attribute_string(info.get(), name)
                           : nullptr;
    return text ? text : "";
}

} // namespace dewmorph
