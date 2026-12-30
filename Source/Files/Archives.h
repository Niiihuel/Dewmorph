//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/FileChanges.h"
#include <string>
#include <vector>

namespace dewmorph {

// As with the other changes, none of it is for the main thread, and nothing is written over.

// By its kind. Those that are archives inside and something else for the user, as a document, are not.
bool isArchive(const std::string &type);

// Into a zip beside them, with the name of the one that there is, or "Archive". They are all of one folder.
FileOutcome compressFiles(const std::vector<std::string> &uris, FileTask &task);

// Beside the archive: what is in it when that is one thing, or else a folder with its name. What is stopped
// or goes wrong leaves nothing. One with a password that is not this one tells that it needs it.
FileOutcome extractArchive(const std::string &uri, const std::string &password, FileTask &task);

} // namespace dewmorph
