//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/Archives.h"
#include "Files/GioFile.h"
#include "Language/Language.h"
#include <archive.h>
#include <archive_entry.h>
#include <array>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <locale.h>
#include <optional>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>

namespace dewmorph {
namespace {
namespace fs = std::filesystem;

constexpr std::array archiveTypes{
    "application/zip",
    "application/x-7z-compressed",
    "application/vnd.rar",
    "application/x-rar",
    "application/x-tar",
    "application/x-compressed-tar",
    "application/x-bzip-compressed-tar",
    "application/x-bzip2-compressed-tar",
    "application/x-xz-compressed-tar",
    "application/x-lzma-compressed-tar",
    "application/x-lz4-compressed-tar",
    "application/x-zstd-compressed-tar",
    "application/gzip",
    "application/x-bzip",
    "application/x-bzip2",
    "application/x-xz",
    "application/x-lzma",
    "application/x-lz4",
    "application/zstd",
    "application/vnd.ms-cab-compressed",
    "application/x-lha",
    "application/x-xar",
    "application/x-cpio"
};

// Of one file alone, which has no name in there.
constexpr std::array endings{".gz", ".bz2", ".xz", ".lzma", ".lz4", ".zst"};

constexpr size_t blockSize = 128 * 1024;

struct EndArchive {
    void operator()(archive *one) const {
        archive_free(one);
    }

    void operator()(archive_entry *one) const {
        archive_entry_free(one);
    }
};

using Archive = std::unique_ptr<archive, EndArchive>;
using Entry = std::unique_ptr<archive_entry, EndArchive>;

// libarchive reads the names by the locale of the thread, which may be none.
class NamesOfUnicode final {
    public:
    NamesOfUnicode() : own_(newlocale(LC_CTYPE_MASK, "C.UTF-8", nullptr)), before_(uselocale(own_)) {}

    ~NamesOfUnicode() {
        uselocale(before_);
        if (own_) {
            freelocale(own_);
        }
    }

    NamesOfUnicode(const NamesOfUnicode &) = delete;

    NamesOfUnicode &operator=(const NamesOfUnicode &) = delete;

    private:
    const locale_t own_;
    const locale_t before_;
};

// A hidden place on the same disk, whose end takes with it all that was not moved out.
class Workshop final {
    public:
    explicit Workshop(const fs::path &folder) {
        std::string name = (folder / ".dewmorph-XXXXXX").string();
        if (mkdtemp(name.data())) {
            path_ = name;
        } else {
            problem_ = std::strerror(errno);
        }
    }

    ~Workshop() {
        if (!path_.empty()) {
            std::error_code error;
            fs::remove_all(path_, error);
        }
    }

    Workshop(const Workshop &) = delete;

    Workshop &operator=(const Workshop &) = delete;

    const fs::path &path() const {
        return path_;
    }

    const std::string &problem() const {
        return problem_;
    }

    private:
    fs::path path_;
    std::string problem_;
};

fs::path pathOnDisk(const std::string &uri) {
    return taken(g_file_get_path(fileOf(uri).get()));
}

std::string uriOnDisk(const fs::path &path) {
    return uriOf(File(g_file_new_for_path(path.c_str())));
}

std::string problemOf(archive *one) {
    const char *text = archive_error_string(one);
    return text ? text : tr("It cannot be read.");
}

FileOutcome failed(const std::string &problem) {
    return {.problem = problem};
}

constexpr const char *notOnDisk = "It is not on a disk of this computer.";

// MARK: Compressing

class Packer final {
    public:
    Packer(const fs::path &target, FileTask &task) : task_(task), zip_(archive_write_new()) {
        if (archive_write_set_format_zip(zip_.get()) != ARCHIVE_OK ||
            archive_write_set_options(zip_.get(), "hdrcharset=UTF-8") != ARCHIVE_OK ||
            archive_write_open_filename(zip_.get(), target.c_str()) != ARCHIVE_OK) {
            problem_ = problemOf(zip_.get());
        }
    }

