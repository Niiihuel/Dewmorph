//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Services/ActionService.h"
#include "Services/DBus.h"

namespace dewmorph {
namespace {

constexpr const char *busName = "io.github.niiihuel.Dewmorph";
constexpr const char *path = "/io/github/niiihuel/Dewmorph";
constexpr const char *description = R"(<node><interface name="org.freedesktop.Application">
<method name="ActivateAction"><arg type="s" direction="in"/><arg type="av" direction="in"/>
<arg type="a{sv}" direction="in"/></method>
</interface></node>)";

std::string busNameOf(const std::string &screen) {
    std::string name = busName;
    if (!screen.empty()) {
        // Nothing else can be in one.
        name += ".Screen_";
        for (const char each : screen) {
            name += g_ascii_isalnum(each) ? each : '_';
        }
    }
    return name;
}

} // namespace

void ActionService::tell(std::string screen, std::string word, std::function<void()> failed) {
    perform([this, name = busNameOf(screen), word = std::move(word), failed = std::move(failed)] {
        if (!bus_) {
            performOnMainThread(failed);
            return;
        }
        dbus::call(
            bus_,
            {name.c_str(), path, "org.freedesktop.Application"},
            "ActivateAction",
            g_variant_new("(sava{sv})", word.c_str(), nullptr, nullptr),
            ending(),
            [failed](GVariant *reply) {
                if (!reply) {
                    performOnMainThread(failed);
                }
            }
        );
    });
}

void ActionService::open(GDBusConnection *bus) {
    static constexpr GDBusInterfaceVTable methods{
        .method_call = [](GDBusConnection *,
                          const char *,
                          const char *,
                          const char *,
                          const char *,
                          GVariant *arguments,
                          GDBusMethodInvocation *invocation,
                          gpointer data) {
            const char *word = nullptr;
            g_variant_get_child(arguments, 0, "&s", &word);
            performOnMainThread([handler = static_cast<ActionService *>(data)->handler_,
                                 word = std::string(word)] { (*handler)(word); });
            g_dbus_method_invocation_return_value(invocation, nullptr);
        }
    };
    GDBusNodeInfo *node = g_dbus_node_info_new_for_xml(description, nullptr);
    bus_ = bus;
    object_ =
        g_dbus_connection_register_object(bus, path, node->interfaces[0], &methods, this, nullptr, nullptr);
    g_dbus_node_info_unref(node);
    name_ = g_bus_own_name_on_connection(
        bus, busNameOf(screen_).c_str(), G_BUS_NAME_OWNER_FLAGS_NONE, nullptr, nullptr, nullptr, nullptr
    );
}

void ActionService::close() {
    if (bus_) {
        g_bus_unown_name(name_);
        g_dbus_connection_unregister_object(bus_, object_);
        bus_ = nullptr;
    }
}

} // namespace dewmorph
