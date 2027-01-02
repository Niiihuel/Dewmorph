//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FileChanges.h"
#include "Files/Folder.h"
#include "Files/GioFile.h"
#include "Images/Orientation.h"
#include "Language/Language.h"
#include <cerrno>
#include <filesystem>
#include <map>
#include <optional>
#include <sys/xattr.h>
#include <utility>

namespace dewmorph {
namespace {

// The real one, as far as it exists: two paths of one place are the same.
std::filesystem::path realPath(GFile *file) {
    const std::string path = taken(g_file_get_path(file));
    std::error_code error;
    auto real = path.empty() ? std::filesystem::path() : std::filesystem::weakly_canonical(path, error);
    return error ? std::filesystem::path(path) : real;
}

bool isWithin(const File &folder, const File &source) {
    if (g_file_equal(folder.get(), source.get()) || g_file_has_prefix(folder.get(), source.get())) {
        return true;
    }
    // A shortcut is put somewhere as such, wherever it leads.
    if (g_file_query_file_type(source.get(), G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, nullptr) !=
        G_FILE_TYPE_DIRECTORY) {
        return false;
    }
    const auto outer = realPath(source.get());
    const auto inner = realPath(folder.get());
    return !outer.empty() && !inner.empty() && std::ranges::mismatch(outer, inner).in1 == outer.end();
}

// The names are read before anything changes.
bool childrenOf(GFile *folder, std::vector<File> &children, GError **error) {
    g_autoptr(GFileEnumerator) list = g_file_enumerate_children(
        folder, G_FILE_ATTRIBUTE_STANDARD_NAME, G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, nullptr, error
    );
    while (list) {
        GFile *child = nullptr;
        if (!g_file_enumerator_iterate(list, nullptr, &child, nullptr, error)) {
            return false;
        }
        if (!child) {
            return true;
        }
        children.emplace_back(static_cast<GFile *>(g_object_ref(child)));
    }
    return false;
}

constexpr auto copyFlags =
    static_cast<GFileCopyFlags>(G_FILE_COPY_NOFOLLOW_SYMLINKS | G_FILE_COPY_ALL_METADATA);

bool isFolder(GFile *file) {
    return g_file_query_file_type(file, G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, nullptr) ==
           G_FILE_TYPE_DIRECTORY;
}

bool isThere(GFile *file) {
    // A shortcut to nowhere is there too.
    return g_file_query_file_type(file, G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, nullptr) != G_FILE_TYPE_UNKNOWN;
}

// Tells how far one file is, after those before it.
struct Advance {
    FileTask &task;
    const uint64_t before = task.done();

