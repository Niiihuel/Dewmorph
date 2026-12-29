//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>

namespace dewmorph {

// From the lights of the keyboards in the folder. Nothing without one.
std::optional<bool> isCapsLocked(const std::filesystem::path &folder);

// Tells when the capitals are locked, from the light of a keyboard: a compositor only tells the window that
// has the keyboard. shortcut: it looks at the light a few times a second, since the kernel does not tell of
// it. Use the compositor's events once one has them.
class CapsLock final : public SystemService {
    public:
    // Called on the main thread when it changes, and not for how it is at first.
    explicit CapsLock(std::function<void(bool isOn)> changed)
        : handler_(std::make_shared<std::function<void(bool)>>(std::move(changed))) {}

    // Not while nobody is there, to let the processor sleep.
    void setWatching(bool isWatching);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    void look();

    const std::shared_ptr<std::function<void(bool)>> handler_;
    // Of the thread.
    std::optional<bool> isOn_;
    bool isOpen_ = false;
    bool isWatching_ = true;
    bool isWaiting_ = false;
};

} // namespace dewmorph
