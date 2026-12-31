//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Network/Addresses.h"
#include "Services/DBus.h"
#include <arpa/inet.h>
#include <bit>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace dewmorph {
namespace {

std::optional<uint32_t> numberOf(const std::string &address) {
    in_addr parsed{};
    if (inet_pton(AF_INET, address.c_str(), &parsed) != 1) {
        return std::nullopt;
    }
    return ntohl(parsed.s_addr);
}

// Nothing when its ones are not all before its zeros, or there are none.
std::optional<unsigned> prefixOf(const std::string &mask) {
    const auto number = numberOf(mask);
    const auto ones = static_cast<unsigned>(std::countl_one(number.value_or(0)));
    if (ones == 0 || std::popcount(*number) != static_cast<int>(ones)) {
        return std::nullopt;
    }
    return ones;
}

std::vector<std::string> serversIn(const std::string &text) {
    std::vector<std::string> servers;
    size_t start = 0;
    while ((start = text.find_first_not_of(", ", start)) != std::string::npos) {
        const size_t end = std::min(text.find_first_of(", ", start), text.size());
        servers.push_back(text.substr(start, end - start));
        start = end;
    }
    return servers;
}

dbus::Value valueIn(GVariant *settings, const char *name, const char *type) {
    return dbus::Value(settings ? g_variant_lookup_value(settings, name, G_VARIANT_TYPE(type)) : nullptr);
}

std::string textIn(GVariant *settings, const char *name) {
    return dbus::text(valueIn(settings, name, "s").get());
}
} // namespace

WrongAddresses wrongIn(const IPSettings &settings) {
    WrongAddresses wrong;
    for (const std::string &server : serversIn(settings.servers)) {
        wrong.servers = wrong.servers || !numberOf(server);
    }
    if (settings.isManual) {
        const auto address = numberOf(settings.address);
        const auto prefix = prefixOf(settings.mask);
        const auto router = numberOf(settings.router);
        wrong.address = address.value_or(0) == 0;
        wrong.mask = !prefix;
        // Without one there is only the network itself. One out of it could not be reached.
        wrong.router = !settings.router.empty() &&
                       (!router || (address && prefix && ((*address ^ *router) >> (32 - *prefix)) != 0));
    }
    return wrong;
}

std::string maskOf(unsigned prefix) {
    const in_addr mask{.s_addr = htonl(prefix == 0 ? 0 : ~uint32_t{0} << (32 - std::min(prefix, 32U)))};
    char text[INET_ADDRSTRLEN] = "";
    return inet_ntop(AF_INET, &mask, text, sizeof text);
}

IPSettings readAddresses(GVariant *settings) {
    IPSettings read{.isManual = textIn(settings, "method") == "manual"};
    const auto addresses = valueIn(settings, "address-data", "aa{sv}");
    if (read.isManual && addresses && g_variant_n_children(addresses.get()) > 0) {
        const dbus::Value first(g_variant_get_child_value(addresses.get(), 0));
        read.address = textIn(first.get(), "address");
        read.mask = maskOf(static_cast<unsigned>(dbus::number(valueIn(first.get(), "prefix", "u").get())));
        read.router = textIn(settings, "gateway");
    }
    const auto servers = valueIn(settings, "dns-data", "as");
    for (gsize index = 0; servers && index < g_variant_n_children(servers.get()); ++index) {
        const dbus::Value server(g_variant_get_child_value(servers.get(), index));
        read.servers += (read.servers.empty() ? "" : ", ") + dbus::text(server.get());
    }
    return read;
}

GVariant *writeAddresses(GVariant *settings, const IPSettings &wanted) {
    const bool wasManual = textIn(settings, "method") == "manual";
    const auto before = valueIn(settings, "address-data", "aa{sv}");
    GVariantDict changed;
    g_variant_dict_init(&changed, settings);
    // The same as the ones with `-data`, in their old form.
    g_variant_dict_remove(&changed, "addresses");
    g_variant_dict_remove(&changed, "dns");
    if (wanted.isManual) {
        GVariantBuilder addresses;
        g_variant_builder_init(&addresses, G_VARIANT_TYPE("aa{sv}"));
        GVariantDict first;
        g_variant_dict_init(&first, nullptr);
        g_variant_dict_insert(&first, "address", "s", wanted.address.c_str());
        g_variant_dict_insert(&first, "prefix", "u", prefixOf(wanted.mask).value_or(32));
        g_variant_builder_add_value(&addresses, g_variant_dict_end(&first));
        // It may have more than the one that is seen.
        for (gsize index = 1; wasManual && before && index < g_variant_n_children(before.get()); ++index) {
            const dbus::Value other(g_variant_get_child_value(before.get(), index));
            g_variant_builder_add_value(&addresses, other.get());
        }
        g_variant_dict_insert(&changed, "method", "s", "manual");
        g_variant_dict_insert_value(&changed, "address-data", g_variant_builder_end(&addresses));
        if (wanted.router.empty()) {
            g_variant_dict_remove(&changed, "gateway");
        } else {
            g_variant_dict_insert(&changed, "gateway", "s", wanted.router.c_str());
        }
    } else if (wasManual || textIn(settings, "method").empty()) {
        // With what was written by hand NetworkManager would not take it.
        g_variant_dict_insert(&changed, "method", "s", "auto");
        g_variant_dict_remove(&changed, "address-data");
        g_variant_dict_remove(&changed, "gateway");
    }
    GVariantBuilder servers;
    g_variant_builder_init(&servers, G_VARIANT_TYPE_STRING_ARRAY);
    const auto all = serversIn(wanted.servers);
    for (const std::string &server : all) {
        g_variant_builder_add(&servers, "s", server.c_str());
    }
    g_variant_dict_insert_value(&changed, "dns-data", g_variant_builder_end(&servers));
    g_variant_dict_insert(&changed, "ignore-auto-dns", "b", !wanted.isManual && !all.empty());
    return g_variant_dict_end(&changed);
}

} // namespace dewmorph
