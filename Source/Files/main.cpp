//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FileRequest.h"
#include "Files/FilesWindow.h"
#include "Language/Language.h"
#include <clocale>
#include <string_view>

int main(int count, char **arguments) {
    dewmorph::speak(dewmorph::userLanguage());
    // The names are sorted as in the language of the user.
    std::setlocale(LC_COLLATE, "");
    std::setlocale(LC_CTYPE, "");
    const std::string_view word = count == 2 ? arguments[1] : "";
    if (word == "--portal") {
        return dewmorph::serveFileChooser();
    }
    if (word == "--choose") {
        return dewmorph::answerFileChooser();
    }
    if (count == 3 && std::string_view(arguments[1]) == dewmorph::infoWord) {
        return dewmorph::showFileInfo(arguments[2]);
    }
    return dewmorph::showFiles(count > 1 ? arguments[1] : nullptr);
}