    // With all that is in it. False when it cannot go on.
    bool add(const fs::path &path, const std::string &name) {
        if (!problem_.empty() || task_.isCancelled()) {
            return false;
        }
        struct stat facts{};
        if (lstat(path.c_str(), &facts) != 0) {
            return fail(path, std::strerror(errno));
        }
        const bool isFolder = S_ISDIR(facts.st_mode);
        // What is no file, as the socket of a program, has nothing to be kept.
        if (!isFolder && !S_ISREG(facts.st_mode) && !S_ISLNK(facts.st_mode)) {
            return true;
        }
        const Entry entry(archive_entry_new());
        archive_entry_copy_stat(entry.get(), &facts);
        archive_entry_set_pathname_utf8(entry.get(), name.c_str());
        std::error_code error;
        if (S_ISLNK(facts.st_mode)) {
            archive_entry_set_symlink_utf8(entry.get(), fs::read_symlink(path, error).c_str());
            archive_entry_set_size(entry.get(), 0);
        }
        int file = -1;
        if (S_ISREG(facts.st_mode)) {
            file = open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
            if (file < 0) {
                return fail(path, std::strerror(errno));
            }
        }
        const bool isWritten = archive_write_header(zip_.get(), entry.get()) >= ARCHIVE_WARN
                                   ? file < 0 || write(file, path)
                                   : fail(path, problemOf(zip_.get()));
        if (file >= 0) {
            close(file);
        }
        if (!isWritten || !isFolder) {
            return isWritten;
        }
        fs::directory_iterator child(path, error);
        for (; !error && child != fs::directory_iterator(); child.increment(error)) {
            if (!add(child->path(), name + "/" + child->path().filename().string())) {
                return false;
            }
        }
        return error ? fail(path, error.message()) : true;
    }

    // The end of the file is written here, so without it there is none.
    std::string finish() {
        if (problem_.empty() && archive_write_close(zip_.get()) != ARCHIVE_OK) {
            problem_ = problemOf(zip_.get());
        }
        return problem_;
    }

    const std::string &problem() const {
        return problem_;
    }

    private:
    bool fail(const fs::path &path, const std::string &why) {
        problem_ = "“" + path.filename().string() + "”: " + why;
        return false;
    }

    bool write(int file, const fs::path &path) {
        while (!task_.isCancelled()) {
            const ssize_t count = read(file, block_.data(), block_.size());
            if (count < 0 && errno == EINTR) {
                continue;
            }
            if (count < 0) {
                return fail(path, std::strerror(errno));
            }
            if (count == 0) {
                return true;
            }
            if (archive_write_data(zip_.get(), block_.data(), static_cast<size_t>(count)) < 0) {
                return fail(path, problemOf(zip_.get()));
            }
            task_.setDone(task_.done() + static_cast<uint64_t>(count));
        }
        return false;
    }

