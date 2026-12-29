//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <memory>
#include <string>
#include <wp/wp.h>

namespace dewmorph {

// WirePlumber's reader, whose format has JSON in it.
struct ReleaseJson {
    void operator()(WpSpaJson *value) const {
        wp_spa_json_unref(value);
    }
};

using Json = std::unique_ptr<WpSpaJson, ReleaseJson>;

inline Json member(const Json &object, const char *key) {
    WpSpaJson *value = nullptr;
    if (object && wp_spa_json_is_object(object.get())) {
        wp_spa_json_object_get(object.get(), key, "J", &value, nullptr);
    }
    return Json(value);
}

// Empty when it is not a text, as null.
inline std::string text(const Json &value) {
    if (!value || !wp_spa_json_is_string(value.get())) {
        return "";
    }
    g_autofree char *result = wp_spa_json_parse_string(value.get());
    return result ? result : "";
}

// As a text of JSON, with its quotes.
inline std::string quoted(const std::string &text) {
    const Json value(wp_spa_json_new_string(text.c_str()));
    g_autofree char *result = wp_spa_json_to_string(value.get());
    return result;
}

} // namespace dewmorph
