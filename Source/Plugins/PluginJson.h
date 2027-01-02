//
//  Created by niihuel on 2027/01/02.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Plugins/PluginTypes.h"
#include "Services/Json.h"
#include <filesystem>
#include <optional>

namespace dewmorph {

// What is read of a plugin in more than one place.
std::optional<double> floating(const Json &value);

std::optional<bool> boolean(const Json &value);

// A tone by its name, or "#RRGGBB".
PluginColor parseColor(const Json &value, PluginTone fallback);

// Whether it is there and in the folder, whatever links or dots its path has.
bool isInsideDirectory(const std::filesystem::path &candidate, const std::filesystem::path &directory);

template <typename Visit> void forEachMember(const Json &array, const Visit &visit) {
    if (!array || !wp_spa_json_is_array(array.get())) {
        return;
    }
    g_autoptr(WpIterator) iterator = wp_spa_json_new_iterator(array.get());
    g_auto(GValue) value = G_VALUE_INIT;
    for (; wp_iterator_next(iterator, &value); g_value_unset(&value)) {
        if (auto *each = static_cast<WpSpaJson *>(g_value_get_boxed(&value))) {
            visit(Json(wp_spa_json_ref(each)));
        }
    }
}

template <typename Visit> void forEachObject(const Json &array, const Visit &visit) {
    forEachMember(array, [&](Json each) {
        if (wp_spa_json_is_object(each.get())) {
            visit(each);
        }
    });
}

} // namespace dewmorph
