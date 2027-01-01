//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <vector>

namespace dewmorph {

// A process and those that started it, up to that of the system.
std::vector<uint32_t> processFamily(uint32_t process);

} // namespace dewmorph
