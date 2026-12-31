//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Language/Language.h"
#include "Viewer/ViewerWindow.h"
#include <clocale>

int main(int count, char **arguments) {
    dewmorph::speak(dewmorph::userLanguage());
    // The names are sorted as in the language of the user.
    std::setlocale(LC_COLLATE, "");
    std::setlocale(LC_CTYPE, "");
    return dewmorph::showViewer({arguments + 1, arguments + count});
}