    FileTask &task_;
    const Archive zip_;
    std::vector<char> block_ = std::vector<char>(blockSize);
    std::string problem_;
};

// MARK: Extracting

// "a.tar.gz" is "a", and what has only one of them, as "a.txt.gz", is "a.txt".
std::string stemOf(const fs::path &archive) {
    const fs::path stem = archive.stem();
    return (stem.extension() == ".tar" ? stem.stem() : stem).string();
}

Archive openArchive(const fs::path &path, const std::string &password, std::string &problem) {
    Archive source(archive_read_new());
    archive *one = source.get();
    archive_read_support_filter_all(one);
    // Not all that there are: some would take from the disk what they name.
    archive_read_support_format_zip(one);
    archive_read_support_format_tar(one);
    archive_read_support_format_7zip(one);
    archive_read_support_format_rar(one);
    archive_read_support_format_rar5(one);
    archive_read_support_format_cab(one);
    archive_read_support_format_lha(one);
    archive_read_support_format_xar(one);
    archive_read_support_format_cpio(one);
    if (std::ranges::find(endings, path.extension().string()) != endings.end()) {
        // Anything is this, so only what has the name of it.
        archive_read_support_format_raw(one);
    }
    if (!password.empty()) {
        archive_read_add_passphrase(one, password.c_str());
    }
    if (archive_read_open_filename(one, path.c_str(), blockSize) != ARCHIVE_OK) {
        problem = problemOf(one);
        return nullptr;
    }
    return source;
}

std::string nameOf(archive_entry *entry) {
    const char *name = archive_entry_pathname(entry);
    name = name ? name : archive_entry_pathname_utf8(entry);
    if (!name) {
        return "";
    }
    if (g_utf8_validate(name, -1, nullptr)) {
        return name;
    }
    // What an old zip has them in.
    return taken(g_convert_with_fallback(name, -1, "UTF-8", "CP437", "_", nullptr, nullptr, nullptr));
}

// Within the folder, wherever the archive says. None for what is nowhere in it.
std::optional<fs::path> placeWithin(const fs::path &folder, const std::string &name) {
    fs::path place = folder;
    for (const fs::path &part : fs::path(name).relative_path()) {
        if (part == "..") {
            return std::nullopt;
        }
        if (!part.empty() && part != ".") {
            place /= part;
        }
    }
    return place;
}

// What a Mac adds for itself.
bool isOfMac(const std::string &name) {
    return name == "__MACOSX" || name.starts_with("__MACOSX/");
}

class Unpacker final {
    public:
    Unpacker(archive *source, const fs::path &folder, const std::string &single, FileTask &task)
        : source_(source), folder_(folder), single_(single), task_(task), disk_(archive_write_disk_new()) {
        // Never through a shortcut that was in the archive too, to somewhere else.
        archive_write_disk_set_options(
            disk_.get(),
            ARCHIVE_EXTRACT_TIME | ARCHIVE_EXTRACT_SECURE_SYMLINKS | ARCHIVE_EXTRACT_SECURE_NODOTDOT
        );
    }

    FileOutcome run() {
        while (!task_.isCancelled()) {
            archive_entry *entry = nullptr;
            const int result = archive_read_next_header(source_, &entry);
            if (result == ARCHIVE_EOF) {
                return archive_write_close(disk_.get()) == ARCHIVE_OK ? FileOutcome{}
                                                                      : failed(problemOf(disk_.get()));
            }
            if (result < ARCHIVE_WARN) {
                return failed(problemOf(source_));
            }
            if (auto outcome = put(entry); !outcome.problem.empty()) {
                return outcome;
            }
        }
        return {};
    }

    private:
    FileOutcome put(archive_entry *entry) {
        const bool isRaw = archive_format(source_) == ARCHIVE_FORMAT_RAW;
        if (isRaw && archive_filter_count(source_) < 2) {
            return failed(tr("It is not an archive."));
        }
        const std::string name = isRaw ? single_ : nameOf(entry);
        const auto type = archive_entry_filetype(entry);
        const char *link = archive_entry_hardlink(entry);
        const auto place = placeWithin(folder_, name);
        if (!place) {
            return failed("“" + name + tr("” would go out of its folder."));
        }
        if (*place == folder_ || isOfMac(name) ||
            (!link && type != AE_IFREG && type != AE_IFDIR && type != AE_IFLNK)) {
            return {};
        }
        if (link) {
            const auto other = placeWithin(folder_, link);
            if (!other) {
                return failed("“" + name + tr("” would go out of its folder."));
            }
            archive_entry_copy_hardlink(entry, other->c_str());
        }
        archive_entry_copy_pathname(entry, place->c_str());
        // The user can always see it, and move it.
        archive_entry_set_perm(entry, archive_entry_perm(entry) | (type == AE_IFDIR ? 0700 : 0400));

        const bool isLocked = archive_entry_is_encrypted(entry) != 0;
        if (archive_write_header(disk_.get(), entry) < ARCHIVE_WARN) {
            return failed(problemOf(disk_.get()));
        }
        const void *block = nullptr;
        size_t size = 0;
        la_int64_t offset = 0;
        while (!task_.isCancelled()) {
            const int result = archive_read_data_block(source_, &block, &size, &offset);
            if (result == ARCHIVE_EOF) {
                return archive_write_finish_entry(disk_.get()) < ARCHIVE_WARN ? failed(problemOf(disk_.get()))
                                                                              : FileOutcome{};
            }
            if (result < ARCHIVE_WARN) {
                auto outcome = failed(problemOf(source_));
                // Of the others that have one libarchive only knows that they do.
                outcome.needsPassword =
                    isLocked && (archive_format(source_) & ARCHIVE_FORMAT_BASE_MASK) == ARCHIVE_FORMAT_ZIP;
                return outcome;
            }
            if (archive_write_data_block(disk_.get(), block, size, offset) < ARCHIVE_WARN) {
                return failed(problemOf(disk_.get()));
            }
            task_.setDone(static_cast<uint64_t>(std::max<la_int64_t>(0, archive_filter_bytes(source_, -1))));
        }
        return {};
    }

