//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Calculator/CalculatorWindow.h"
#include "Language/Language.h"

int main() {
    dewmorph::speak(dewmorph::userLanguage());
    return dewmorph::showCalculator();
}
