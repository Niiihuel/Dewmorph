//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Appearance/AppearanceService.h"
#include <algorithm>
#include <filesystem>
#include <utility>

namespace dewmorph {
namespace {

constexpr const char *schemeKey = "color-scheme";
constexpr const char *themeKey = "gtk-theme";
constexpr const char *darkScheme = "prefer-dark";

// GNOME's, which the portal gives to the programs of every desktop. Null where they are not installed: to ask
// for them would end the program.
GSettings *desktopSettings(const char *name = "org.gnome.desktop.interface", const char *key = schemeKey) {
    GSettingsSchemaSource *source = g_settings_schema_source_get_default();
    GSettingsSchema *schema = source ? g_settings_schema_source_lookup(source, name, true) : nullptr;
    if (!schema) {
        return nullptr;
    }
    const bool isKnown = g_settings_schema_has_key(schema, key);
    g_settings_schema_unref(schema);
    return isKnown ? g_settings_new(name) : nullptr;
}

std::string text(GSettings *settings, const char *key) {
    g_autofree char *value = g_settings_get_string(settings, key);
    return value;
}

constexpr const char *lightKey = "picture-uri";
constexpr const char *darkKey = "picture-uri-dark";

// Where the wallpaper of now is, for who has them to let go. Null where they are not installed.
std::pair<GSettings *, const char *> wallpaperSetting() {
    g_autoptr(GSettings) looks = desktopSettings();
    const bool isDark = looks && text(looks, schemeKey) == darkScheme;
    return {desktopSettings("org.gnome.desktop.background", darkKey), isDark ? darkKey : lightKey};
}

} // namespace

std::string iconThemeName() {
    g_autoptr(GSettings) settings = desktopSettings();
    return settings ? text(settings, "icon-theme") : "";
}

std::filesystem::path wallpaper() {
    const auto [settings, key] = wallpaperSetting();
    if (!settings) {
        return {};
    }
    const std::string address = text(settings, key);
    g_object_unref(settings);
    g_autofree char *path = g_filename_from_uri(address.c_str(), nullptr, nullptr);
    return path ? path : "";
}

std::filesystem::path chosenWallpaper() {
    const auto [settings, key] = wallpaperSetting();
    if (!settings) {
        return {};
    }
    g_autoptr(GVariant) chosen = g_settings_get_user_value(settings, key);
    g_object_unref(settings);
    return chosen ? wallpaper() : "";
}

void chooseWallpaper(const std::filesystem::path &file) {
    const auto [settings, key] = wallpaperSetting();
    if (!settings) {
        return;
    }
    g_autofree char *address = g_filename_to_uri(file.c_str(), nullptr, nullptr);
    for (const char *each : {lightKey, darkKey}) {
        g_settings_set_string(settings, each, address);
    }
    g_object_unref(settings);
    g_settings_sync();
}

std::string themeFor(bool isDark, const std::string &theme, const std::vector<std::string> &folders) {
    const std::string ending = "-dark";
    std::string other = theme;
    if (isDark && !theme.ends_with(ending)) {
        other += ending;
    } else if (!isDark && theme.ends_with(ending)) {
        other.resize(theme.size() - ending.size());
    }
    std::error_code error;
    const bool isInstalled = std::ranges::any_of(folders, [&](const std::filesystem::path &folder) {
        return std::filesystem::is_directory(folder / other, error);
    });
    return isInstalled ? other : theme;
}

void AppearanceService::open(GDBusConnection *) {
    settings_ = desktopSettings();
    if (settings_) {
        const auto changed = +[](GSettings *, const char *, AppearanceService *self) { self->read(); };
        g_signal_connect(settings_, "changed::color-scheme", G_CALLBACK(changed), this);
    }
    read();
}

void AppearanceService::close() {
    if (settings_) {
        g_signal_handlers_disconnect_by_data(settings_, this);
        g_object_unref(std::exchange(settings_, nullptr));
    }
    read();
}

void AppearanceService::read() {
    const auto isDark = settings_ ? std::optional(text(settings_, schemeKey) == darkScheme) : std::nullopt;
    if (isDark != isDark_) {
        isDark_ = isDark;
        performOnMainThread([handler = handler_, isDark] { (*handler)(isDark); });
    }
}

void AppearanceService::setDark(bool isDark) {
    perform([this, isDark] {
        if (!settings_) {
            return;
        }
        std::vector<std::string> folders{
            std::string(g_get_home_dir()) + "/.themes", std::string(g_get_user_data_dir()) + "/themes"
        };
        for (const char *const *folder = g_get_system_data_dirs(); *folder; ++folder) {
            folders.push_back(std::string(*folder) + "/themes");
        }
        const std::string theme = text(settings_, themeKey);
        const std::string other = themeFor(isDark, theme, folders);
        if (other != theme) {
            g_settings_set_string(settings_, themeKey, other.c_str());
        }
        g_settings_set_string(settings_, schemeKey, isDark ? darkScheme : "prefer-light");
    });
}

} // namespace dewmorph
