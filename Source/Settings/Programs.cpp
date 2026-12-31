//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/Programs.h"
#include "Applications/ApplicationIcon.h"
#include "Language/Language.h"
#include <algorithm>
#include <gio/gdesktopappinfo.h>
#include <gio/gio.h>
#include <map>
#include <optional>

namespace dewmorph {
namespace {
namespace fs = std::filesystem;

struct Kind {
    const char *title;
    // The first one is what it is known by.
    std::vector<const char *> types;
    // And all of these that the program opens.
    const char *family = nullptr;
};

const std::vector<Kind> &allKinds() {
    static const std::vector<Kind> kinds{
        {tr("Web Browser"),
         {"x-scheme-handler/https", "x-scheme-handler/http", "text/html", "application/xhtml+xml"}},
        {tr("Mail"), {"x-scheme-handler/mailto"}},
        {tr("Folders"), {"inode/directory"}},
        {tr("Pictures"), {"image/png"}, "image/"},
        {tr("Videos"), {"video/mp4"}, "video/"},
        {tr("Music"), {"audio/mpeg"}, "audio/"},
        {tr("PDF Documents"), {"application/pdf"}},
        {tr("Text"), {"text/plain"}}
    };
    return kinds;
}

std::shared_ptr<const morphglass::Image> iconOf(GAppInfo *program) {
    GIcon *icon = g_app_info_get_icon(program);
    g_autofree char *name = icon ? g_icon_to_string(icon) : nullptr;
    const char *id = g_app_info_get_id(program);
    return applicationIcon({name ? name : "", id ? id : ""});
}

constexpr const char *group = G_KEY_FILE_DESKTOP_GROUP;

using Entry = std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)>;

Entry readEntry(const fs::path &file) {
    Entry entry(g_key_file_new(), g_key_file_unref);
    const auto flags = static_cast<GKeyFileFlags>(G_KEY_FILE_KEEP_COMMENTS | G_KEY_FILE_KEEP_TRANSLATIONS);
    if (!g_key_file_load_from_file(entry.get(), file.c_str(), flags, nullptr)) {
        entry.reset();
    }
    return entry;
}

bool isTrue(const Entry &entry, const char *key) {
    return g_key_file_get_boolean(entry.get(), group, key, nullptr) != 0;
}

// Whether it is for the desktop that this runs in, and for a person to see.
bool isShown(const Entry &entry) {
    if (isTrue(entry, "NoDisplay") || !g_key_file_has_group(entry.get(), group)) {
        return false;
    }
    const char *desktop = g_getenv("XDG_CURRENT_DESKTOP");
    g_auto(GStrv) now = g_strsplit(desktop ? desktop : "", ":", -1);
    const auto names = [&](const char *key) -> std::optional<bool> {
        g_auto(GStrv) list = g_key_file_get_string_list(entry.get(), group, key, nullptr, nullptr);
        if (!list) {
            return std::nullopt;
        }
        for (char **each = now; *each; ++each) {
            if (g_strv_contains(list, *each)) {
                return true;
            }
        }
        return false;
    };
    return names("OnlyShowIn").value_or(true) && !names("NotShowIn").value_or(false);
}

fs::path ownFolder() {
    return fs::path(g_get_user_config_dir()) / "autostart";
}

std::vector<fs::path> systemFolders() {
    std::vector<fs::path> folders;
    for (const char *const *each = g_get_system_config_dirs(); *each; ++each) {
        folders.push_back(fs::path(*each) / "autostart");
    }
    return folders;
}

// The file of the user first, and those of the system in their order.
std::vector<fs::path>
filesOf(const std::string &id, const fs::path &own, const std::vector<fs::path> &system) {
    std::vector<fs::path> files{own / id};
    for (const fs::path &folder : system) {
        files.push_back(folder / id);
    }
    std::error_code error;
    std::erase_if(files, [&](const fs::path &file) { return !fs::is_regular_file(file, error); });
    return files;
}

bool keepOwn(const Entry &entry, const std::string &id, const fs::path &own) {
    std::error_code error;
    fs::create_directories(own, error);
    return !error && g_key_file_save_to_file(entry.get(), (own / id).c_str(), nullptr);
}

} // namespace

