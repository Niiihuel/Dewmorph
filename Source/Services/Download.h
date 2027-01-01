//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include <cstddef>
#include <cstdint>
#include <stop_token>
#include <string>
#include <vector>

namespace dewmorph {

struct DownloadOptions {
    size_t mostBytes = 8 * 1024 * 1024;
    long seconds = 15;
    // Whether all of the way has to be encrypted.
    bool isSecure = false;
    // What asks for it, for the servers that answer to no one without a name.
    const char *program = nullptr;
};

// What is at an address of the web, or nothing when it does not come or is more than that. It waits for it,
// or until it is asked to stop.
std::vector<uint8_t>
download(const std::string &address, const std::stop_token &stop, const DownloadOptions &options = {});

} // namespace dewmorph
