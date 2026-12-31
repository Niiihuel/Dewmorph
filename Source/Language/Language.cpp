//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Language/Language.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Settings/ShellSettings.h"
#include <algorithm>
#include <glib.h>

namespace dewmorph {

using morphglass::Localization;

const std::vector<Language> &languages() {
    static const std::vector<Language> all{{"en", "English", "English"}, {"es", "Español", "Spanish"}};
    return all;
}

std::string userLanguage() {
    const auto speaks = [](const std::string &code) {
        return std::ranges::find(languages(), code, &Language::code) != languages().end();
    };
    if (const std::string chosen = keptShellSettings().language; speaks(chosen)) {
        return chosen;
    }
    for (const char *const *each = g_get_language_names(); *each; ++each) {
        // "es_AR.UTF-8", and "C" at the end.
        const std::string code = std::string(*each).substr(0, 2);
        if (speaks(code)) {
            return code;
        }
    }
    return "en";
}

void speak(const std::string &code) {
    Localization::setLanguage(code);
    if (code != "es") {
        Localization::setTranslator({});
        return;
    }
    Localization::setTranslator([](std::string_view english) -> std::optional<std::string> {
        const auto found = spanishWords().find(english);
        return found == spanishWords().end() ? std::nullopt
                                             : std::optional<std::string>(std::string(found->second));
    });
}

std::string tr(std::string_view english, std::initializer_list<std::string_view> values) {
    return english.empty() ? std::string() : Localization::text(english, values);
}

} // namespace dewmorph
