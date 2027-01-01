//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/Folder.h"
#include "Files/GioFile.h"
#include "Language/Language.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <gio/gdesktopappinfo.h>
#include <sstream>
#include <sys/xattr.h>
#include <tuple>

namespace dewmorph {
namespace {

// One that is larger takes longer to open than to look at its icon.
constexpr uint64_t largestPicture = 64ULL << 20;

constexpr size_t mostComment = 4096;

constexpr const char *attributes =
    "standard::name,standard::display-name,standard::edit-name,standard::type,standard::is-hidden,"
    "standard::is-backup,standard::icon,standard::content-type,standard::size,standard::target-uri,"
    "time::modified,thumbnail::path,access::can-rename,id::filesystem,xattr::xdg.tags";

std::string orderOf(const std::string &name) {
    const std::string folded = taken(g_utf8_casefold(name.c_str(), -1));
    return taken(g_utf8_collate_key_for_filename(folded.c_str(), -1));
}

// In the language of the system, whose list it is.
std::string kindOf(const char *type) {
    const std::string kind = taken(g_content_type_get_description(type));
    if (kind.empty()) {
        return kind;
    }
    const char *rest = g_utf8_next_char(kind.c_str());
    return taken(g_utf8_strup(kind.c_str(), rest - kind.c_str())) + rest;
}

FileEntry entryOf(const File &file, const Info &info) {
    FileEntry entry;
    entry.uri = uriOf(file);
    const std::string target = attribute(info, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI);
    // Of those used lately the list has only shortcuts, and what is done is for the files.
    if (g_file_has_uri_scheme(file.get(), "recent") && !target.empty()) {
        entry.uri = target;
    }
    entry.name = attribute(info, G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME);
    entry.order = orderOf(entry.name);
    entry.isFolder = g_file_info_get_file_type(info.get()) == G_FILE_TYPE_DIRECTORY;
    const auto isSet = [&](const char *name) {
        return g_file_info_has_attribute(info.get(), name) &&
               g_file_info_get_attribute_boolean(info.get(), name);
    };
    entry.isHidden = isSet(G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN) || isSet(G_FILE_ATTRIBUTE_STANDARD_IS_BACKUP);
    entry.canRename = isSet(G_FILE_ATTRIBUTE_ACCESS_CAN_RENAME);
    entry.size = static_cast<uint64_t>(std::max<goffset>(0, g_file_info_get_size(info.get())));
    entry.modified =
        static_cast<int64_t>(g_file_info_get_attribute_uint64(info.get(), G_FILE_ATTRIBUTE_TIME_MODIFIED));
    const char *type = g_file_info_get_content_type(info.get());
    entry.type = type ? type : "";
    entry.kind = type ? kindOf(type) : "";
    entry.disk = attribute(info, G_FILE_ATTRIBUTE_ID_FILESYSTEM);
    std::istringstream tags(attribute(info, tagsAttribute));
    for (std::string tag; std::getline(tags, tag, ',');) {
        if (!tag.empty()) {
            entry.tags.push_back(tag);
        }
    }
    if (GIcon *icon = g_file_info_get_icon(info.get()); icon && G_IS_THEMED_ICON(icon)) {
        for (const char *const *name = g_themed_icon_get_names(G_THEMED_ICON(icon)); *name; ++name) {
            entry.icons.emplace_back(*name);
        }
    }
    if (const char *kept =
            g_file_info_get_attribute_byte_string(info.get(), G_FILE_ATTRIBUTE_THUMBNAIL_PATH)) {
        entry.picture = kept;
    } else if (type && g_content_type_is_a(type, "image/*") && entry.size <= largestPicture) {
        entry.picture = taken(g_file_get_path(target.empty() ? file.get() : fileOf(target).get()));
    }
    return entry;
}

} // namespace

FolderContent readFolder(const std::string &uri) {
    const File folder = fileOf(uri);
    FolderContent content{.uri = uriOf(folder)};
    if (content.uri == trashFolder) {
        content.title = tr("Trash");
    } else if (content.uri == recentFolder) {
        content.title = tr("Recents");
    } else if (
        const Info info(g_file_query_info(
            folder.get(), G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME, G_FILE_QUERY_INFO_NONE, nullptr, nullptr
        ));
        info
    ) {
        content.title = attribute(info, G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME);
    } else {
        content.title = taken(g_file_get_basename(folder.get()));
    }
    if (const File parent(g_file_get_parent(folder.get())); parent) {
        content.parent = uriOf(parent);
    }
    content.disk = diskOf(uri);
    Error error;
    g_autoptr(GFileEnumerator) list =
        g_file_enumerate_children(folder.get(), attributes, G_FILE_QUERY_INFO_NONE, nullptr, &error.error);
    while (list) {
        const Info info(g_file_enumerator_next_file(list, nullptr, &error.error));
        if (!info) {
            break;
        }
        content.entries.push_back(entryOf(File(g_file_enumerator_get_child(list, info.get())), info));
    }
    content.problem = error.text();
    return content;
}

void sortFiles(std::vector<FileEntry> &entries, FileOrder order, bool isAscending) {
    const auto compare = [order](const FileEntry &one, const FileEntry &other) {
        switch (order) {
            case FileOrder::Modified:
                return one.modified < other.modified ? -1 : one.modified > other.modified;
            case FileOrder::Size:
                return one.size < other.size ? -1 : one.size > other.size;
            case FileOrder::Kind:
                return one.kind.compare(other.kind);
            default:
                return one.order.compare(other.order);
        }
    };
    std::ranges::sort(entries, [&](const FileEntry &one, const FileEntry &other) {
        // The size of a folder is not that of what is in it.
        if (order == FileOrder::Size && one.isFolder != other.isFolder) {
            return other.isFolder;
        }
        const int difference = compare(one, other);
        return difference ? (difference < 0) == isAscending
                          : std::tie(one.order, one.uri) < std::tie(other.order, other.uri);
    });
}

std::string openFile(const std::string &uri) {
    Error error;
    g_app_info_launch_default_for_uri(uri.c_str(), nullptr, &error.error);
    return error.text();
}

std::vector<FileProgram> programsFor(const std::string &type) {
    std::vector<FileProgram> programs;
    const auto add = [&](GAppInfo *info) {
        const char *id = g_app_info_get_id(info);
        if (!id || isAmong(programs, id, &FileProgram::id)) {
            return;
        }
        FileProgram program{.id = id, .name = g_app_info_get_name(info)};
        GIcon *icon = g_app_info_get_icon(info);
        if (icon && G_IS_THEMED_ICON(icon)) {
            const char *const *names = g_themed_icon_get_names(G_THEMED_ICON(icon));
            program.icon = names && *names ? *names : "";
        } else if (icon && G_IS_FILE_ICON(icon)) {
            program.icon = taken(g_file_get_path(g_file_icon_get_file(G_FILE_ICON(icon))));
        }
        programs.push_back(std::move(program));
    };
    if (g_autoptr(GAppInfo) usual = g_app_info_get_default_for_type(type.c_str(), FALSE)) {
        add(usual);
    }
    GList *all = g_app_info_get_all_for_type(type.c_str());
    for (const GList *one = all; one; one = one->next) {
        if (g_app_info_should_show(G_APP_INFO(one->data))) {
            add(G_APP_INFO(one->data));
        }
    }
    g_list_free_full(all, g_object_unref);
    return programs;
}

namespace {

std::unique_ptr<GAppInfo, Release> programOf(const std::string &id) {
    return std::unique_ptr<GAppInfo, Release>(
        reinterpret_cast<GAppInfo *>(g_desktop_app_info_new(id.c_str()))
    );
}

constexpr const char *noProgram = "The application is not there any longer.";

} // namespace

std::string openFilesWith(const std::vector<std::string> &uris, const std::string &id) {
    const auto program = programOf(id);
    if (!program) {
        return tr(noProgram);
    }
    GList *all = nullptr;
    for (const std::string &uri : uris) {
        all = g_list_append(all, const_cast<char *>(uri.c_str()));
    }
    Error error;
    g_app_info_launch_uris(program.get(), all, nullptr, &error.error);
    g_list_free(all);
    return error.text();
}

std::string setUsualProgram(const std::string &type, const std::string &id) {
    const auto program = programOf(id);
    Error error;
    if (program) {
        g_app_info_set_as_default_for_type(program.get(), type.c_str(), &error.error);
    }
    return program ? error.text() : tr(noProgram);
}

std::string foldedText(const std::string &text) {
    // An accent is a letter of its own after this, after the one that it is on.
    g_autofree char *parts = g_utf8_normalize(text.c_str(), -1, G_NORMALIZE_DEFAULT);
    if (!parts) {
        return text;
    }
    std::string plain;
    for (const char *letter = parts; *letter; letter = g_utf8_next_char(letter)) {
        if (!g_unichar_ismark(g_utf8_get_char(letter))) {
            plain.append(letter, g_utf8_next_char(letter));
        }
    }
    return taken(g_utf8_casefold(plain.c_str(), -1));
}

void searchFiles(
    const FileQuery &query, const FileTask &task, const std::function<void(std::vector<FileEntry>)> &found
) {
    // shortcut: it walks the disk each time, which with a cold disk takes seconds in a home of a million
    // files; ask an index of the system once that is missed.
    constexpr size_t mostFound = 2000;
    constexpr std::chrono::milliseconds pause{120};
    // They are not files, and have no end.
    constexpr std::array virtualFolders{"file:///proc", "file:///sys", "file:///dev", "file:///run"};
    const std::string text = foldedText(query.text);
    std::deque<std::string> folders{query.folder};
    std::vector<FileEntry> entries;
    size_t count = 0;
    auto told = std::chrono::steady_clock::now();
    const auto tell = [&] {
        if (!entries.empty() && !task.isCancelled()) {
            found(std::exchange(entries, {}));
        }
        told = std::chrono::steady_clock::now();
    };
    while (!folders.empty() && count < mostFound && !task.isCancelled()) {
        const File folder = fileOf(folders.front());
        folders.pop_front();
        // The names are enough for most of them.
        g_autoptr(GFileEnumerator) list = g_file_enumerate_children(
            folder.get(),
            query.tag.empty() ? "standard::name,standard::display-name,standard::type,standard::is-hidden"
                              : "standard::name,standard::type,standard::is-hidden,xattr::xdg.tags",
            G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS,
            task.cancellable(),
            nullptr
        );
        while (list && count < mostFound) {
            const Info info(g_file_enumerator_next_file(list, task.cancellable(), nullptr));
            if (!info) {
                break;
            }
            if (g_file_info_get_is_hidden(info.get()) && !query.includesHidden) {
                continue;
            }
            const File file(g_file_enumerator_get_child(list, info.get()));
            if (g_file_info_get_file_type(info.get()) == G_FILE_TYPE_DIRECTORY) {
                if (auto uri = uriOf(file); !isAmong(virtualFolders, uri)) {
                    folders.push_back(std::move(uri));
                }
            }
            const bool isIt =
                query.tag.empty()
                    ? foldedText(attribute(info, G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME)).find(text) !=
                          std::string::npos
                    : ("," + attribute(info, tagsAttribute) + ",").find("," + query.tag + ",") !=
                          std::string::npos;
            if (isIt) {
                const Info whole(
                    g_file_query_info(file.get(), attributes, G_FILE_QUERY_INFO_NONE, nullptr, nullptr)
                );
                if (whole) {
                    entries.push_back(entryOf(file, whole));
                    ++count;
                }
            }
            if (std::chrono::steady_clock::now() - told > pause) {
                tell();
            }
        }
    }
    tell();
}

FileDetails readDetails(const std::string &uri) {
    const File file = fileOf(uri);
    Error error;
    const Info info(g_file_query_info(
        file.get(),
        (std::string(attributes) +
         ",time::created,time::access,unix::mode,owner::user,owner::group,access::can-read,access::can-write,"
         "standard::allocated-size")
            .c_str(),
        G_FILE_QUERY_INFO_NONE,
        nullptr,
        &error.error
    ));
    if (!info) {
        return {.problem = error.text()};
    }
    FileDetails details{.entry = entryOf(file, info)};
    if (const File parent(g_file_get_parent(file.get())); parent) {
        details.place = taken(g_file_get_parse_name(parent.get()));
    }
    const auto time = [&](const char *name) {
        return static_cast<int64_t>(g_file_info_get_attribute_uint64(info.get(), name));
    };
    details.created = time(G_FILE_ATTRIBUTE_TIME_CREATED);
    details.opened = time(G_FILE_ATTRIBUTE_TIME_ACCESS);
    if (g_file_info_has_attribute(info.get(), G_FILE_ATTRIBUTE_UNIX_MODE)) {
        const uint32_t mode = g_file_info_get_attribute_uint32(info.get(), G_FILE_ATTRIBUTE_UNIX_MODE);
        const auto access = [&](int shift) {
            const uint32_t bits = mode >> shift & 7;
            return (bits & 6) == 6 ? tr("Read & Write")
                   : bits & 4      ? tr("Read only")
                   : bits & 2      ? tr("Write only")
                                   : tr("No Access");
        };
        details.access = {
            {attribute(info, G_FILE_ATTRIBUTE_OWNER_USER), access(6)},
            {attribute(info, G_FILE_ATTRIBUTE_OWNER_GROUP), access(3)},
            {"everyone", access(0)}
        };
    }
    details.room = g_file_info_get_attribute_uint64(info.get(), G_FILE_ATTRIBUTE_STANDARD_ALLOCATED_SIZE);
    const auto can = [&](const char *name) {
        return !g_file_info_has_attribute(info.get(), name) ||
               g_file_info_get_attribute_boolean(info.get(), name);
    };
    details.canRead = can(G_FILE_ATTRIBUTE_ACCESS_CAN_READ);
    details.canWrite = can(G_FILE_ATTRIBUTE_ACCESS_CAN_WRITE);
    if (const std::string path = taken(g_file_get_path(file.get())); !path.empty()) {
        std::string comment(mostComment, '\0');
        const ssize_t size = getxattr(path.c_str(), commentAttribute, comment.data(), comment.size());
        comment.resize(static_cast<size_t>(std::max<ssize_t>(0, size)));
        if (g_utf8_validate(comment.data(), static_cast<gssize>(comment.size()), nullptr)) {
            details.comment = std::move(comment);
        }
    }
    return details;
}

std::string readText(const std::string &uri, size_t most) {
    const File file = fileOf(uri);
    g_autoptr(GFileInputStream) stream = g_file_read(file.get(), nullptr, nullptr);
    std::string text(most, '\0');
    gsize size = 0;
    if (!stream ||
        !g_input_stream_read_all(G_INPUT_STREAM(stream), text.data(), text.size(), &size, nullptr, nullptr)) {
        return "";
    }
    text.resize(size);
    const char *end = nullptr;
    if (!g_utf8_validate(text.data(), static_cast<gssize>(size), &end)) {
        // A letter that is cut at the end is not something else than text.
        if (size - static_cast<size_t>(end - text.data()) >= 4 || size < most) {
            return "";
        }
        text.resize(static_cast<size_t>(end - text.data()));
    }
    return text;
}

std::string diskOf(const std::string &uri) {
    const Info info(g_file_query_info(
        fileOf(uri).get(),
        G_FILE_ATTRIBUTE_ID_FILESYSTEM,
        G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS,
        nullptr,
        nullptr
    ));
    return info ? attribute(info, G_FILE_ATTRIBUTE_ID_FILESYSTEM) : "";
}

std::vector<FolderPlace> usualFolders() {
    const auto uri = [](const char *path) { return uriOf(File(g_file_new_for_path(path))); };
    // As they are called on the disk, which is in the language of the user.
    const auto name = [](const char *path) { return taken(g_path_get_basename(path)); };
    std::vector<FolderPlace> places{{name(g_get_home_dir()), "house", uri(g_get_home_dir())}};

    struct Usual {
        GUserDirectory folder;
        const char *symbol;
    };

    for (const auto &[folder, symbol] :
         {Usual{G_USER_DIRECTORY_DESKTOP, "menubar.dock.rectangle"},
          Usual{G_USER_DIRECTORY_DOCUMENTS, "doc"},
          Usual{G_USER_DIRECTORY_DOWNLOAD, "arrow.down.circle"},
          Usual{G_USER_DIRECTORY_PICTURES, "photo"},
          Usual{G_USER_DIRECTORY_MUSIC, "music.note"},
          Usual{G_USER_DIRECTORY_VIDEOS, "video.fill"}}) {
        const char *path = g_get_user_special_dir(folder);
        // One that the user does not want is that of all their things.
        if (path && !g_str_equal(path, g_get_home_dir()) && g_file_test(path, G_FILE_TEST_IS_DIR)) {
            places.push_back({name(path), symbol, uri(path)});
        }
    }
    for (FolderPlace &place : places) {
        place.disk = diskOf(place.uri);
    }
    return places;
}

std::vector<FolderPlace> pathOf(const std::string &uri) {
    std::vector<FolderPlace> path;
    const std::string home = uriOf(File(g_file_new_for_path(g_get_home_dir())));
    for (File file = fileOf(uri); file; file = File(g_file_get_parent(file.get()))) {
        const std::string address = uriOf(file);
        path.push_back(
            {taken(g_filename_display_name(taken(g_file_get_basename(file.get())).c_str())),
             address == home ? "house.fill" : "folder.fill",
             address}
        );
    }
    std::ranges::reverse(path);
    FolderPlace &first = path.front();
    if (first.uri == trashFolder) {
        first.title = tr("Trash");
        first.symbol = "trash.fill";
    } else if (first.uri == recentFolder) {
        first.title = tr("Recents");
        first.symbol = "clock";
    } else if (first.uri == "file:///") {
        first.title = tr("Computer");
        first.symbol = "laptopcomputer";
    }
    return path;
}

std::string pathText(const std::string &uri) {
    return taken(g_file_get_parse_name(fileOf(uri).get()));
}

FoundPlace findPlace(const std::string &text, const std::string &folder) {
    const size_t first = text.find_first_not_of(" \t\n");
    if (first == std::string::npos) {
        return {folder, "", ""};
    }
    const std::string name = text.substr(first, text.find_last_not_of(" \t\n") - first + 1);
    const bool isWhole = name.front() == '/' || name.front() == '~' || name.find("://") != std::string::npos;
    const File place(
        isWhole ? g_file_parse_name(name.c_str())
                : g_file_resolve_relative_path(fileOf(folder).get(), name.c_str())
    );
    Error error;
    const Info info(g_file_query_info(
        place.get(), G_FILE_ATTRIBUTE_STANDARD_TYPE, G_FILE_QUERY_INFO_NONE, nullptr, &error.error
    ));
    if (!info) {
        return {"", "", error.text()};
    }
    const File parent(g_file_get_parent(place.get()));
    if (g_file_info_get_file_type(info.get()) == G_FILE_TYPE_DIRECTORY || !parent) {
        return {uriOf(place), "", ""};
    }
    return {uriOf(parent), uriOf(place), ""};
}

std::string FileClip::text() const {
    std::string text = isCut ? "cut" : "copy";
    for (const std::string &uri : uris) {
        text += "\n" + uri;
    }
    return text;
}

FileClip FileClip::parse(const std::string &text) {
    FileClip clip;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\0')) {
            line.pop_back();
        }
        if (line == "cut" && clip.uris.empty()) {
            clip.isCut = true;
        } else if (g_uri_is_valid(line.c_str(), G_URI_FLAGS_NONE, nullptr)) {
            clip.uris.push_back(line);
        }
    }
    return clip;
}

std::string dateText(int64_t date, int64_t now) {
    g_autoptr(GDateTime) then = g_date_time_new_from_unix_local(date);
    g_autoptr(GDateTime) today = g_date_time_new_from_unix_local(now);
    if (date <= 0 || !then || !today) {
        return "--";
    }
    g_autoptr(GDateTime) yesterday = g_date_time_add_days(today, -1);
    const auto isOn = [&](GDateTime *day) {
        return g_date_time_get_year(then) == g_date_time_get_year(day) &&
               g_date_time_get_day_of_year(then) == g_date_time_get_day_of_year(day);
    };
    // In the words of the shell, which may not be those of the system.
    const std::string usual =
        "%-d " + morphglass::CalendarLocale::current().shortMonths.at(g_date_time_get_month(then) - 1) +
        " %Y, %H:%M";
    return taken(g_date_time_format(
        then,
        isOn(today)       ? tr("Today, %H:%M")
        : isOn(yesterday) ? tr("Yesterday, %H:%M")
                          : usual.c_str()
    ));
}

} // namespace dewmorph
