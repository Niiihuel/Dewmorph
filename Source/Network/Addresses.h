//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <gio/gio.h>
#include <string>

namespace dewmorph {

// How a network gives this computer its address.
// shortcut: only IPv4, as almost every router at home; add IPv6 when somebody has to write one.
struct IPSettings {
    // Of the settings in NetworkManager that say it. Without them it cannot be changed.
    std::string path{};
    bool isManual = false;
    // The ones in use, unless they are written by hand.
    std::string address{};
    // As a Mac tells it, `255.255.255.0`.
    std::string mask{};
    std::string router{};
    // Written by hand, with commas. Without them they are the ones that the network gives, which `given` has.
    std::string servers{};
    std::string given{};
    // The last change that was asked for here was not made.
    bool hasFailed = false;

    bool operator==(const IPSettings &) const = default;
};

// What is not right, or is not written and has to be.
struct WrongAddresses {
    bool address = false;
    bool mask = false;
    bool router = false;
    bool servers = false;

    bool any() const {
        return address || mask || router || servers;
    }
};

WrongAddresses wrongIn(const IPSettings &settings);

std::string maskOf(unsigned prefix);

// Of the `ipv4` of the settings of a network, as NetworkManager gives them.
IPSettings readAddresses(GVariant *settings);

// The same ones with what is wanted, which has nothing wrong. What cannot be seen here stays.
GVariant *writeAddresses(GVariant *settings, const IPSettings &wanted);

} // namespace dewmorph
