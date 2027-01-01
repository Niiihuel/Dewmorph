//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace dewmorph {

// Of what is kept: how many the last look found.
inline constexpr const char *updatesFoundName = "UpdatesFound";

struct Update {
    std::string name;
    std::string before;
    std::string after;
    // What its maker says of it: what it is, where its page is, and the bytes to download.
    std::string summary{};
    std::string website{};
    uint64_t size = 0;

    bool operator==(const Update &) const = default;
};

struct UpdatesState {
    // Whether the computer has what finds them.
    bool isPresent = false;
    bool isChecking = false;
    bool isInstalling = false;
    // Since this began, or before it was asked to.
    bool wasChecked = false;
    std::vector<Update> found{};
    // Dewmorph as it is installed, or without a version where it is not a package.
    Update own{};
    // What there is to download, in bytes.
    uint64_t size = 0;
    // While they are installed: what is being done, and how much of all of it is.
    std::string step{};
    double progress = 0;
    // Why the last thing that was asked for was not done, or empty.
    std::string problem{};
    // What is installed is not what runs: until the computer starts again, or only the session.
    bool needsRestart = false;
    bool needsLogOut = false;

    bool operator==(const UpdatesState &) const = default;
};

// What `checkupdates` writes: a line for each, "name before -> after".
std::vector<Update> readUpdates(std::string_view text);

// Tells the rest of each, from what `pacman -Si` or `-Qi` writes. Of two with a name, the first one is
// installed.
void readDetails(std::vector<Update> &updates, std::string_view text);

// What `dewmorph-update` has written since the computer began: the last time that it ran is the one that
// counts, but for whether to restart.
UpdatesState readUpdateLog(std::string_view text);

// As "1.2 GB to download".
std::string downloadText(uint64_t bytes);

// The updates of the whole system, which in Arch are not installed by parts. They are found as the user, and
// installed by `dewmorph-update.service`: systemd asks for the administrator, and it goes on without whoever
// asked for it, since what is left half installed may not start again. It is on the bus of the system.
class UpdateService final : public SystemService {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const UpdatesState &)>;

    // Those of `isDaily` look for them by themselves, once a day.
    explicit UpdateService(Handler changed, bool isDaily = false);

    void check();

    void install();

    // Whether to do so by itself.
    void setDaily(bool isDaily);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    void checkNow();

    void checkSize();

    void checkDetails();

    void checkOwn();

    void checkLater();

    // Whether it is being installed, now and until it is not.
    void follow();

    void read(const std::string &state);

    void publish();

    const std::shared_ptr<Handler> handler_;
    GDBusConnection *bus_ = nullptr;
    UpdatesState state_;
    bool isDaily_;
    bool isWaiting_ = false;
};

} // namespace dewmorph
