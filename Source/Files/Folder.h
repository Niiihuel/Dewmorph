//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/FileChanges.h"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace dewmorph {

// The files themselves, through GIO: also those of the trash, and of the network where GVfs has it. All of it
// waits for the disk, so none of it is for the main thread. What can fail returns why, which is empty when it
// went well.

inline constexpr const char *trashFolder = "trash:///";
inline constexpr const char *recentFolder = "recent:///";

struct FileEntry {
    std::string uri;
    std::string name;
    // As people call what it is: "PNG image".
    std::string kind;
    // Its names in the theme, the best one first.
    std::vector<std::string> icons;
    // "image/png".
    std::string type;
    // The file of a picture of what is in it, if it has one.
    std::string picture;
    // What the names are sorted by: "2" comes before "10", and capitals do not matter.
    std::string order;
    std::vector<std::string> tags;
    std::string disk;
    bool isFolder = false;
    bool isHidden = false;
    bool canRename = false;
    uint64_t size = 0;
    // In seconds since 1970.
    int64_t modified = 0;

    bool operator==(const FileEntry &) const = default;
};

struct FolderContent {
    std::string uri;
    std::string title;
    // Empty for the first one of all.
    std::string parent;
    std::string disk;
    std::vector<FileEntry> entries;
    std::string problem;
};

FolderContent readFolder(const std::string &uri);

enum class FileOrder { Name, Modified, Size, Kind };

// Those that are equal go by their names.
void sortFiles(std::vector<FileEntry> &entries, FileOrder order, bool isAscending);

// With the application that the user has for it.
std::string openFile(const std::string &uri);

// An application that opens a kind of file.
struct FileProgram {
    std::string id;
    std::string name;
    // Its name in the theme, or a file.
    std::string icon;

    bool operator==(const FileProgram &) const = default;
};

// That of the user first.
std::vector<FileProgram> programsFor(const std::string &type);

std::string openFilesWith(const std::vector<std::string> &uris, const std::string &program);

// From then on it opens all of this kind.
std::string setUsualProgram(const std::string &type, const std::string &program);

// Whether it is one of them.
template <typename Range, typename Value, typename Member = std::identity>
bool isAmong(const Range &all, const Value &value, Member member = {}) {
    return std::ranges::find(all, value, member) != std::ranges::end(all);
}

// Without capitals nor accents, to compare what people write.
std::string foldedText(const std::string &text);

// The files of a folder, and of those in it, with this in their names, or with a tag.
struct FileQuery {
    std::string folder;
    std::string text{};
    std::string tag{};
    bool includesHidden = false;
};

// Those nearer come first, some at a time. It ends early once the task is cancelled, or with too many.
void searchFiles(
    const FileQuery &query, const FileTask &task, const std::function<void(std::vector<FileEntry>)> &found
);

// What there is to know of one.
struct FileDetails {
    FileEntry entry;
    // The folder that it is in, for people.
    std::string place{};
    int64_t created = 0;
    int64_t opened = 0;
    // Who may do what with it.
    std::vector<std::pair<std::string, std::string>> access{};
    // Whether who asks may read it, and change it.
    bool canRead = true;
    bool canWrite = true;
    // What the user wrote about it.
    std::string comment{};
    // What it takes in the disk.
    uint64_t room = 0;
    std::string problem{};
};

FileDetails readDetails(const std::string &uri);

// How it begins, if it is text.
std::string readText(const std::string &uri, size_t most);

// Which disk it is on, to know what is a copy and what only another name.
std::string diskOf(const std::string &uri);

// A place of the side of the window.
struct FolderPlace {
    std::string title;
    std::string symbol;
    std::string uri;
    std::string disk{};
};

// The folders that the user has for their things.
std::vector<FolderPlace> usualFolders();

// The folders that it is in, the first one of all before, and itself. It does not wait for the disk.
std::vector<FolderPlace> pathOf(const std::string &uri);

// As people write it, "/home/one/two.txt". What has no path has its address.
std::string pathText(const std::string &uri);

// What people wrote: a path, also from the folder that is seen or with "~", or an address.
struct FoundPlace {
    std::string folder;
    // If it is one, which is in the folder.
    std::string file;
    std::string problem;
};

FoundPlace findPlace(const std::string &text, const std::string &folder);

// What was copied, as the file managers of the desktop tell each other.
struct FileClip {
    static constexpr const char *type = "x-special/gnome-copied-files";

    std::vector<std::string> uris;
    bool isCut = false;

    std::string text() const;

    // Also of a plain list of addresses. What is not one is left out.
    static FileClip parse(const std::string &text);
};

// "Today, 15:45".
std::string dateText(int64_t date, int64_t now);

} // namespace dewmorph