    archive *const source_;
    const fs::path folder_;
    const std::string single_;
    FileTask &task_;
    const Archive disk_;
};

} // namespace

bool isArchive(const std::string &type) {
    return std::ranges::find(archiveTypes, type) != archiveTypes.end();
}

FileOutcome compressFiles(const std::vector<std::string> &uris, FileTask &task) {
    const NamesOfUnicode names;
    std::vector<fs::path> paths;
    for (const std::string &uri : uris) {
        paths.push_back(pathOnDisk(uri));
        if (paths.back().empty()) {
            return failed(tr(notOnDisk));
        }
    }
    if (paths.empty()) {
        return {};
    }
    const fs::path folder = paths.front().parent_path();
    const Workshop workshop(folder);
    if (!workshop.problem().empty()) {
        return failed(workshop.problem());
    }
    task.setTotal(measureFiles(uris, task).size);
    const fs::path made = workshop.path() / "made.zip";
    {
        Packer packer(made, task);
        const bool isWhole = std::ranges::all_of(paths, [&](const fs::path &path) {
            return packer.add(path, path.filename().string());
        });
        if (!isWhole) {
            return failed(packer.problem());
        }
        if (const std::string problem = packer.finish(); !problem.empty()) {
            return failed(problem);
        }
    }
    const std::string name = paths.size() == 1 ? paths.front().filename().string() : tr("Archive");
    return settleFile(uriOnDisk(made), uriOnDisk(folder), name + ".zip");
}

FileOutcome extractArchive(const std::string &uri, const std::string &password, FileTask &task) {
    const NamesOfUnicode names;
    std::error_code error;
    // The real one, since no shortcut is followed on the way.
    const fs::path path = pathOnDisk(uri);
    const fs::path folder = path.empty() ? path : fs::canonical(path.parent_path(), error);
    if (folder.empty()) {
        return failed(error ? error.message() : tr(notOnDisk));
    }
    std::string problem;
    const Archive source = openArchive(path, password, problem);
    if (!source) {
        return failed(problem);
    }
    task.setTotal(fs::file_size(path, error));
    const Workshop workshop(folder);
    if (!workshop.problem().empty()) {
        return failed(workshop.problem());
    }
    // One more, with the rights of any other folder.
    const fs::path inside = workshop.path() / "inside";
    if (!fs::create_directory(inside, error)) {
        return failed(error.message());
    }
    const std::string stem = stemOf(path);
    if (auto outcome = Unpacker(source.get(), inside, stem, task).run();
        !outcome.problem.empty() || task.isCancelled()) {
        return outcome;
    }
    std::vector<fs::path> all;
    for (const auto &one : fs::directory_iterator(inside, error)) {
        all.push_back(one.path());
    }
    if (all.empty()) {
        return failed(tr("There is nothing in it."));
    }
    return all.size() == 1
               ? settleFile(uriOnDisk(all.front()), uriOnDisk(folder), all.front().filename().string())
               : settleFile(uriOnDisk(inside), uriOnDisk(folder), stem);
}

} // namespace dewmorph
