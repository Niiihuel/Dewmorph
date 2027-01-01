//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Services/ServiceLoop.h"
#include "Updates/UpdateService.h"
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace dewmorph {

// A part of what a project says of a version.
struct NoteBlock {
    enum class Kind : uint8_t { Heading, Text, Item, Media };

    Kind kind = Kind::Text;
    // Or the address of a picture or a video.
    std::string text{};

    bool operator==(const NoteBlock &) const = default;
};

struct ReleaseNotes {
    std::string version{};
    std::vector<NoteBlock> blocks{};

    bool operator==(const ReleaseNotes &) const = default;
};

// Something to see in them: a picture, or the file of a video. With neither, it could not be read.
struct NoteMedia {
    std::shared_ptr<const morphglass::Image> picture{};
    std::filesystem::path video{};
};

struct UpdateNotes {
    // What it is of, or none.
    Update update{};
    bool isLoading = false;
    // Whether the project could not be asked.
    bool hasFailed = false;
    // The newest first.
    std::vector<ReleaseNotes> releases{};
    // By their addresses, as they come.
    std::map<std::string, NoteMedia> media{};
};

// "owner/name" when the website of a project is its repository on GitHub, or empty.
std::string repositoryOf(std::string_view website);

// Whether it is the same version, packed again.
bool isBuiltAgain(const Update &update);

// What there is to read and to see in the Markdown of a version. Between `<!-- es -->` and the next of those
// it is in that language, and before the first one in English.
std::vector<NoteBlock> readNotes(const std::string &markdown, const std::string &language);

// From what GitHub answers: those of the versions that an update brings.
std::vector<ReleaseNotes>
readReleases(const std::string &answer, const Update &update, const std::string &language);

// Asks the project of an update what changes with it. Only GitHub is asked, and only when the user wants to
// know.
class NotesService final {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const UpdateNotes &)>;

    explicit NotesService(Handler changed);

    ~NotesService();

    NotesService(const NotesService &) = delete;

    NotesService &operator=(const NotesService &) = delete;

    // It leaves the one before.
    void ask(const Update &update);

    private:
    void read(UpdateNotes notes, const std::stop_token &stop) const;

    NoteMedia load(const std::string &address, const std::stop_token &stop) const;

    const std::shared_ptr<Handler> handler_;
    // Of the videos, while this is there.
    const std::filesystem::path folder_;
    std::stop_source stop_;
    ServiceLoop loop_;
};

} // namespace dewmorph
