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

namespace {
// None in English.
const Translations *translations = nullptr;
} // namespace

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
    translations = code == "es" ? &spanishTranslations() : nullptr;
    // The views of the kit have words of their own.
    Localization::setLanguage(code);
}

const char *tr(const char *english) {
    if (!translations) {
        return english;
    }
    const auto found = translations->find(english);
    return found == translations->end() ? english : found->second;
}

std::string tr(const std::string &english) {
    return tr(english.c_str());
}

std::string tr(const char *english, std::initializer_list<std::string_view> values) {
    std::string text;
    for (const char *at = tr(english); *at; ++at) {
        const auto place = static_cast<size_t>(at[0] == '%' ? at[1] - '1' : -1);
        if (place < values.size()) {
            text += values.begin()[place];
            ++at;
        } else {
            text += *at;
        }
    }
    return text;
}

} // namespace dewmorph
