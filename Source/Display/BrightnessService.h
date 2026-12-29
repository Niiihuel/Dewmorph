//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <filesystem>
#include <optional>

namespace dewmorph {

// The light of the computer's own screen, which the kernel tells and logind changes.
class BrightnessService final : public SystemService {
    public:
    // From 0 to 1, or nothing without such a screen. Called on the main thread, whoever makes the change.
    using Handler = std::function<void(std::optional<double> level)>;

    explicit BrightnessService(Handler changed, std::filesystem::path folder = "/sys/class/backlight");

    // The lowest is still seen.
    void setLevel(double level);

    // Lowers the light for a while, as before the screen goes off, or puts back the one that there was.
    void setDimmed(bool isDimmed);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    void read();

    // On the thread.
    void write(double level);

    const std::shared_ptr<Handler> handler_;
    const std::filesystem::path folder_;
    std::optional<double> level_;
    // The one to go back to, while it is dimmed.
    std::optional<double> usualLevel_;
    GDBusConnection *bus_ = nullptr;
    // Its folder, and the light it can have.
    std::filesystem::path screen_;
    double maximum_ = 0;
    // The file that the kernel wakes when the light changes.
    int file_ = -1;
    GSource *changes_ = nullptr;
};

// The one of the screen in use, since each graphics card has its own, or an empty path.
std::filesystem::path backlight(const std::filesystem::path &folder);

} // namespace dewmorph
