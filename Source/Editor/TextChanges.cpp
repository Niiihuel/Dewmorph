//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Editor/TextChanges.h"
#include <algorithm>
#include <glib.h>
#include <vector>

namespace dewmorph {
namespace {

using morphglass::TextRange;

// In UTF-16, as the ranges are.
size_t unitsOf(gunichar letter) {
    return letter > 0xFFFF ? 2 : 1;
}

bool isOfWord(gunichar letter) {
    return g_unichar_isalnum(letter) || g_unichar_ismark(letter) || letter == '_';
}

template <class Visit> void eachLetter(const std::string &text, Visit visit) {
    for (const char *at = text.c_str(); at < text.c_str() + text.size(); at = g_utf8_next_char(at)) {
        visit(g_utf8_get_char(at));
    }
}

} // namespace

std::string withCase(const std::string &text, LetterCase letters) {
    if (letters != LetterCase::Capitalized) {
        const auto change = letters == LetterCase::Upper ? g_utf8_strup : g_utf8_strdown;
        g_autofree char *made = change(text.c_str(), static_cast<gssize>(text.size()));
        return made;
    }
    std::string made;
    bool isInWord = false;
    eachLetter(text, [&](gunichar letter) {
        char bytes[6];
        const gunichar now = isInWord ? g_unichar_tolower(letter) : g_unichar_totitle(letter);
        made.append(bytes, static_cast<size_t>(g_unichar_to_utf8(now, bytes)));
        // What follows the apostrophe of "don't" is of the same word.
        isInWord = isOfWord(letter) || (isInWord && (letter == '\'' || letter == 0x2019));
    });
    return made;
}

TextRange wordAt(const std::string &text, size_t offset) {
    size_t place = 0;
    size_t start = 0;
    TextRange word{offset, 0};
    bool isOver = false;
    eachLetter(text, [&](gunichar letter) {
        const size_t next = place + unitsOf(letter);
        if (!isOver && isOfWord(letter)) {
            if (next >= offset) {
                word = {start, next - start};
            }
        } else if (!isOver) {
            isOver = place >= offset;
            start = next;
        }
        place = next;
    });
    return word;
}

TextRange lineOf(const std::string &text, size_t line) {
    TextRange found;
    size_t place = 0;
    size_t number = 1;
    eachLetter(text, [&](gunichar letter) {
        place += unitsOf(letter);
        if (letter == '\n' && number < line) {
            ++number;
            found = {place, 0};
        } else if (letter == '\n') {
            number = line + 1;
        } else if (number <= line) {
            found.length = place - found.location;
        }
    });
    return found;
}

std::string curvedQuote(char quote, const std::string &before) {
    const gunichar last =
        before.empty() ? ' ' : g_utf8_get_char(g_utf8_prev_char(before.c_str() + before.size()));
    const bool opens = g_unichar_isspace(last) || g_unichar_type(last) == G_UNICODE_OPEN_PUNCTUATION ||
                       g_unichar_type(last) == G_UNICODE_DASH_PUNCTUATION ||
                       g_unichar_type(last) == G_UNICODE_INITIAL_PUNCTUATION;
    return quote == '"' ? (opens ? "“" : "”") : (opens ? "‘" : "’");
}

} // namespace dewmorph
