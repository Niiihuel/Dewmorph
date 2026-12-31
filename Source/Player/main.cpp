//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Language/Language.h"
#include "Player/PlayerWindow.h"

int main(int count, char **arguments) {
    dewmorph::speak(dewmorph::userLanguage());
    return dewmorph::showPlayer(count > 1 ? arguments[1] : nullptr);
}
