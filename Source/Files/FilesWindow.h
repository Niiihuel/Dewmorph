//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/FileRequest.h"

namespace dewmorph {

// What the compositor and the entry of the menus know it by.
inline constexpr const char *filesIdentifier = "io.github.niiihuel.Dewmorph.Files";

// A window with the files of a folder, which is a path or an address, or the user's own when it is null.
// Until it is closed. With a request it is for the user to choose, and what they do is in `answer`.
int showFiles(const char *folder, const FileRequest *request = nullptr, FileAnswer *answer = nullptr);

} // namespace dewmorph
