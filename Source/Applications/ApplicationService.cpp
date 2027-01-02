//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Applications/ApplicationService.h"
#include "Applications/ApplicationIcon.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include <algorithm>
#include <cstdio>
#include <gio/gdesktopappinfo.h>
#include <ranges>

namespace dewmorph {
namespace {
using morphglass::Image;

// Sharp at twice their size.
// As large as the ones over the whole screen, with two for each point.
constexpr int iconPixels = 160;
constexpr const char *recentName = "RecentApplications";

// The first one that an entry has tells what it is for.
constexpr std::pair<std::string_view, ApplicationKind> kinds[]{
    {"Game", ApplicationKind::Games},
    {"Development", ApplicationKind::DeveloperTools},
    {"Settings", ApplicationKind::Utilities},
    {"Graphics", ApplicationKind::Creativity},
    {"AudioVideoEditing", ApplicationKind::Creativity},
    {"Recorder", ApplicationKind::Creativity},
    {"InstantMessaging", ApplicationKind::Social},
    {"Chat", ApplicationKind::Social},
    {"VideoConference", ApplicationKind::Social},
    {"Telephony", ApplicationKind::Social},
    {"Office", ApplicationKind::Productivity},
    {"Email", ApplicationKind::Productivity},
    {"AudioVideo", ApplicationKind::Entertainment},
    {"Audio", ApplicationKind::Entertainment},
    {"Video", ApplicationKind::Entertainment},
    {"Education", ApplicationKind::Reading},
    {"Science", ApplicationKind::Reading},
    {"News", ApplicationKind::Reading},
    {"Utility", ApplicationKind::Utilities},
    {"System", ApplicationKind::Utilities},
    {"Network", ApplicationKind::Utilities}
};

std::vector<std::string> split(const std::string &text) {
    std::vector<std::string> parts;
    for (const auto part : text | std::views::split(';')) {
        if (!part.empty()) {
            parts.emplace_back(part.begin(), part.end());
        }
    }
    return parts;
}

std::string text(const char *value) {
    return value ? value : "";
}

std::string value(GDesktopAppInfo *entry, const char *key) {
    g_autofree char *value = g_desktop_app_info_get_string(entry, key);
    return text(value);
}

// The same for capital letters and accents, for the order.
std::string plain(const std::string &name) {
    g_autofree char *letters = g_str_to_ascii(name.c_str(), nullptr);
    g_autofree char *small = g_ascii_strdown(letters, -1);
    return small;
}

std::string folded(const std::string &text) {
    g_autofree char *result = g_utf8_casefold(text.c_str(), -1);
    return result;
}

// Those that the menus show, for as long as `visit` runs.
template <typename Visit> void forEachEntry(const Visit &visit) {
    GList *all = g_app_info_get_all();
    for (GList *each = all; each; each = each->next) {
        auto *info = G_APP_INFO(each->data);
        if (G_IS_DESKTOP_APP_INFO(info) && g_app_info_get_id(info) && g_app_info_should_show(info)) {
            visit(G_DESKTOP_APP_INFO(info));
        }
    }
    g_list_free_full(all, g_object_unref);
}

// What opens it. One for a terminal goes in one: GLib only knows a few by their names.
// shortcut: the first one that says that it is a terminal, with the `-e` that nearly all of them take; follow
// xdg-terminal-exec when that is installed.
GAppInfo *launcherOf(GDesktopAppInfo *entry) {
    if (!g_desktop_app_info_get_boolean(entry, "Terminal")) {
        return G_APP_INFO(g_object_ref(entry));
    }
    std::string id;
    std::string program;
    forEachEntry([&](GDesktopAppInfo *other) {
        const std::string own = g_app_info_get_id(G_APP_INFO(other));
        const auto categories = split(text(g_desktop_app_info_get_categories(other)));
        if (std::ranges::find(categories, "TerminalEmulator") != categories.end() &&
            !g_desktop_app_info_get_boolean(other, "Terminal") && (id.empty() || own < id)) {
            id = own;
            program = text(g_app_info_get_executable(G_APP_INFO(other)));
        }
    });
    if (program.empty()) {
        return G_APP_INFO(g_object_ref(entry));
    }
    const std::string command = program + " -e " + text(g_app_info_get_commandline(G_APP_INFO(entry)));
    return g_app_info_create_from_commandline(
        command.c_str(), g_app_info_get_name(G_APP_INFO(entry)), G_APP_INFO_CREATE_NONE, nullptr
    );
}

} // namespace

const char *kindName(ApplicationKind kind) {
    static constexpr const char *names[]{
        "Utilities",
        "Productivity",
        "Developer Tools",
        "Creativity",
        "Social",
        "Entertainment",
        "Games",
        "Reading",
        "Other"
    };
    static_assert(std::size(names) == applicationKinds);
    return tr(names[static_cast<size_t>(kind)]);
}

ApplicationKind kindOf(const std::string &categories) {
    const auto all = split(categories);
    const auto known = std::ranges::find_if(kinds, [&](const auto &each) {
        return std::ranges::find(all, each.first) != all.end();
    });
    return known == std::end(kinds) ? ApplicationKind::Other : known->second;
}

std::optional<size_t> applicationOf(const std::vector<Application> &all, const std::string &identifier) {
    if (identifier.empty()) {
        return std::nullopt;
    }
    const auto stem = [](const Application &each) { return each.id.substr(0, each.id.rfind(".desktop")); };
    const auto find = [&](const auto &nameOf) -> std::optional<size_t> {
        const auto found = std::ranges::find_if(all, [&](const Application &each) {
            return g_ascii_strcasecmp(nameOf(each).c_str(), identifier.c_str()) == 0;
        });
        return found == all.end() ? std::nullopt : std::optional<size_t>(found - all.begin());
    };
    // The surest first: some only say the end of their name.
    auto found = find(stem);
    found = found ? found : find([](const Application &each) { return each.windowClass; });
    found = found ? found : find([&](const Application &each) {
        const std::string name = stem(each);
        return name.substr(name.rfind('.') + 1);
    });
    return found ? found : find([](const Application &each) { return each.name; });
}

std::vector<size_t> findApplications(
    const std::vector<Application> &all, const std::string &text, std::optional<ApplicationKind> kind
) {
    const std::string wanted = folded(text);
    const bool isAll = wanted.find_first_not_of(' ') == std::string::npos;
    std::vector<std::pair<int, size_t>> found;
    for (size_t index = 0; index < all.size(); ++index) {
        const Application &each = all[index];
        if (kind && each.kind != *kind) {
            continue;
        }
        const std::string name = folded(each.name);
        const bool isFound = isAll || name.starts_with(wanted);
        // GLib's goes by the beginnings of the words, with accents or without them.
        const int rank = isFound                                                      ? 0
                         : g_str_match_string(text.c_str(), each.name.c_str(), true)  ? 1
                         : name.find(wanted) != std::string::npos                     ? 2
                         : g_str_match_string(text.c_str(), each.words.c_str(), true) ? 3
                                                                                      : 4;
        if (rank < 4) {
            found.emplace_back(rank, index);
        }
    }
    std::ranges::sort(found);
    std::vector<size_t> places;
    for (const auto &[rank, index] : found) {
        places.push_back(index);
    }
    return places;
}

std::optional<std::string> restOfName(const std::string &name, const std::string &text) {
    if (!folded(name).starts_with(folded(text))) {
        return std::nullopt;
    }
    const glong typed = std::min(g_utf8_strlen(text.c_str(), -1), g_utf8_strlen(name.c_str(), -1));
    return g_utf8_offset_to_pointer(name.c_str(), typed);
}

void keepRecent(const std::vector<std::string> &ids, const std::filesystem::path &folder) {
    std::string all;
    for (const std::string &id : ids) {
        all += id + ";";
    }
    keep({}, folder, {{recentName, all}});
}

std::vector<std::string> keptRecent(const std::filesystem::path &folder) {
    return split(keptText(recentName, folder));
}

std::shared_ptr<const Image> Application::menuIcon() const {
    if (icon || iconName.empty()) {
        return icon;
    }
    const auto picture = fitted(themeIcon(iconName, "", iconPixels), iconPixels);
    if (!picture) {
        return nullptr;
    }
    const auto size = picture->pixelSize();
    return Image::fromSource(picture->source(), std::max(size.width, size.height) / iconSide);
}

std::vector<Application> installedApplications(ApplicationIcons icons) {
    std::vector<Application> all;
    forEachEntry([&](GDesktopAppInfo *entry) {
        auto *info = G_APP_INFO(entry);
        std::string id = g_app_info_get_id(info);
        // By its name in English too, and by that of its program, which many entries have for theirs.
        std::string words = value(entry, "Name") + " " + text(g_desktop_app_info_get_generic_name(entry)) +
                            " " + id.substr(0, id.rfind(".desktop"));
        const char *const *keywords = g_desktop_app_info_get_keywords(entry);
        for (; keywords && *keywords; ++keywords) {
            words += std::string(" ") + *keywords;
        }
        all.push_back(
            {.id = std::move(id),
             .name = g_app_info_get_name(info),
             .words = std::move(words),
             .kind = kindOf(text(g_desktop_app_info_get_categories(entry))),
             .iconName = value(entry, "Icon"),
             .windowClass = value(entry, "StartupWMClass")}
        );
        if (icons == ApplicationIcons::Load) {
            all.back().icon = all.back().menuIcon();
        }
    });
    std::ranges::sort(all, {}, [](const Application &each) { return std::pair(plain(each.name), each.id); });
    return all;
}

ApplicationService::ApplicationService(Handler changed, ApplicationIcons icons)
    : handler_(std::make_shared<Handler>(std::move(changed))), icons_(icons) {
    loop_.start(
        [this] {
            // It is of this thread, and lives until the end of it.
            const auto changed = +[](GAppInfoMonitor *, ApplicationService *self) { self->read(); };
            g_signal_connect(g_app_info_monitor_get(), "changed", G_CALLBACK(changed), this);
            read();
            return true;
        },
        [this] {
            GAppInfoMonitor *monitor = g_app_info_monitor_get();
            g_signal_handlers_disconnect_by_data(monitor, this);
            g_object_unref(monitor);
            g_object_unref(monitor);
        }
    );
}

ApplicationService::~ApplicationService() {
    loop_.stop();
}

void ApplicationService::read() const {
    performOnMainThread([handler = std::weak_ptr(handler_), all = installedApplications(icons_)] {
        if (const auto changed = handler.lock()) {
            (*changed)(all);
        }
    });
}

void ApplicationService::open(const std::string &id) {
    loop_.perform([id] {
        g_autoptr(GDesktopAppInfo) entry = g_desktop_app_info_new(id.c_str());
        g_autoptr(GAppInfo) launcher = entry ? launcherOf(entry) : nullptr;
        g_autoptr(GAppLaunchContext) context = g_app_launch_context_new();
        // The graphics card that the shell is told to draw with is not for the others.
        g_app_launch_context_unsetenv(context, "VK_DRIVER_FILES");
        g_autoptr(GError) error = nullptr;
        if (!launcher || !g_app_info_launch(launcher, nullptr, context, &error)) {
            std::fprintf(
                stderr, "Dewmorph: %s does not open: %s\n", id.c_str(), error ? error->message : "it is gone"
            );
        }
    });
}

} // namespace dewmorph
