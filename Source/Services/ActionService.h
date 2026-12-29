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
// actions of any application.
class ActionService final : public SystemService {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const std::string &word)>;

    explicit ActionService(Handler told) : handler_(std::make_shared<Handler>(std::move(told))) {}

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    const std::shared_ptr<Handler> handler_;
    GDBusConnection *bus_ = nullptr;
    unsigned object_ = 0;
    unsigned name_ = 0;
};

} // namespace dewmorph
