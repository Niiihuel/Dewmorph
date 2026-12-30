//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <string>

namespace dewmorph {

// The words that a key of the user's says in a compositor that has no events of its own for it, as niri:
// `gapplication action io.github.niiihuel.Dewmorph applications`. It is on the bus of the session, as the
// actions of any application. The shell of each screen but the main one has a name of its own there, for that
// one to give it what is said while its screen is in use.
class ActionService final : public SystemService {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const std::string &word)>;

    // `screen` is empty for the main one.
    explicit ActionService(Handler told, std::string screen)
        : handler_(std::make_shared<Handler>(std::move(told))), screen_(std::move(screen)) {}

    // To the shell of another screen, or the main one. `failed` is called on the main thread when there is
    // none.
    void tell(std::string screen, std::string word, std::function<void()> failed);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    const std::shared_ptr<Handler> handler_;
    const std::string screen_;
    GDBusConnection *bus_ = nullptr;
    unsigned object_ = 0;
    unsigned name_ = 0;
};

} // namespace dewmorph
