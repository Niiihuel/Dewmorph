//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <filesystem>
#include <optional>
#include <string>

namespace dewmorph {

// Whether the desktop is dark, which is a setting that its programs follow. The header follows it as they do.
class AppearanceService final : public SystemService {
    public:
    // Nothing where the desktop has no such setting. Called on the main thread, whoever makes the change.
    using Handler = std::function<void(std::optional<bool> isDark)>;

    explicit AppearanceService(Handler changed) : handler_(std::make_shared<Handler>(std::move(changed))) {}

    void setDark(bool isDark);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    void read();

    const std::shared_ptr<Handler> handler_;
    GSettings *settings_ = nullptr;
    std::optional<bool> isDark_;
};

// The theme of icons that the user chose, or an empty name. From any thread.
std::string iconThemeName();

// The picture behind the windows, as the settings of the desktop have it, or an empty path. From any thread.
std::filesystem::path wallpaper();

// The same, or an empty path while the user has not chosen any.
std::filesystem::path chosenWallpaper();

void chooseWallpaper(const std::filesystem::path &file);

// The one that goes with it among the themes of the older programs, which are light or dark by themselves:
// "Name" and "Name-dark". It is the same when there is no other in the folders.
std::string themeFor(bool isDark, const std::string &theme, const std::vector<std::string> &folders);

} // namespace dewmorph
