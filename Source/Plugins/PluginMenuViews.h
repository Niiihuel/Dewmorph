//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Plugins/PluginTypes.h"
#include <map>
#include <memory>
#include <string>

namespace dewmorph {

// Keeps reusable native row views alive while a plugin popover is open so live updates
// animate smoothly (e.g. SegmentedControl lens motion) instead of recreating widgets.
class PluginMenuCache final {
    public:
    void clear() {
        views_.clear();
    }

    template <typename T, typename... Given>
    std::shared_ptr<T> getOrCreate(const std::string &id, const Given &...given) {
        auto &slot = views_[id];
        auto typed = std::dynamic_pointer_cast<T>(slot);
        if (!typed) {
            if constexpr (sizeof...(given) > 0) {
                typed = T::createRow(given...);
            } else {
                typed = T::create();
            }
            slot = typed;
        }
        return typed;
    }

    private:
    std::map<std::string, std::shared_ptr<morphglass::View>> views_;
};

} // namespace dewmorph
