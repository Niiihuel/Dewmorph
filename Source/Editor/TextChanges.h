//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/TextInput/TextInput.h"
#include <string>

namespace dewmorph {

enum class LetterCase { Upper, Lower, Capitalized };

std::string withCase(const std::string &text, LetterCase letters);

// The word that is around a place, or nothing there.
morphglass::TextRange wordAt(const std::string &text, size_t offset);

// Without its end. The first one is 1, and one after the last is the last.
morphglass::TextRange lineOf(const std::string &text, size_t line);

// The curved quote for a straight one, after what is before it.
std::string curvedQuote(char quote, const std::string &before);

} // namespace dewmorph
