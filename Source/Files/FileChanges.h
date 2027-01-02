//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

typedef struct _GCancellable GCancellable;

namespace dewmorph {

// What changes the files. As with what reads them, all of it waits for the disk, so none of it is for the
// main thread, and nothing here ever writes over a file that was there.

// Something long, for others to see how far it is and to stop it, from any thread.
class FileTask final {
    public:
    // Called where the work is done, some times each second while it goes on.
    explicit FileTask(std::function<void()> moved = {});

    ~FileTask();

    FileTask(const FileTask &) = delete;

    FileTask &operator=(const FileTask &) = delete;

    void cancel() const;

    bool isCancelled() const;

    // In bytes.
    uint64_t done() const {
        return done_;
    }

    // None while it is not known.
    uint64_t total() const {
        return total_;
    }

    void setTotal(uint64_t total) {
        total_ = total;
    }

    void setDone(uint64_t done);

    GCancellable *cancellable() const {
        return cancellable_;
    }

    private:
    std::function<void()> moved_;
    std::chrono::steady_clock::time_point told_;
    std::atomic<uint64_t> done_ = 0;
    std::atomic<uint64_t> total_ = 0;
    GCancellable *const cancellable_;
};

// What was done, to undo it.
struct FileChange {
    enum class Kind { Move, Make, Trash, Turn };

    // Where each was, and where it is now: nowhere before it was made, and in the trash its place is not
    // known.
    struct Place {
        std::string from;
        std::string to;

        bool operator==(const Place &) const = default;
    };

    Kind kind = Kind::Move;
    std::vector<Place> places{};
};

struct FileOutcome {
    // Why something could not be done, which is empty when all of it was, or when the user stopped it.
    std::string problem{};
    FileChange change{};
    // Of an archive, which has another one than the one that was given, or than none.
    bool needsPassword = false;
};

// Into the folder. One whose name is taken there gets a number, or "copy" in the folder where it already is.
FileOutcome
copyFiles(const std::vector<std::string> &uris, const std::string &folder, bool isMoved, FileTask &task);

// What was just made, from where it was made to the folder where it stays, with a number if the name is
// taken.
FileOutcome settleFile(const std::string &uri, const std::string &folder, const std::string &name);

FileOutcome trashFiles(const std::vector<std::string> &uris);

// For good.
FileOutcome deleteFiles(const std::vector<std::string> &uris, FileTask &task);

// From the trash to where they were.
FileOutcome putBackFiles(const std::vector<std::string> &uris);

FileOutcome makeFolder(const std::string &parent);

// An alias of each one in the folder, with a number if its name is taken. They are links.
FileOutcome linkFiles(const std::vector<std::string> &uris, const std::string &folder);

FileOutcome renameFile(const std::string &uri, const std::string &name);

// A quarter of a turn, as the same file. Their pixels stay as they are, or only change places.
FileOutcome turnPictures(const std::vector<std::string> &uris, bool isLeft);

// Whether it is one of those that are turned.
bool canTurn(const std::string &type);

// What was moved goes back, what was turned too, what was made goes to the trash, and what is in the trash
// comes back.
FileOutcome undoChange(const FileChange &change);

// As the file managers of KDE keep them, so they see each other's. None takes them all away.
std::string setTags(const std::string &uri, const std::vector<std::string> &tags);

// What the user writes about it, as KDE keeps it too. None takes it away.
std::string setComment(const std::string &uri, const std::string &comment);

struct FileMeasure {
    uint64_t size = 0;
    // What it takes in the disk.
    uint64_t room = 0;
    // Without the folders.
    uint64_t count = 0;
};

// With all that is in the folders.
FileMeasure measureFiles(const std::vector<std::string> &uris, const FileTask &task);

} // namespace dewmorph
