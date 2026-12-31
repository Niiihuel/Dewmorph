//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/Folder.h"
#include "Language/Language.h"
#include <gio/gio.h>
#include <optional>
#include <string>
#include <vector>

namespace dewmorph {

// "Pictures", and what they are.
struct FileFilter {
    std::string name;
    // "*.png", whose capitals do not matter.
    std::vector<std::string> patterns{};
    // "image/*".
    std::vector<std::string> types{};

    bool has(const FileEntry &entry) const;
};

// What another program asks the user for: files, a folder, or where to write one.
struct FileRequest {
    enum class Kind { Open, Folder, Save };

    Kind kind = Kind::Open;
    bool isMultiple = false;
    std::string title{};
    // What the button says.
    std::string button = tr("Open");
    // Where it begins, or nothing for the folder of the user.
    std::string folder{};
    // Of what is to be written.
    std::string name{};
    std::vector<FileFilter> filters{};
    size_t filter = 0;
};

struct FileAnswer {
    // None when the user leaves it.
    std::vector<std::string> uris{};
    size_t filter = 0;
};

// As the portals of the desktop ask it: "OpenFile", "SaveFile" or "SaveFiles", and what goes with it, a{sv}.
FileRequest readRequest(const std::string &method, const std::string &title, GVariant *options);

// What they are answered, a{sv}, which floats. Only the files that have a path are in it.
GVariant *writtenAnswer(const std::string &method, GVariant *options, const FileAnswer &answer);

// Offers it to the portals, `org.freedesktop.impl.portal.FileChooser`, with a window of its own for each one
// that is asked for. Until the session ends.
int serveFileChooser();

// That window. What it is asked comes in the input, and the answer goes to the output.
int answerFileChooser();

} // namespace dewmorph
