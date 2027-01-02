//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Traits/TraitCollection.h"
#include "Services/SystemBus.h"
#include <filesystem>
#include <optional>
#include <string>

namespace dewmorph {

// What the desktop is set to look like, which its programs follow. The shell follows it as they do.
struct Appearance {
    // Nothing where the desktop has no such setting.
    std::optional<bool> isDark{};
    // As GNOME calls it, such as `blue`, or empty where there is none.
    std::string accent{};
    // Of the clock in the header. Its hours are in regionalDates().
    bool uses24HourClock = true;
    bool showsDate = true;
    bool showsSeconds = false;
    bool showsBatteryLevel = false;
    // The one that the user chose, or empty.
    std::filesystem::path wallpaper{};

    bool operator==(const Appearance &) const = default;
};

// None where the desktop has no such setting.
inline morphglass::UserInterfaceStyle styleOf(const Appearance &appearance) {
    using enum morphglass::UserInterfaceStyle;
    return !appearance.isDark ? Unspecified : *appearance.isDark ? Dark : Light;
}

// Whether it is dark outside by the clock, for who wants the desktop to go with it.
// shortcut: from seven to seven all the year; go by the sun when the shell knows where it is.
constexpr bool isNight(int hour) {
    return hour < 7 || hour >= 19;
}

class AppearanceService final : public SystemService {
    public:
    // Called on the main thread, whoever makes the change.
    using Handler = std::function<void(const Appearance &)>;

    explicit AppearanceService(Handler changed) : handler_(std::make_shared<Handler>(std::move(changed))) {}

    void setDark(bool isDark);

    // What is not as it was.
    void set(const Appearance &wanted);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    void read();

    // That of every program with a window, as the user has it.
    void readGlass();

    const std::shared_ptr<Handler> handler_;
    GSettings *settings_ = nullptr;
    // Of the wallpaper.
    GSettings *background_ = nullptr;
    GFileMonitor *kept_ = nullptr;
    std::optional<Appearance> now_;
};

// Whether the user wants the hours up to 24, or nothing while it is for their region to say. From any thread.
std::optional<bool> chosenClock();

// The theme of icons that the user chose, or an empty name. From any thread.
std::string iconThemeName();

// The family of the letters for code, or empty when the desktop does not say.
std::string monospacedFamily();

// The picture behind the windows, as the settings of the desktop have it, or an empty path. From any thread.
std::filesystem::path wallpaper();

// The same, or an empty path while the user has not chosen any.
std::filesystem::path chosenWallpaper();

// That of the lock screen: `own`, or that of the desktop when it is empty or is gone. From any thread.
std::filesystem::path lockedWallpaper(const std::filesystem::path &own);

void chooseWallpaper(const std::filesystem::path &file);

// The one that goes with it among the themes of the older programs, which are light or dark by themselves:
// "Name" and "Name-dark". It is the same when there is no other in the folders.
std::string themeFor(bool isDark, const std::string &theme, const std::vector<std::string> &folders);

// The programs of GTK 4 take the lights of their windows only from the folder of the user. What another one
// wrote there stays.
void keepToolkitStyle(const std::filesystem::path &source, const std::filesystem::path &target);

// The same, with the one that is installed, if it is.
void keepToolkitStyle();

} // namespace dewmorph
