//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Viewer/ViewerWindow.h"
#include <clocale>

int main(int count, char **arguments) {
    // The names are sorted as in the language of the user. What the window says stays in English.
    std::setlocale(LC_COLLATE, "");
    std::setlocale(LC_CTYPE, "");
    return dewmorph::showViewer({arguments + 1, arguments + count});
}
