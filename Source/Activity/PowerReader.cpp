//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Activity/PowerReader.h"
#include <algorithm>
#include <gio/gio.h>
#include <string>

namespace dewmorph {
namespace {

constexpr const char *upower = "org.freedesktop.UPower";
constexpr const char *upowerDevice = "org.freedesktop.UPower.Device";
constexpr int patience = 1000;
constexpr uint32_t batteryKind = 2;
constexpr uint32_t unknownState = 0;
constexpr uint32_t discharging = 2;
// Of the moments that it is asked for, one each ten minutes.
constexpr uint32_t moments = 72;

// Null when it does not answer.
GVariant *call(const char *name, const char *path, const char *interface, const char *method, GVariant *all) {
    g_autoptr(GDBusConnection) bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, nullptr);
    if (!bus) {
        g_variant_unref(g_variant_ref_sink(all));
        return nullptr;
    }
    return g_dbus_connection_call_sync(
        bus,
        name,
        path,
        interface,
        method,
        all,
        nullptr,
        G_DBUS_CALL_FLAGS_NO_AUTO_START,
        patience,
        nullptr,
        nullptr
    );
}

} // namespace

void readHistory(PowerUse &power, const std::vector<PowerMoment> &moments, int64_t now) {
    bool isSame = true;
    for (const PowerMoment &moment : moments) {
        // It writes one without a charge each time that it starts.
        if (moment.state == unknownState) {
            continue;
        }
        const int64_t age = std::max<int64_t>(0, now - moment.time);
        isSame = isSame && (moment.state != discharging) == power.isPluggedIn;
        if (isSame) {
            power.since = age;
        }
        if (age <= powerSpan) {
            power.history.emplace_back(
                1 - static_cast<double>(age) / static_cast<double>(powerSpan), moment.charge / 100
            );
        }
    }
    std::ranges::reverse(power.history);
    power.history.emplace_back(1, power.charge);
}

std::optional<PowerUse> readPower(int64_t now) {
    g_autoptr(GVariant) devices =
        call(upower, "/org/freedesktop/UPower", upower, "EnumerateDevices", g_variant_new("()"));
    if (!devices) {
        return std::nullopt;
    }
    g_autoptr(GVariantIter) paths = nullptr;
    g_variant_get(devices, "(ao)", &paths);
    const char *path = nullptr;
    while (g_variant_iter_next(paths, "&o", &path)) {
        g_autoptr(GVariant) answer = call(
            upower, path, "org.freedesktop.DBus.Properties", "GetAll", g_variant_new("(s)", upowerDevice)
        );
        if (!answer) {
            continue;
        }
        g_autoptr(GVariant) values = g_variant_get_child_value(answer, 0);
        uint32_t kind = 0;
        uint32_t state = 0;
        gboolean isOfComputer = FALSE;
        int64_t toEmpty = 0;
        int64_t toFull = 0;
        PowerUse power;
        g_variant_lookup(values, "Type", "u", &kind);
        g_variant_lookup(values, "PowerSupply", "b", &isOfComputer);
        // That of a telephone is there too.
        if (kind != batteryKind || !isOfComputer) {
            continue;
        }
        g_variant_lookup(values, "State", "u", &state);
        g_variant_lookup(values, "Percentage", "d", &power.charge);
        g_variant_lookup(values, "TimeToEmpty", "x", &toEmpty);
        g_variant_lookup(values, "TimeToFull", "x", &toFull);
        power.charge /= 100;
        power.isPluggedIn = state != discharging;
        power.left = power.isPluggedIn ? toFull : toEmpty;
        g_autoptr(GVariant) history = call(
            upower,
            path,
            upowerDevice,
            "GetHistory",
            g_variant_new("(suu)", "charge", static_cast<uint32_t>(powerSpan), moments)
        );
        std::vector<PowerMoment> all;
        if (history) {
            g_autoptr(GVariantIter) each = nullptr;
            g_variant_get(history, "(a(udu))", &each);
            PowerMoment moment;
            while (g_variant_iter_next(each, "(udu)", &moment.time, &moment.charge, &moment.state)) {
                all.push_back(moment);
            }
        }
        readHistory(power, all, now);
        return power;
    }
    return std::nullopt;
}

std::set<int> readKeepingAwake() {
    std::set<int> programs;
    // shortcut: a program that asks niri for it through Wayland is not in the list; take those of the
    // compositor too once it tells of them.
    g_autoptr(GVariant) answer = call(
        "org.freedesktop.login1",
        "/org/freedesktop/login1",
        "org.freedesktop.login1.Manager",
        "ListInhibitors",
        g_variant_new("()")
    );
    if (!answer) {
        return programs;
    }
    g_autoptr(GVariantIter) each = nullptr;
    g_variant_get(answer, "(a(ssssuu))", &each);
    const char *what = nullptr;
    const char *mode = nullptr;
    uint32_t id = 0;
    while (g_variant_iter_next(each, "(&s&s&s&suu)", &what, nullptr, nullptr, &mode, nullptr, &id)) {
        const std::string kinds = ":" + std::string(what) + ":";
        // Those that only want to do something before it sleeps are not in its way.
        if (std::string(mode) == "block" &&
            (kinds.find(":sleep:") != std::string::npos || kinds.find(":idle:") != std::string::npos)) {
            programs.insert(static_cast<int>(id));
        }
    }
    return programs;
}

} // namespace dewmorph
