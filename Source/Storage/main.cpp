//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Storage/StorageWindow.h"
#include <clocale>

int main() {
    // For the names of the files. What the window says stays in English.
    std::setlocale(LC_CTYPE, "");
    return dewmorph::showStorage();
}
