//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Services/DBus.h"
#include <algorithm>

namespace dewmorph::dbus {

std::string text(GVariant *value) {
    return value && (g_variant_is_of_type(value, G_VARIANT_TYPE_STRING) ||
                     g_variant_is_of_type(value, G_VARIANT_TYPE_OBJECT_PATH))
               ? g_variant_get_string(value, nullptr)
               : "";
}

std::string cut(const char *text, glong most) {
    return std::string(text, g_utf8_offset_to_pointer(text, std::min(most, g_utf8_strlen(text, -1))) - text);
}

// Programs do not agree on the type of the numbers either.
double number(GVariant *value) {
    if (!value) {
        return 0;
    }
    switch (g_variant_classify(value)) {
        case G_VARIANT_CLASS_BYTE:
            return g_variant_get_byte(value);
        case G_VARIANT_CLASS_INT64:
            return static_cast<double>(g_variant_get_int64(value));
        case G_VARIANT_CLASS_UINT64:
            return static_cast<double>(g_variant_get_uint64(value));
        case G_VARIANT_CLASS_INT32:
            return g_variant_get_int32(value);
        case G_VARIANT_CLASS_UINT32:
            return g_variant_get_uint32(value);
        case G_VARIANT_CLASS_DOUBLE:
            return g_variant_get_double(value);
        default:
            return 0;
    }
}

bool isTrue(GVariant *value) {
    return value && g_variant_is_of_type(value, G_VARIANT_TYPE_BOOLEAN) && g_variant_get_boolean(value);
}

Value property(GDBusProxy *proxy, const char *name) {
    return Value(g_dbus_proxy_get_cached_property(proxy, name));
}

GDBusConnection *connect(GBusType type, GCancellable *cancellable) {
    g_autofree char *address = g_dbus_address_get_for_bus_sync(type, cancellable, nullptr);
    return address ? g_dbus_connection_new_for_address_sync(
                         address,
                         static_cast<GDBusConnectionFlags>(
                             G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
                             G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION
                         ),
                         nullptr,
                         cancellable,
                         nullptr
                     )
                   : nullptr;
}

void call(
    GDBusConnection *bus,
    const Address &address,
    const char *method,
    GVariant *arguments,
    GCancellable *cancellable,
    Reply reply,
    int timeoutInMilliseconds
) {
    g_dbus_connection_call(
        bus,
        address.name,
        address.path.c_str(),
        address.interface,
        method,
        arguments,
        nullptr,
        G_DBUS_CALL_FLAGS_NONE,
        timeoutInMilliseconds,
        cancellable,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            const std::unique_ptr<Reply> reply(static_cast<Reply *>(data));
            g_autoptr(GError) error = nullptr;
            const Value value(g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, &error));
            if (*reply && !g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
                (*reply)(value.get());
            }
        },
        new Reply(std::move(reply))
    );
}

void setProperty(
    GDBusConnection *bus,
    const Address &address,
    const char *name,
    GVariant *value,
    GCancellable *cancellable,
    Reply reply
) {
    call(
        bus,
        {address.name, address.path, "org.freedesktop.DBus.Properties"},
        "Set",
        g_variant_new("(ssv)", address.interface, name, value),
        cancellable,
        std::move(reply)
    );
}

ManagedObjects::ManagedObjects(
    GDBusConnection *bus,
    const char *name,
    const char *path,
    GCancellable *cancellable,
    std::function<void()> changed
)
    : manager_(g_dbus_object_manager_client_new_sync(
          bus,
          G_DBUS_OBJECT_MANAGER_CLIENT_FLAGS_DO_NOT_AUTO_START,
          name,
          path,
          nullptr,
          nullptr,
          nullptr,
          cancellable,
          nullptr
      )),
      changed_(std::move(changed)) {
    if (!manager_) {
        return;
    }
    for (const char *signal :
         {"object-added",
          "object-removed",
          "interface-added",
          "interface-removed",
          "interface-proxy-properties-changed"}) {
        g_signal_connect_swapped(
            manager_, signal, G_CALLBACK(+[](ManagedObjects *self) { self->changeLater(); }), this
        );
    }
    g_signal_connect(
        manager_,
        "interface-proxy-signal",
        G_CALLBACK(+[](GDBusObjectManager *,
                       GDBusObject *object,
                       GDBusProxy *,
                       char *,
                       char *signal,
                       GVariant *,
                       ManagedObjects *self) {
            if (self->signaled) {
                self->signaled(g_dbus_object_get_object_path(object), signal);
            }
        }),
        this
    );
    changeLater();
}

ManagedObjects::~ManagedObjects() {
    if (pending_) {
        g_source_destroy(pending_);
        g_source_unref(pending_);
    }
    if (manager_) {
        g_signal_handlers_disconnect_by_data(manager_, this);
        g_object_unref(manager_);
    }
}

Proxy ManagedObjects::find(const std::string &path, const char *interface) const {
    if (!manager_ || path.empty() || path == "/") {
        return nullptr;
    }
    GDBusInterface *found = g_dbus_object_manager_get_interface(manager_, path.c_str(), interface);
    return Proxy(found ? G_DBUS_PROXY(found) : nullptr);
}

void ManagedObjects::forEach(const char *interface, const std::function<void(GDBusProxy *)> &visit) const {
    GList *objects = manager_ ? g_dbus_object_manager_get_objects(manager_) : nullptr;
    for (GList *each = objects; each; each = each->next) {
        if (GDBusInterface *found = g_dbus_object_get_interface(G_DBUS_OBJECT(each->data), interface)) {
            const Proxy proxy(G_DBUS_PROXY(found));
            visit(proxy.get());
        }
    }
    g_list_free_full(objects, g_object_unref);
}

void ManagedObjects::changeLater() {
    if (pending_) {
        return;
    }
    pending_ = g_idle_source_new();
    g_source_set_callback(
        pending_,
        [](gpointer data) -> gboolean {
            auto &self = *static_cast<ManagedObjects *>(data);
            g_clear_pointer(&self.pending_, g_source_unref);
            self.changed_();
            return G_SOURCE_REMOVE;
        },
        this,
        nullptr
    );
    g_source_attach(pending_, g_main_context_get_thread_default());
}

} // namespace dewmorph::dbus