std::vector<DefaultProgram> defaultPrograms() {
    std::vector<DefaultProgram> programs;
    for (const Kind &kind : allKinds()) {
        DefaultProgram program{.title = kind.title};
        g_autoptr(GAppInfo) chosen = g_app_info_get_default_for_type(kind.types.front(), false);
        GList *all = g_app_info_get_recommended_for_type(kind.types.front());
        for (GList *each = all; each; each = each->next) {
            auto *info = G_APP_INFO(each->data);
            const char *id = g_app_info_get_id(info);
            if (!id || !g_app_info_should_show(info)) {
                continue;
            }
            std::string name = g_app_info_get_display_name(info);
            // They are told apart by their names in the menu.
            if (std::ranges::find(program.names, name) != program.names.end()) {
                name += std::string(" (") + id + ")";
            }
            if (chosen && g_app_info_equal(chosen, info)) {
                program.chosen = name;
                program.icon = iconOf(info);
            }
            program.ids.emplace_back(id);
            program.names.push_back(std::move(name));
        }
        g_list_free_full(all, g_object_unref);
        if (!program.ids.empty()) {
            programs.push_back(std::move(program));
        }
    }
    return programs;
}

void setDefaultProgram(const std::string &title, const std::string &id) {
    const auto kind = std::ranges::find(allKinds(), title, &Kind::title);
    g_autoptr(GDesktopAppInfo) program = g_desktop_app_info_new(id.c_str());
    if (kind == allKinds().end() || !program) {
        return;
    }
    const char **opened = g_app_info_get_supported_types(G_APP_INFO(program));
    const auto opens = [&](const char *type) { return opened && g_strv_contains(opened, type); };
    std::vector<std::string> types;
    for (const char *type : kind->types) {
        if (type == kind->types.front() || opens(type)) {
            types.emplace_back(type);
        }
    }
    for (const char **each = opened; kind->family && each && *each; ++each) {
        if (g_str_has_prefix(*each, kind->family) && std::ranges::find(types, *each) == types.end()) {
            types.emplace_back(*each);
        }
    }
    for (const std::string &type : types) {
        g_autoptr(GError) error = nullptr;
        if (!g_app_info_set_as_default_for_type(G_APP_INFO(program), type.c_str(), &error)) {
            g_printerr(
                "Dewmorph: %s is not the usual one for %s: %s\n", id.c_str(), type.c_str(), error->message
            );
        }
    }
}

std::vector<LoginItem> loginItems(const fs::path &own, const std::vector<fs::path> &system) {
    std::map<std::string, fs::path> files;
    std::vector<fs::path> folders{own};
    folders.insert(folders.end(), system.begin(), system.end());
    for (const fs::path &folder : folders) {
        std::error_code error;
        for (const auto &each : fs::directory_iterator(folder, error)) {
            if (each.path().extension() == ".desktop") {
                files.try_emplace(each.path().filename(), each.path());
            }
        }
    }
    std::vector<LoginItem> items;
    for (const auto &[id, file] : files) {
        const Entry entry = readEntry(file);
        if (!entry || !isShown(entry)) {
            continue;
        }
        g_autofree char *name =
            g_key_file_get_locale_string(entry.get(), group, G_KEY_FILE_DESKTOP_KEY_NAME, nullptr, nullptr);
        g_autofree char *icon =
            g_key_file_get_string(entry.get(), group, G_KEY_FILE_DESKTOP_KEY_ICON, nullptr);
        items.push_back(
            {.id = id,
             .name = name ? name : file.stem().string(),
             .icon = applicationIcon({icon ? icon : "", file.stem().string()}),
             .isOn = !isTrue(entry, G_KEY_FILE_DESKTOP_KEY_HIDDEN)}
        );
    }
    std::ranges::stable_sort(items, {}, &LoginItem::name);
    return items;
}

std::vector<LoginItem> loginItems() {
    return loginItems(ownFolder(), systemFolders());
}

bool setLoginItem(
    const std::string &id, bool isOn, const fs::path &own, const std::vector<fs::path> &system
) {
    const auto files = filesOf(id, own, system);
    const Entry entry = files.empty() ? Entry(nullptr, g_key_file_unref) : readEntry(files.front());
    if (!entry) {
        return false;
    }
    g_key_file_set_boolean(entry.get(), group, G_KEY_FILE_DESKTOP_KEY_HIDDEN, !isOn);
    return keepOwn(entry, id, own);
}

bool setLoginItem(const std::string &id, bool isOn) {
    return setLoginItem(id, isOn, ownFolder(), systemFolders());
}

bool addLoginItem(const std::string &application) {
    g_autoptr(GDesktopAppInfo) program = g_desktop_app_info_new(application.c_str());
    const char *file = program ? g_desktop_app_info_get_filename(program) : nullptr;
    const Entry entry = file ? readEntry(file) : Entry(nullptr, g_key_file_unref);
    if (!entry) {
        return false;
    }
    // One that was turned off before is on again.
    g_key_file_remove_key(entry.get(), group, G_KEY_FILE_DESKTOP_KEY_HIDDEN, nullptr);
    return keepOwn(entry, application, ownFolder());
}

} // namespace dewmorph
