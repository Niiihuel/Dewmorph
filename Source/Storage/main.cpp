//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Language/Language.h"
#include "Storage/StorageWindow.h"
#include <clocale>

int main() {
    dewmorph::speak(dewmorph::userLanguage());
    // For the names of the files.
    std::setlocale(LC_CTYPE, "");
    return dewmorph::showStorage();
}
