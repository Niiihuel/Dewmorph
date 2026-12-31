//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Editor/EditorWindow.h"
#include "Language/Language.h"
#include "Windows/WindowFrame.h"
#include <filesystem>

int main(int count, char **arguments) {
    dewmorph::speak(dewmorph::userLanguage());
    // Each file has its own window.
    for (int index = 2; index < count; ++index) {
        dewmorph::openOwnWindow(arguments[index]);
    }
    const std::string file = count > 1 ? arguments[1] : "";
    return dewmorph::showEditor(file.empty() ? file : std::filesystem::absolute(file).string());
}
