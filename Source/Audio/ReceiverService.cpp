//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Audio/ReceiverService.h"
#include "Services/DBus.h"
#include <algorithm>
#include <cstdlib>
#include <string_view>

namespace dewmorph {
namespace {

constexpr const char *avahi = "org.freedesktop.Avahi";
constexpr const char *serverInterface = "org.freedesktop.Avahi.Server";
constexpr const char *browserInterface = "org.freedesktop.Avahi.ServiceBrowser";
constexpr const char *castType = "_googlecast._tcp";
// That of AirPlay's first version, which some speakers have alone. Others have both.
constexpr const char *oldType = "_raop._tcp";

// Of Avahi: any interface or version of IP, and what this computer announces itself.
constexpr int any = -1;
constexpr guint32 isLocal = 8;

// Anybody in the network may announce as many as they want, with any name.
constexpr size_t mostEntries = 64;
constexpr glong longestName = 64;

std::map<std::string, std::string> textsOf(GVariant *lines) {
    std::map<std::string, std::string> texts;
    GVariantIter iterator;
    g_variant_iter_init(&iterator, lines);
    while (const dbus::Value line{g_variant_iter_next_value(&iterator)}) {
        gsize length = 0;
        const auto *bytes = static_cast<const char *>(g_variant_get_fixed_array(line.get(), &length, 1));
        const std::string_view text(bytes ? bytes : "", length);
        if (const size_t equals = text.find('='); equals != text.npos) {
            texts.emplace(text.substr(0, equals), text.substr(equals + 1));
        }
    }
    return texts;
}

} // namespace

Receiver receiverOf(
    const std::string &type, const std::string &name, const std::map<std::string, std::string> &texts
) {
    const auto text = [&](const char *key) {
        const auto found = texts.find(key);
        return found == texts.end() ? std::string() : found->second;
    };
    const auto flags = [&](const char *key) { return std::strtoull(text(key).c_str(), nullptr, 0); };
    Receiver receiver;
    std::string shown = name;
    if (type == castType) {
        receiver.protocol = Receiver::Protocol::Cast;
        receiver.hasScreen = (flags("ca") & 1) != 0;
        // The other one has a number in it.
        if (const std::string friendly = text("fn"); !friendly.empty()) {
            shown = friendly;
        }
    } else {
        // Video, and the picture of the screen.
        receiver.hasScreen = ((flags("features") | flags("ft")) & 0x81) != 0;
        if (const size_t at = name.find('@'); type == oldType && at != name.npos) {
            shown = name.substr(at + 1);
        }
    }
    g_autofree char *valid = g_utf8_make_valid(shown.data(), static_cast<gssize>(shown.size()));
    receiver.name = dbus::cut(valid, longestName);
    return receiver;
}

ReceiverService::ReceiverService(Handler changed) : handler_(std::make_shared<Handler>(std::move(changed))) {}

void ReceiverService::open(GDBusConnection *bus) {
    bus_ = bus;
    // From every browser, since each begins to tell before its path is known here.
    signals_ = g_dbus_connection_signal_subscribe(
        bus,
        avahi,
        browserInterface,
        nullptr,
        nullptr,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        [](GDBusConnection *,
           const char *,
           const char *,
           const char *,
           const char *signal,
           GVariant *parameters,
           gpointer self) {
            const std::string_view name = signal;
            if (name == "ItemNew" || name == "ItemRemove") {
                static_cast<ReceiverService *>(self)->hear(name == "ItemNew", parameters);
            }
        },
        this,
        nullptr
    );
    watch_ = g_bus_watch_name_on_connection(
        bus,
        avahi,
        G_BUS_NAME_WATCHER_FLAGS_NONE,
        [](GDBusConnection *, const char *, const char *, gpointer self) {
            static_cast<ReceiverService *>(self)->browse();
        },
        [](GDBusConnection *, const char *, gpointer self) {
            auto &service = *static_cast<ReceiverService *>(self);
            service.entries_.clear();
            service.publish();
        },
        this,
        nullptr
    );
}

void ReceiverService::close() {
    if (bus_) {
        g_bus_unwatch_name(watch_);
        g_dbus_connection_signal_unsubscribe(bus_, signals_);
        bus_ = nullptr;
    }
    entries_.clear();
    publish();
}

void ReceiverService::browse() {
    for (const char *type : {"_airplay._tcp", oldType, castType}) {
        dbus::call(
            bus_,
            {avahi, "/", serverInterface},
            "ServiceBrowserNew",
            g_variant_new("(iissu)", any, any, type, "", 0),
            ending()
        );
    }
}

void ReceiverService::hear(bool isThere, GVariant *service) {
    if (!g_variant_is_of_type(service, G_VARIANT_TYPE("(iisssu)"))) {
        return;
    }
    int interface = 0;
    int protocol = 0;
    const char *name = nullptr;
    const char *type = nullptr;
    const char *domain = nullptr;
    guint32 flags = 0;
    g_variant_get(service, "(ii&s&s&su)", &interface, &protocol, &name, &type, &domain, &flags);
    const std::pair key{std::string(type), std::string(name)};
    if (!isThere) {
        const auto entry = entries_.find(key);
        if (entry != entries_.end() && entry->second.places.erase({interface, protocol}) &&
            entry->second.places.empty()) {
            entries_.erase(entry);
            publish();
        }
        return;
    }
    if ((flags & isLocal) != 0 || (entries_.size() >= mostEntries && !entries_.contains(key))) {
        return;
    }
    entries_[key].places.emplace(interface, protocol);
    dbus::call(
        bus_,
        {avahi, "/", serverInterface},
        "ResolveService",
        g_variant_new("(iisssiu)", interface, protocol, name, type, domain, any, 0),
        ending(),
        [this, key](GVariant *reply) {
            const auto entry = entries_.find(key);
            if (!reply || entry == entries_.end() ||
                !g_variant_is_of_type(reply, G_VARIANT_TYPE("(iissssisqaayu)"))) {
                return;
            }
            const dbus::Value lines{g_variant_get_child_value(reply, 9)};
            entry->second.receiver = receiverOf(key.first, key.second, textsOf(lines.get()));
            publish();
        }
    );
}

void ReceiverService::publish() {
    // One that has both versions of AirPlay is there once, with a screen if any of them has it.
    std::map<std::pair<std::string, Receiver::Protocol>, bool> screens;
    for (const auto &[key, entry] : entries_) {
        if (!entry.receiver.name.empty()) {
            bool &hasScreen = screens[{entry.receiver.name, entry.receiver.protocol}];
            hasScreen = hasScreen || entry.receiver.hasScreen;
        }
    }
    std::vector<Receiver> receivers;
    for (const auto &[key, hasScreen] : screens) {
        receivers.push_back({key.first, key.second, hasScreen});
    }
    if (receivers != receivers_) {
        receivers_ = receivers;
        performOnMainThread([handler = handler_, receivers = std::move(receivers)] {
            (*handler)(receivers);
        });
    }
}

} // namespace dewmorph
