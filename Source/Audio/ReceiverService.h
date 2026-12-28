//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/SystemBus.h"
#include <compare>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace dewmorph {

// A television or a speaker of the network, that takes the sound of others.
struct Receiver {
    enum class Protocol : uint8_t { AirPlay, Cast };

    std::string name{};
    Protocol protocol = Protocol::AirPlay;
    bool hasScreen = false;

    auto operator<=>(const Receiver &) const = default;
};

// From what it announces: its type, its name, and its `key=value` texts.
Receiver
receiverOf(const std::string &type, const std::string &name, const std::map<std::string, std::string> &texts);

// Those that announce themselves in the network, through Avahi.
class ReceiverService final : public SystemService {
    public:
    // Called on the main thread, by name.
    using Handler = std::function<void(const std::vector<Receiver> &)>;

    explicit ReceiverService(Handler changed);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    struct Entry {
        // The interfaces of the computer that hear it, and with which version of IP.
        std::set<std::pair<int, int>> places;
        // Until it says what it is it has no name.
        Receiver receiver;
    };

    void browse();

    void hear(bool isThere, GVariant *service);

    void publish();

    const std::shared_ptr<Handler> handler_;
    GDBusConnection *bus_ = nullptr;
    guint signals_ = 0;
    guint watch_ = 0;
    // By type and name.
    std::map<std::pair<std::string, std::string>, Entry> entries_;
    std::vector<Receiver> receivers_;
};

} // namespace dewmorph
