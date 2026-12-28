//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace dewmorph {

// What the header keeps from one time to the next, in a small file. 0 is what was never kept.
std::filesystem::path keptFolder();

int64_t kept(const char *name, const std::filesystem::path &folder = keptFolder());

// Empty without one.
std::string keptText(const char *name, const std::filesystem::path &folder = keptFolder());

void keep(const char *name, int64_t value, const std::filesystem::path &folder = keptFolder());

// All of them at once.
void keep(
    const std::vector<std::pair<std::string, int64_t>> &values,
    const std::filesystem::path &folder = keptFolder(),
    const std::vector<std::pair<std::string, std::string>> &texts = {}
);

} // namespace dewmorph