    static void tell(goffset done, goffset, gpointer data) {
        const auto &self = *static_cast<Advance *>(data);
        self.task.setDone(self.before + static_cast<uint64_t>(std::max<goffset>(0, done)));
    }
};

bool deleteTree(GFile *file, GCancellable *cancellable, GError **error) {
    Error first;
    if (g_file_delete(file, cancellable, &first.error)) {
        return true;
    }
    if (!first.is(G_IO_ERROR_NOT_EMPTY)) {
        g_propagate_error(error, g_steal_pointer(&first.error));
        return false;
    }
    std::vector<File> children;
    return childrenOf(file, children, error) &&
           std::ranges::all_of(
               children, [&](const File &child) { return deleteTree(child.get(), cancellable, error); }
           ) &&
           g_file_delete(file, cancellable, error);
}

// GIO leaves what it had written of a copy that did not end. Only for a target that was not there before, and
// that is not of another who was faster.
void removeRest(GFile *target, bool wasThere, const GError *error) {
    if (!wasThere && !g_error_matches(error, G_IO_ERROR, G_IO_ERROR_EXISTS)) {
        g_file_delete(target, nullptr, nullptr);
    }
}

bool copyTree(GFile *source, GFile *target, FileTask &task, GError **error) {
    if (!isFolder(source)) {
        Advance advance{task};
        const bool wasThere = isThere(target);
        Error own;
        if (g_file_copy(source, target, copyFlags, task.cancellable(), Advance::tell, &advance, &own.error)) {
            return true;
        }
        removeRest(target, wasThere, own.error);
        g_propagate_error(error, g_steal_pointer(&own.error));
        return false;
    }
    std::vector<File> children;
    if (!childrenOf(source, children, error) || !g_file_make_directory(target, task.cancellable(), error)) {
        return false;
    }
    for (const File &child : children) {
        const std::string name = taken(g_file_get_basename(child.get()));
        const File place(g_file_get_child(target, name.c_str()));
        Error own;
        if (!copyTree(child.get(), place.get(), task, &own.error)) {
            // It is of something inside, as on a disk where "a" and "A" are one: another name for the whole
            // does not help.
            if (own.is(G_IO_ERROR_EXISTS)) {
                own.error->code = G_IO_ERROR_FAILED;
            }
            g_propagate_error(error, g_steal_pointer(&own.error));
            return false;
        }
    }
    // At the end, or its date would be that of the last file.
    g_file_copy_attributes(source, target, copyFlags, nullptr, nullptr);
    return true;
}

// What was made of a folder until then is of no use to anyone.
bool copyWhole(GFile *source, GFile *target, FileTask &task, GError **error) {
    const bool wasThere = isThere(target);
    if (copyTree(source, target, task, error)) {
        return true;
    }
    if (!wasThere && isFolder(source) && isThere(target)) {
        deleteTree(target, nullptr, nullptr);
    }
    return false;
}

bool moveTree(GFile *source, GFile *target, FileTask &task, GError **error) {
    Error first;
    Advance advance{task};
    const bool wasThere = isThere(target);
    if (g_file_move(source, target, copyFlags, task.cancellable(), Advance::tell, &advance, &first.error)) {
        return true;
    }
    // A folder to another disk.
    if (!first.is(G_IO_ERROR_WOULD_RECURSE)) {
        // To another disk it is a copy at first.
        if (isThere(source)) {
            removeRest(target, wasThere, first.error);
        }
        g_propagate_error(error, g_steal_pointer(&first.error));
        return false;
    }
    // Once all of it is there it goes on to the end, or it would be in both and whole in one.
    return copyWhole(source, target, task, error) && deleteTree(source, nullptr, error);
}

// "a.png", "a 2.png" and so on, or "a copy.png" and "a copy 2.png".
std::string numbered(const std::string &name, int time, bool isCopy) {
    if (time == 0) {
        return name;
    }
    // A name that begins with a dot is not an ending.
    const size_t dot = name.rfind('.');
    const size_t end = dot == std::string::npos || dot == 0 ? name.size() : dot;
    const std::string number = isCopy ? time == 1 ? tr(" copy") : tr(" copy ") + std::to_string(time)
                                      : " " + std::to_string(time + 1);
    return name.substr(0, end) + number + name.substr(end);
}

// Each of them, with the first problem. The rest is still done, unless the user stops it.
template <typename Act>
FileOutcome
forEach(FileChange::Kind kind, const std::vector<std::string> &uris, const FileTask &task, Act act) {
    FileOutcome outcome{.change = {.kind = kind}};
    for (const std::string &uri : uris) {
        if (task.isCancelled()) {
            break;
        }
        Error error;
        // Where it is now, or nothing when it stays.
        const std::optional<std::string> place = act(fileOf(uri), error);
        if (place) {
            outcome.change.places.push_back({kind == FileChange::Kind::Make ? "" : uri, *place});
        }
        if (outcome.problem.empty() && !error.is(G_IO_ERROR_CANCELLED)) {
            outcome.problem = error.text();
        }
    }
    return outcome;
}

constexpr int mostNames = 1000;

// The files of the trash, by where each was. Of two with one place, the last one that was put there.
std::map<std::string, std::string> trashedPlaces() {
    struct Trashed {
        std::string date;
        std::string uri;
    };

    std::map<std::string, Trashed> found;
    const File trash = fileOf("trash:///");
    g_autoptr(GFileEnumerator) list = g_file_enumerate_children(
        trash.get(),
        G_FILE_ATTRIBUTE_STANDARD_NAME "," G_FILE_ATTRIBUTE_TRASH_ORIG_PATH
                                       "," G_FILE_ATTRIBUTE_TRASH_DELETION_DATE,
        G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS,
        nullptr,
        nullptr
    );
    while (list) {
        const Info info(g_file_enumerator_next_file(list, nullptr, nullptr));
        if (!info) {
            break;
        }
        const char *path =
            g_file_info_get_attribute_byte_string(info.get(), G_FILE_ATTRIBUTE_TRASH_ORIG_PATH);
        const std::string date = attribute(info, G_FILE_ATTRIBUTE_TRASH_DELETION_DATE);
        if (!path) {
            continue;
        }
        Trashed &one = found[uriOf(File(g_file_new_for_path(path)))];
        if (one.uri.empty() || date > one.date) {
            one = {date, uriOf(File(g_file_enumerator_get_child(list, info.get())))};
        }
    }
    std::map<std::string, std::string> places;
    for (const auto &[from, one] : found) {
        places[from] = one.uri;
    }
    return places;
}

FileMeasure measure(GFile *file, const FileTask &task) {
    const Info info(g_file_query_info(
        file,
        G_FILE_ATTRIBUTE_STANDARD_TYPE "," G_FILE_ATTRIBUTE_STANDARD_SIZE
                                       "," G_FILE_ATTRIBUTE_STANDARD_ALLOCATED_SIZE,
        G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS,
        nullptr,
        nullptr
    ));
    if (!info || task.isCancelled()) {
        return {};
    }
    if (g_file_info_get_file_type(info.get()) != G_FILE_TYPE_DIRECTORY) {
        return {
            static_cast<uint64_t>(std::max<goffset>(0, g_file_info_get_size(info.get()))),
            g_file_info_get_attribute_uint64(info.get(), G_FILE_ATTRIBUTE_STANDARD_ALLOCATED_SIZE),
            1
        };
    }
    FileMeasure all;
    std::vector<File> children;
    childrenOf(file, children, nullptr);
    for (const File &child : children) {
        const FileMeasure one = measure(child.get(), task);
        all.size += one.size;
        all.room += one.room;
        all.count += one.count;
    }
    return all;
}

// How often who waits is told.
constexpr std::chrono::milliseconds tellingPause{80};

} // namespace

FileTask::FileTask(std::function<void()> moved)
    : moved_(std::move(moved)), cancellable_(g_cancellable_new()) {}

FileTask::~FileTask() {
    g_object_unref(cancellable_);
}

void FileTask::cancel() const {
    g_cancellable_cancel(cancellable_);
}

bool FileTask::isCancelled() const {
    return g_cancellable_is_cancelled(cancellable_);
}

void FileTask::setDone(uint64_t done) {
    done_ = done;
    if (const auto now = std::chrono::steady_clock::now(); moved_ && now - told_ >= tellingPause) {
        told_ = now;
        moved_();
    }
}

FileMeasure measureFiles(const std::vector<std::string> &uris, const FileTask &task) {
    FileMeasure all;
    for (const std::string &uri : uris) {
        const FileMeasure one = measure(fileOf(uri).get(), task);
        all.size += one.size;
        all.room += one.room;
        all.count += one.count;
    }
    return all;
}

FileOutcome
copyFiles(const std::vector<std::string> &uris, const std::string &folder, bool isMoved, FileTask &task) {
    const File into = fileOf(folder);
    // Within a disk a move is only another name.
    const std::string disk = diskOf(folder);
    if (!isMoved || std::ranges::any_of(uris, [&](const std::string &uri) { return diskOf(uri) != disk; })) {
        task.setTotal(measureFiles(uris, task).size);
    }
    const auto kind = isMoved ? FileChange::Kind::Move : FileChange::Kind::Make;
    return forEach(kind, uris, task, [&](const File &source, Error &error) -> std::optional<std::string> {
        const std::string name = taken(g_file_get_basename(source.get()));
        const File parent(g_file_get_parent(source.get()));
        const bool isInIt = parent && g_file_equal(parent.get(), into.get());
        if (isMoved && isInIt) {
            return std::nullopt;
        }
        if (isWithin(into, source)) {
            g_set_error(
                &error.error,
                G_IO_ERROR,
                G_IO_ERROR_FAILED,
                tr("“%s” cannot be put inside itself."),
                name.c_str()
            );
            return std::nullopt;
        }
        for (int time = isInIt ? 1 : 0; time < mostNames; ++time) {
            g_clear_error(&error.error);
            const File target(g_file_get_child(into.get(), numbered(name, time, isInIt).c_str()));
            if (isMoved ? moveTree(source.get(), target.get(), task, &error.error)
                        : copyWhole(source.get(), target.get(), task, &error.error)) {
                return uriOf(target);
            }
            if (!error.is(G_IO_ERROR_EXISTS)) {
                break;
            }
        }
        return std::nullopt;
    });
}

FileOutcome settleFile(const std::string &uri, const std::string &folder, const std::string &name) {
    FileTask task;
    std::string problem;
    for (int time = 0; time < mostNames; ++time) {
        Error error;
        const File target(g_file_get_child(fileOf(folder).get(), numbered(name, time, false).c_str()));
        if (moveTree(fileOf(uri).get(), target.get(), task, &error.error)) {
            return {.change = {FileChange::Kind::Make, {{"", uriOf(target)}}}};
        }
        problem = error.text();
        if (!error.is(G_IO_ERROR_EXISTS)) {
            break;
        }
    }
    return {.problem = problem};
}

FileOutcome trashFiles(const std::vector<std::string> &uris) {
    return forEach(FileChange::Kind::Trash, uris, FileTask(), [](const File &file, Error &error) {
        return g_file_trash(file.get(), nullptr, &error.error) ? std::optional<std::string>("")
                                                               : std::nullopt;
    });
}

FileOutcome deleteFiles(const std::vector<std::string> &uris, FileTask &task) {
    return forEach(
        FileChange::Kind::Move,
        uris,
        task,
        [&](const File &file, Error &error) -> std::optional<std::string> {
            deleteTree(file.get(), task.cancellable(), &error.error);
            // There is no way back.
            return std::nullopt;
        }
    );
}

FileOutcome putBackFiles(const std::vector<std::string> &uris) {
    FileTask task;
    // To undo it they go to the trash again.
    return forEach(
        FileChange::Kind::Make,
        uris,
        task,
        [&](const File &file, Error &error) -> std::optional<std::string> {
            const Info info(g_file_query_info(
                file.get(),
                G_FILE_ATTRIBUTE_TRASH_ORIG_PATH,
                G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS,
                nullptr,
                &error.error
            ));
            const char *path =
                info ? g_file_info_get_attribute_byte_string(info.get(), G_FILE_ATTRIBUTE_TRASH_ORIG_PATH)
                     : nullptr;
            if (path) {
                const File place(g_file_new_for_path(path));
                if (moveTree(file.get(), place.get(), task, &error.error)) {
                    return uriOf(place);
                }
            } else if (!error.error) {
                g_set_error_literal(
                    &error.error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, tr("It is not known where it was.")
                );
            }
            return std::nullopt;
        }
    );
}

FileOutcome makeFolder(const std::string &parent) {
    const File into = fileOf(parent);
    std::string problem;
    for (int time = 0; time < mostNames; ++time) {
        Error error;
        const File folder(g_file_get_child(into.get(), numbered(tr("untitled folder"), time, false).c_str()));
        if (g_file_make_directory(folder.get(), nullptr, &error.error)) {
            return {.change = {FileChange::Kind::Make, {{"", uriOf(folder)}}}};
        }
        problem = error.text();
        if (!error.is(G_IO_ERROR_EXISTS)) {
            break;
        }
    }
    return {.problem = problem};
}

FileOutcome linkFiles(const std::vector<std::string> &uris, const std::string &folder) {
    const File into = fileOf(folder);
    FileOutcome outcome{.change = {.kind = FileChange::Kind::Make}};
    for (const std::string &uri : uris) {
        const File file = fileOf(uri);
        g_autofree char *path = g_file_get_path(file.get());
        g_autofree char *name = g_file_get_basename(file.get());
        std::string problem = path ? "" : tr("It is not on this computer.");
        for (int time = 0; path && time < mostNames; ++time) {
            Error error;
            const File alias(
                g_file_get_child(into.get(), numbered(name + std::string(tr(" alias")), time, false).c_str())
            );
            if (g_file_make_symbolic_link(alias.get(), path, nullptr, &error.error)) {
                outcome.change.places.push_back({"", uriOf(alias)});
                problem.clear();
                break;
            }
            problem = error.text();
            if (!error.is(G_IO_ERROR_EXISTS)) {
                break;
            }
        }
        if (outcome.problem.empty()) {
            outcome.problem = problem;
        }
    }
    return outcome;
}

FileOutcome renameFile(const std::string &uri, const std::string &name) {
    Error error;
    const File renamed(g_file_set_display_name(fileOf(uri).get(), name.c_str(), nullptr, &error.error));
    return renamed ? FileOutcome{.change = {FileChange::Kind::Move, {{uri, uriOf(renamed)}}}}
                   : FileOutcome{.problem = error.text()};
}

bool canTurn(const std::string &type) {
    return type == "image/jpeg" || type == "image/png";
}

FileOutcome turnPictures(const std::vector<std::string> &uris, bool isLeft) {
    FileOutcome outcome{.change = {.kind = FileChange::Kind::Turn}};
    for (const std::string &uri : uris) {
        const File file = fileOf(uri);
        Error error;
        g_autofree char *bytes = nullptr;
        g_autofree char *tag = nullptr;
        gsize size = 0;
        // Another file takes its place, so its tags would go.
        const Info kept(g_file_query_info(file.get(), "xattr::*", G_FILE_QUERY_INFO_NONE, nullptr, nullptr));
        if (g_file_load_contents(file.get(), nullptr, &bytes, &size, &tag, &error.error)) {
            const std::string picture(bytes, size);
            auto turned = withOrientation(picture, turnedOrientation(orientationOf(picture), isLeft));
            turned = turned ? turned : turnedPng(picture, isLeft);
            if (!turned) {
                g_set_error_literal(
                    &error.error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED, tr("This picture can’t be rotated.")
                );
            } else if (
                g_file_replace_contents(
                    file.get(),
                    turned->data(),
                    turned->size(),
                    tag,
                    false,
                    G_FILE_CREATE_NONE,
                    nullptr,
                    nullptr,
                    &error.error
                )
            ) {
                if (kept) {
                    g_file_set_attributes_from_info(
                        file.get(), kept.get(), G_FILE_QUERY_INFO_NONE, nullptr, nullptr
                    );
                }
                outcome.change.places.push_back({uri, uri});
            }
        }
        outcome.problem = outcome.problem.empty() ? error.text() : outcome.problem;
    }
    return outcome;
}

FileOutcome undoChange(const FileChange &change) {
    if (change.kind == FileChange::Kind::Turn) {
        std::vector<std::string> turned;
        for (const FileChange::Place &place : change.places) {
            turned.push_back(place.to);
        }
        return turnPictures(turned, false);
    }
    if (change.kind == FileChange::Kind::Make) {
        std::vector<std::string> made;
        for (const FileChange::Place &place : change.places) {
            made.push_back(place.to);
        }
        return trashFiles(made);
    }
    FileTask task;
    const auto trashed =
        change.kind == FileChange::Kind::Trash ? trashedPlaces() : std::map<std::string, std::string>();
    FileOutcome outcome;
    // The last one first, as they may have been in each other's way.
    for (auto place = change.places.rbegin(); place != change.places.rend(); ++place) {
        std::string now = place->to;
        if (change.kind == FileChange::Kind::Trash) {
            const auto found = trashed.find(place->from);
            now = found == trashed.end() ? "" : found->second;
        }
        Error error;
        if (now.empty()) {
            g_set_error_literal(
                &error.error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, tr("It is not in the trash any longer.")
            );
        } else if (moveTree(fileOf(now).get(), fileOf(place->from).get(), task, &error.error)) {
            outcome.change.places.push_back({now, place->from});
        }
        outcome.problem = outcome.problem.empty() ? error.text() : outcome.problem;
    }
    return outcome;
}

std::string setComment(const std::string &uri, const std::string &comment) {
    const std::string path = taken(g_file_get_path(fileOf(uri).get()));
    const int result = comment.empty()
                           ? removexattr(path.c_str(), commentAttribute)
                           : setxattr(path.c_str(), commentAttribute, comment.data(), comment.size(), 0);
    return result == 0 || (comment.empty() && errno == ENODATA) ? "" : g_strerror(errno);
}

std::string setTags(const std::string &uri, const std::vector<std::string> &tags) {
    std::string text;
    for (const std::string &tag : tags) {
        text += (text.empty() ? "" : ",") + tag;
    }
    Error error;
    g_file_set_attribute(
        fileOf(uri).get(),
        tagsAttribute,
        text.empty() ? G_FILE_ATTRIBUTE_TYPE_INVALID : G_FILE_ATTRIBUTE_TYPE_STRING,
        text.empty() ? nullptr : text.data(),
        G_FILE_QUERY_INFO_NONE,
        nullptr,
        &error.error
    );
    return error.text();
}

} // namespace dewmorph
