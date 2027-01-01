//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Services/ProcessFamily.h"
#include <cstdio>
#include <fstream>
#include <string>

namespace dewmorph {

std::vector<uint32_t> processFamily(uint32_t process) {
    std::vector<uint32_t> all;
    while (process > 1 && all.size() < 16) {
        all.push_back(process);
        std::string line;
        std::getline(std::ifstream("/proc/" + std::to_string(process) + "/stat"), line);
        // The name goes before it, in parentheses and with anything in it.
        const size_t name = line.rfind(')');
        char state = 0;
        process = 0;
        if (name != std::string::npos) {
            std::sscanf(line.c_str() + name + 1, " %c %u", &state, &process);
        }
    }
    return all;
}

} // namespace dewmorph
