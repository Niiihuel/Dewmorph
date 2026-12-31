//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Editor/TextFile.h"
#include "Language/Language.h"
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <gio/gio.h>
#include <sys/file.h>
#include <unistd.h>
#include <utility>

namespace dewmorph {
namespace {

using Encoding = TextForm::Encoding;

// shortcut: a text is laid out whole as it is opened, which takes a second for each 1.5 MB; lay out only what
// is seen of it when larger ones have to be opened.
constexpr goffset largest = 8 << 20;

constexpr std::string_view mark = "\xEF\xBB\xBF";

std::string messageOf(const GError *error) {
    return error ? error->message : "";
}

std::optional<std::string> converted(std::string_view text, const char *to, const char *from) {
    gsize size = 0;
    g_autofree char *made =
        g_convert(text.data(), static_cast<gssize>(text.size()), to, from, nullptr, &size, nullptr);
    return made ? std::optional(std::string(made, size)) : std::nullopt;
}

bool isUTF8(std::string_view text) {
    return g_utf8_validate_len(text.data(), text.size(), nullptr);
}

void replaceAll(std::string &text, std::string_view from, std::string_view to) {
    std::string made;
    size_t start = 0;
    for (size_t at; (at = text.find(from, start)) != std::string::npos; start = at + from.size()) {
        made.append(text, start, at - start).append(to);
    }
    if (start > 0) {
        text = made.append(text, start);
    }
}

} // namespace

OpenedText openText(const std::filesystem::path &file) {
    OpenedText opened;
    g_autoptr(GFile) place = g_file_new_for_path(file.c_str());
    g_autoptr(GError) error = nullptr;
    g_autoptr(GFileInfo) info = g_file_query_info(
        place,
        G_FILE_ATTRIBUTE_STANDARD_TYPE "," G_FILE_ATTRIBUTE_STANDARD_SIZE
                                       "," G_FILE_ATTRIBUTE_ACCESS_CAN_WRITE,
        G_FILE_QUERY_INFO_NONE,
        nullptr,
        &error
    );
    if (!info) {
        opened.isMissing = g_error_matches(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND);
        opened.problem = messageOf(error);
        return opened;
    }
    if (g_file_info_get_file_type(info) != G_FILE_TYPE_REGULAR) {
        opened.problem = tr("It is not a file.");
        return opened;
    }
    if (g_file_info_get_size(info) > largest) {
        opened.problem = tr("It is larger than 8 MB.");
        return opened;
    }
    g_autofree char *contents = nullptr;
    g_autofree char *version = nullptr;
    gsize size = 0;
    if (!g_file_load_contents(place, nullptr, &contents, &size, &version, &error)) {
        opened.problem = messageOf(error);
        return opened;
    }
    std::string text(contents, size);
    if (text.starts_with("\xFF\xFE") || text.starts_with("\xFE\xFF")) {
        const bool isLittle = text[0] == '\xFF';
        opened.form.encoding = isLittle ? Encoding::UTF16Little : Encoding::UTF16Big;
        const auto made =
            converted(std::string_view(text).substr(2), "UTF-8", isLittle ? "UTF-16LE" : "UTF-16BE");
        text = made.value_or(std::string(1, '\0'));
    } else if (text.starts_with(mark)) {
        opened.form.encoding = Encoding::UTF8Marked;
        text.erase(0, mark.size());
    }
    if (text.find('\0') != std::string::npos) {
        opened.problem = tr("It is not a text.");
        return opened;
    }
    if (!isUTF8(text)) {
        opened.form.encoding = Encoding::Western;
        const auto made = converted(text, "UTF-8", "WINDOWS-1252");
        if (!made) {
            opened.problem = tr("It is not a text, or its encoding is not known.");
            return opened;
        }
        text = *made;
    }
    // As the first of its lines, and then they are all the same.
    const size_t line = text.find('\n');
    opened.form.hasReturns = line != std::string::npos && line > 0 && text[line - 1] == '\r';
    replaceAll(text, "\r\n", "\n");
    opened.text = std::move(text);
    opened.version = version ? version : "";
    opened.isLocked = !g_file_info_get_attribute_boolean(info, G_FILE_ATTRIBUTE_ACCESS_CAN_WRITE);
    return opened;
}

SavedText saveText(
    const std::filesystem::path &file, const std::string &text, TextForm &form, const std::string &version
) {
    std::string bytes = text;
    if (form.hasReturns) {
        replaceAll(bytes, "\n", "\r\n");
    }
    if (form.encoding == Encoding::Western) {
        if (auto made = converted(bytes, "WINDOWS-1252", "UTF-8")) {
            bytes = std::move(*made);
        } else {
            form.encoding = Encoding::UTF8;
        }
    } else if (form.encoding == Encoding::UTF16Little) {
        bytes = "\xFF\xFE" + converted(bytes, "UTF-16LE", "UTF-8").value_or("");
    } else if (form.encoding == Encoding::UTF16Big) {
        bytes = "\xFE\xFF" + converted(bytes, "UTF-16BE", "UTF-8").value_or("");
    } else if (form.encoding == Encoding::UTF8Marked) {
        bytes.insert(0, mark);
    }
    g_autoptr(GFile) place = g_file_new_for_path(file.c_str());
    g_autoptr(GError) error = nullptr;
    g_autofree char *made = nullptr;
    SavedText saved;
    if (g_file_replace_contents(
            place,
            bytes.data(),
            bytes.size(),
            version.empty() ? nullptr : version.c_str(),
            false,
            G_FILE_CREATE_NONE,
            &made,
            nullptr,
            &error
        )) {
        saved.version = made ? made : "";
    } else {
        saved.isChanged = g_error_matches(error, G_IO_ERROR, G_IO_ERROR_WRONG_ETAG);
        saved.problem = messageOf(error);
    }
    return saved;
}

// MARK: Draft

Draft::~Draft() {
    if (descriptor_ >= 0) {
        close(descriptor_);
    }
}

bool Draft::open(const std::filesystem::path &file, bool isNew) {
    const int descriptor =
        ::open(file.c_str(), O_RDWR | O_CLOEXEC | O_NOFOLLOW | (isNew ? O_CREAT | O_EXCL : 0), 0600);
    // The lock lasts as long as the program, however it ends.
    if (descriptor < 0 || flock(descriptor, LOCK_EX | LOCK_NB) != 0) {
        if (descriptor >= 0) {
            close(descriptor);
        }
        return false;
    }
    descriptor_ = descriptor;
    file_ = file;
    return true;
}

std::optional<std::string> Draft::take() {
    std::error_code problem;
    for (const auto &each : std::filesystem::directory_iterator(folder_, problem)) {
        if (!open(each.path(), false)) {
            continue;
        }
        std::string text;
        char part[4096];
        for (ssize_t count; (count = read(descriptor_, part, sizeof(part))) > 0;) {
            text.append(part, static_cast<size_t>(count));
        }
        if (!text.empty() && isUTF8(text)) {
            return text;
        }
        remove();
    }
    return std::nullopt;
}

bool Draft::write(const std::string &text) {
    if (descriptor_ < 0) {
        std::error_code problem;
        std::filesystem::create_directories(folder_, problem);
        g_autofree char *name = g_uuid_string_random();
        if (!open(folder_ / name, true)) {
            return false;
        }
    }
    size_t written = 0;
    while (written < text.size()) {
        const ssize_t count =
            pwrite(descriptor_, text.data() + written, text.size() - written, static_cast<off_t>(written));
        if (count < 0 && errno != EINTR) {
            return false;
        }
        written += static_cast<size_t>(std::max<ssize_t>(count, 0));
    }
    return ftruncate(descriptor_, static_cast<off_t>(text.size())) == 0 && fsync(descriptor_) == 0;
}

void Draft::remove() {
    if (descriptor_ >= 0) {
        unlink(file_.c_str());
        close(std::exchange(descriptor_, -1));
    }
}

} // namespace dewmorph
