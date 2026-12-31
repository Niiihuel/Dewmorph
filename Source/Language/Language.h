//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace dewmorph {

struct Language {
    // "es", without a region.
    std::string code;
    // As those who speak it call it, and in English.
    std::string name;
    std::string english;
};

// Those that the shell speaks.
const std::vector<Language> &languages();

// The one that was chosen for the shell, or that of the system if the shell speaks it, or English.
std::string userLanguage();

// What this program says from now on is in that language. Before it makes its views.
void speak(const std::string &code);

// A text of the shell in its language, or as it is without one, with the values in the places of "%1" and
// "%2".
std::string tr(std::string_view english, std::initializer_list<std::string_view> values = {});

using Words = std::unordered_map<std::string_view, std::string_view>;

const Words &spanishWords();

} // namespace dewmorph
