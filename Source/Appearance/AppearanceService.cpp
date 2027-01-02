//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Appearance/AppearanceService.h"
#include "MorphglassSDLHost.h"
#include "Services/Kept.h"
#include "Status/Clock.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string_view>
#include <utility>

namespace dewmorph {
namespace {

constexpr const char *schemeKey = "color-scheme";
constexpr const char *themeKey = "gtk-theme";
constexpr const char *darkScheme = "prefer-dark";
constexpr const char *accentKey = "accent-color";
constexpr const char *clockKey = "clock-format";
constexpr const char *dateKey = "clock-show-date";
constexpr const char *secondsKey = "clock-show-seconds";
constexpr const char *batteryKey = "show-battery-percentage";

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

// To ask for one that an older desktop does not know would end the program.
bool knows(GSettings *settings, const char *key) {
    GSettingsSchema *schema = nullptr;
    g_object_get(settings, "settings-schema", &schema, nullptr);
    const bool isKnown = g_settings_schema_has_key(schema, key);
    g_settings_schema_unref(schema);
    return isKnown;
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

std::string monospacedFamily() {
    g_autoptr(GSettings) settings = desktopSettings("org.gnome.desktop.interface", "monospace-font-name");
    // With its size at the end.
    const std::string font = settings ? text(settings, "monospace-font-name") : "";
    return font.substr(0, font.find_last_of(' ') == std::string::npos ? 0 : font.find_last_of(' '));
}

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

std::filesystem::path lockedWallpaper(const std::filesystem::path &own) {
    std::error_code error;
    return std::filesystem::is_regular_file(own, error) ? own : wallpaper();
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

std::optional<bool> chosenClock() {
    g_autoptr(GSettings) settings = desktopSettings();
    if (!settings || !knows(settings, clockKey)) {
        return std::nullopt;
    }
    g_autoptr(GVariant) chosen = g_settings_get_user_value(settings, clockKey);
    return chosen ? std::optional(text(settings, clockKey) == "24h") : std::nullopt;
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

void keepToolkitStyle(const std::filesystem::path &source, const std::filesystem::path &target) {
    constexpr std::string_view mark = "/* Dewmorph writes this file whole";
    g_autofree char *wanted = nullptr;
    if (!g_file_get_contents(source.c_str(), &wanted, nullptr, nullptr)) {
        return;
    }
    std::error_code error;
    if (std::filesystem::symlink_status(target, error).type() != std::filesystem::file_type::not_found) {
        g_autofree char *before = nullptr;
        // Also one that cannot be read is of another.
        if (!g_file_get_contents(target.c_str(), &before, nullptr, nullptr) ||
            !std::string_view(before).starts_with(mark) || std::string_view(before) == wanted) {
            return;
        }
    }
    std::filesystem::create_directories(target.parent_path(), error);
    g_autoptr(GError) failure = nullptr;
    if (!g_file_set_contents(target.c_str(), wanted, -1, &failure)) {
        std::fprintf(stderr, "Dewmorph: the style of GTK 4 cannot be written: %s\n", failure->message);
    }
}

void keepToolkitStyle() {
    const std::filesystem::path target = std::filesystem::path(g_get_user_config_dir()) / "gtk-4.0/gtk.css";
    for (const char *const *folder = g_get_system_data_dirs(); *folder; ++folder) {
        const auto source = std::filesystem::path(*folder) / "dewmorph/gtk-4.0.css";
        std::error_code error;
        if (std::filesystem::exists(source, error)) {
            keepToolkitStyle(source, target);
            return;
        }
    }
}

void AppearanceService::open(GDBusConnection *) {
    const auto changed = +[](GSettings *, const char *, AppearanceService *self) { self->read(); };
    settings_ = desktopSettings();
    background_ = desktopSettings("org.gnome.desktop.background", darkKey);
    for (GSettings *each : {settings_, background_}) {
        if (each) {
            g_signal_connect(each, "changed", G_CALLBACK(changed), this);
        }
    }
    const auto keptChanged = +[](GFileMonitor *, GFile *, GFile *, GFileMonitorEvent, AppearanceService *self) {
        self->readGlass();
    };
    kept_ = watchKept(G_CALLBACK(keptChanged), this);
    readGlass();
    read();
}

void AppearanceService::close() {
    if (kept_) {
        g_signal_handlers_disconnect_by_data(kept_, this);
        g_clear_object(&kept_);
    }
    for (GSettings **each : {&settings_, &background_}) {
        if (*each) {
            g_signal_handlers_disconnect_by_data(*each, this);
            g_clear_object(each);
        }
    }
    read();
}

void AppearanceService::readGlass() {
    performOnMainThread([tint = keptGlassTint()] { morphglass::SDLHost::setGlassTintAmount(tint / 100.0); });
}

void AppearanceService::read() {
    Appearance now;
    if (settings_) {
        const auto isOn = [this](const char *key, bool otherwise) {
            return knows(settings_, key) ? g_settings_get_boolean(settings_, key) != 0 : otherwise;
        };
        now.isDark = text(settings_, schemeKey) == darkScheme;
        now.accent = knows(settings_, accentKey) ? text(settings_, accentKey) : "";
        now.uses24HourClock = regionalDates().uses24HourClock;
        now.showsDate = isOn(dateKey, now.showsDate);
        now.showsSeconds = isOn(secondsKey, now.showsSeconds);
        now.showsBatteryLevel = isOn(batteryKey, now.showsBatteryLevel);
    }
    now.wallpaper = chosenWallpaper();
    if (now_ != now) {
        now_ = now;
        performOnMainThread([handler = handler_, now] { (*handler)(now); });
    }
}

void AppearanceService::set(const Appearance &wanted) {
    perform([this, wanted] {
        if (!settings_ || !now_) {
            return;
        }
        // Each change is read as it is made.
        const Appearance before = *now_;
        if (wanted.isDark && wanted.isDark != before.isDark) {
            setDark(*wanted.isDark);
        }
        if (wanted.accent != before.accent && knows(settings_, accentKey)) {
            g_settings_set_string(settings_, accentKey, wanted.accent.c_str());
        }
        if (wanted.uses24HourClock != before.uses24HourClock && knows(settings_, clockKey)) {
            g_settings_set_string(settings_, clockKey, wanted.uses24HourClock ? "24h" : "12h");
        }
        for (const auto &[key, field] :
             {std::pair(dateKey, &Appearance::showsDate),
              std::pair(secondsKey, &Appearance::showsSeconds),
              std::pair(batteryKey, &Appearance::showsBatteryLevel)}) {
            if (wanted.*field != before.*field && knows(settings_, key)) {
                g_settings_set_boolean(settings_, key, wanted.*field);
            }
        }
        if (!wanted.wallpaper.empty() && wanted.wallpaper != before.wallpaper) {
            chooseWallpaper(wanted.wallpaper);
        }
    });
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
