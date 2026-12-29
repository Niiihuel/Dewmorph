//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <filesystem>

namespace dewmorph {

// The program that draws on a picture, in a window as those of any other: the compositor moves it, floats it
// or puts it beside the rest, as the user has it set up. Its result is that of the process.
int markUp(const std::filesystem::path &file);

} // namespace dewmorph
