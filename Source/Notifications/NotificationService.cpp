//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Notifications/NotificationService.h"
#include "Services/ProcessFamily.h"
#include "Notifications/NotificationHistory.h"
#include "Applications/ApplicationIcon.h"
#include "Images/ImageFile.h"
#include "Images/Pixels.h"
#include "Media/Artwork.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Services/DBus.h"
#include <algorithm>
#include <cstdio>
#include <iterator>
#include <ranges>

namespace dewmorph {
namespace {
using morphglass::Image;

constexpr const char *busName = "org.freedesktop.Notifications";
constexpr const char *path = "/org/freedesktop/Notifications";
constexpr const char *description = R"(<node><interface name="org.freedesktop.Notifications">
<method name="GetCapabilities"><arg type="as" direction="out"/></method>
<method name="Notify">
<arg type="s" direction="in"/><arg type="u" direction="in"/><arg type="s" direction="in"/>
<arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="as" direction="in"/>
<arg type="a{sv}" direction="in"/><arg type="i" direction="in"/><arg type="u" direction="out"/></method>
<method name="CloseNotification"><arg type="u" direction="in"/></method>
<method name="GetServerInformation"><arg type="s" direction="out"/><arg type="s" direction="out"/>
<arg type="s" direction="out"/><arg type="s" direction="out"/></method>
<signal name="NotificationClosed"><arg type="u"/><arg type="u"/></signal>
<signal name="ActionInvoked"><arg type="u"/><arg type="s"/></signal>
</interface></node>)";

// Over it the oldest go, since nobody looks at so many.
constexpr size_t mostNotifications = 100;
constexpr glong longestTitle = 200;
constexpr glong longestText = 2000;
constexpr double usualDuration = 5;
// Of the sides of a picture, which is shown small.
constexpr int largestPicture = 256;
constexpr double critical = 2;

} // namespace

std::shared_ptr<const Image> sentPicture(GVariant *value) {
    if (!value || !g_variant_is_of_type(value, G_VARIANT_TYPE("(iiibiiay)"))) {
        return nullptr;
    }
    int width = 0;
    int height = 0;
    int stride = 0;
    gboolean hasAlpha = FALSE;
    int bits = 0;
    int channels = 0;
    g_autoptr(GVariant) data = nullptr;
    g_variant_get(value, "(iiibii@ay)", &width, &height, &stride, &hasAlpha, &bits, &channels, &data);
    gsize count = 0;
    const auto *bytes = static_cast<const uint8_t *>(g_variant_get_fixed_array(data, &count, 1));
    constexpr int largest = 1 << 14;
    if (width < 1 || height < 1 || width > largest || height > largest || bits != 8 ||
        channels != (hasAlpha ? 4 : 3) || stride < width * channels ||
        count < size_t(stride) * (height - 1) + size_t(width) * channels) {
        return nullptr;
    }
    // One pixel of every few, for it not to take the memory of a large one.
    const int step = (std::max(width, height) + largestPicture - 1) / largestPicture;
    const int columns = (width + step - 1) / step;
    const int rows = (height + step - 1) / step;
    std::vector<uint32_t> values;
    values.reserve(size_t(columns) * rows);
    for (int y = 0; y < height; y += step) {
        for (int x = 0; x < width; x += step) {
            const uint8_t *pixel = bytes + size_t(y) * stride + size_t(x) * channels;
            const uint32_t alpha = hasAlpha ? pixel[3] : 255;
            const auto channel = [&](int index) { return (pixel[index] * alpha + 127) / 255; };
            values.push_back(alpha << 24 | channel(0) << 16 | channel(1) << 8 | channel(2));
        }
    }
    return Image::fromSource(std::make_shared<Pixels>(columns, rows, std::move(values), !hasAlpha));
}

std::string plainText(std::string_view text) {
    static constexpr std::pair<std::string_view, char> characters[]{
        {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}, {"&#39;", '\''}
    };
    static constexpr std::string_view tags[]{"b", "i", "u", "a", "img", "br"};
    std::string plain;
    while (!text.empty()) {
        if (text[0] == '<') {
            const size_t end = text.find('>');
            std::string_view tag = text.substr(1, end == text.npos ? 0 : end - 1);
            tag.remove_prefix(tag.starts_with('/'));
            tag = tag.substr(0, tag.find_first_of(" /"));
            if (std::ranges::find(tags, tag) != std::end(tags)) {
                plain += tag == "br" ? "\n" : "";
                text.remove_prefix(end + 1);
                continue;
            }
        }
        const auto known =
            std::ranges::find_if(characters, [&](const auto &each) { return text.starts_with(each.first); });
        const bool isKnown = known != std::end(characters);
        plain += isKnown ? known->second : text[0];
        text.remove_prefix(isKnown ? known->first.size() : 1);
    }
    plain.erase(plain.find_last_not_of(" \t\r\n") + 1);
    return plain;
}

NotificationService::NotificationService(Handler changed)
    : handler_(std::make_shared<Handler>(std::move(changed))) {}

void NotificationService::open(GDBusConnection *bus) {
    static constexpr GDBusInterfaceVTable methods{.method_call = called};
    GDBusNodeInfo *node = g_dbus_node_info_new_for_xml(description, nullptr);
    bus_ = bus;
    for (Notification &each : keptNotifications()) {
        lastId_ = std::max(lastId_, each.id);
        entries_.push_back({.notification = std::move(each)});
    }
    publish();
    object_ =
        g_dbus_connection_register_object(bus, path, node->interfaces[0], &methods, this, nullptr, nullptr);
    g_dbus_node_info_unref(node);
    // It waits in line for the name.
    name_ = g_bus_own_name_on_connection(
        bus,
        busName,
        G_BUS_NAME_OWNER_FLAGS_NONE,
        nullptr,
        [](GDBusConnection *, const char *, gpointer) {
            std::fprintf(
                stderr, "Dewmorph: another program shows the notifications, and they come here when it ends\n"
            );
        },
        nullptr,
        nullptr
    );
}

void NotificationService::close() {
    if (bus_) {
        g_bus_unown_name(name_);
        g_dbus_connection_unregister_object(bus_, object_);
        bus_ = nullptr;
        entries_.clear();
        publish();
    }
}

void NotificationService::called(
    GDBusConnection *,
    const char *sender,
    const char *,
    const char *,
    const char *method,
    GVariant *arguments,
    GDBusMethodInvocation *invocation,
    gpointer data
) {
    auto &self = *static_cast<NotificationService *>(data);
    const std::string_view name(method);
    GVariant *answer = nullptr;
    if (name == "Notify") {
        answer = g_variant_new("(u)", self.add(arguments, sender));
    } else if (name == "CloseNotification") {
        uint32_t id = 0;
        g_variant_get(arguments, "(u)", &id);
        const auto entry = self.find(id);
        if (entry == self.entries_.end()) {
            g_dbus_method_invocation_return_dbus_error(
                invocation, "org.freedesktop.Notifications.Error.NotFound", ""
            );
            return;
        }
        self.take(entry, Reason::Closed);
        self.publish();
    } else if (name == "GetCapabilities") {
        const char *capabilities[]{"actions", "body", "icon-static", "persistence", nullptr};
        answer = g_variant_new("(^as)", capabilities);
    } else {
        answer = g_variant_new("(ssss)", "Dewmorph", "Dewmorph", "0.0.1", "1.3");
    }
    g_dbus_method_invocation_return_value(invocation, answer);
}

uint32_t NotificationService::add(GVariant *arguments, const char *sender) {
    const char *application = nullptr;
    const char *icon = nullptr;
    const char *title = nullptr;
    const char *text = nullptr;
    uint32_t id = 0;
    int timeout = 0;
    g_autoptr(GVariant) actions = nullptr;
    g_autoptr(GVariant) hints = nullptr;
    g_variant_get(
        arguments,
        "(&su&s&s&s@as@a{sv}i)",
        &application,
        &id,
        &icon,
        &title,
        &text,
        &actions,
        &hints,
        &timeout
    );
    const auto hint = [&](const char *name) {
        return dbus::Value(g_variant_lookup_value(hints, name, nullptr));
    };

    // One that takes the place of another has its number, also when that one is gone.
    if (const auto known = find(id); known != entries_.end()) {
        entries_.erase(known);
    }
    while (id == 0) {
        id = find(++lastId_) == entries_.end() ? lastId_ : 0;
    }

    Entry entry;
    Notification &notification = entry.notification;
    notification.id = id;
    notification.arrival = ++arrivals_;
    notification.entry = dbus::text(hint("desktop-entry").get());
    if (notification.entry.empty()) {
        notification.entry = application;
    }
    if (icons_.size() > mostNotifications || names_.size() > mostNotifications) {
        icons_.clear();
        names_.clear();
    }
    const auto [name, isNew] = names_.try_emplace(notification.entry);
    if (isNew) {
        name->second = applicationName(notification.entry);
    }
    notification.application = name->second;
    notification.title = dbus::cut(title, longestTitle);
    notification.text = plainText(dbus::cut(text, longestText));
    if (notification.title.empty()) {
        notification.title = notification.application;
    }
    // In the order of the specification.
    for (const char *name : {"image-data", "image_data"}) {
        notification.image = notification.image ? notification.image : sentPicture(hint(name).get());
    }
    for (const std::string &source :
         {dbus::text(hint("image-path").get()), dbus::text(hint("image_path").get()), std::string(icon)}) {
        notification.image = notification.image ? notification.image : picture(source);
    }
    if (!notification.image) {
        notification.image = sentPicture(hint("icon_data").get());
    }
    for (const std::string &program : {notification.entry, std::string(application)}) {
        // It names itself, not a file.
        if (!notification.image && program.find('/') == std::string::npos) {
            notification.image = picture(program);
        }
    }
    notification.time = morphglass::currentCalendarDate();
    // A key and what it is called, by turns.
    for (gsize index = 0; index + 1 < g_variant_n_children(actions); index += 2) {
        const char *key = nullptr;
        const char *name = nullptr;
        g_variant_get_child(actions, index, "&s", &key);
        g_variant_get_child(actions, index + 1, "&s", &name);
        entry.keys.emplace_back(key);
        if (entry.keys.back() != defaultAction) {
            notification.actions.push_back({key, dbus::cut(name, longestTitle)});
        }
    }
    notification.category = dbus::text(hint("category").get());
    notification.isUrgent = dbus::number(hint("urgency").get()) == critical;
    notification.duration = timeout == 0 || notification.isUrgent ? 0
                            : timeout < 0                         ? usualDuration
                                                                  : timeout / 1000.0;
    notification.isTransient = dbus::isTrue(hint("transient").get());
    entry.isResident = dbus::isTrue(hint("resident").get());
    entry.sender = sender;
    // Now, since some end as soon as they have told.
    if (const dbus::Value process{g_dbus_connection_call_sync(
            bus_,
            "org.freedesktop.DBus",
            "/org/freedesktop/DBus",
            "org.freedesktop.DBus",
            "GetConnectionUnixProcessID",
            g_variant_new("(s)", sender),
            G_VARIANT_TYPE("(u)"),
            G_DBUS_CALL_FLAGS_NONE,
            500,
            nullptr,
            nullptr
        )}) {
        uint32_t number = 0;
        g_variant_get(process.get(), "(u)", &number);
        notification.processes = processFamily(number);
    }

    entries_.insert(entries_.begin(), std::move(entry));
    if (entries_.size() > mostNotifications) {
        take(std::prev(entries_.end()), Reason::Expired);
    }
    publish();
    return id;
}

std::shared_ptr<const Image> NotificationService::picture(const std::string &source) {
    if (source.starts_with('/') || source.starts_with("file:")) {
        const auto picture = loadArtwork(source, {});
        return picture ? picture->image : nullptr;
    }
    const auto [known, isNew] = icons_.try_emplace(source);
    if (isNew && !source.empty()) {
        const auto icon = applicationIcon({source});
        known->second = icon ? tinted(icon) : nullptr;
    }
    return known->second;
}

std::vector<NotificationService::Entry>::iterator NotificationService::find(uint32_t id) {
    return std::ranges::find_if(entries_, [id](const Entry &each) { return each.notification.id == id; });
}

void NotificationService::take(std::vector<Entry>::iterator entry, Reason reason) {
    const Entry taken = std::move(*entry);
    entries_.erase(entry);
    tell(
        taken,
        "NotificationClosed",
        g_variant_new("(uu)", taken.notification.id, static_cast<uint32_t>(reason))
    );
}

void NotificationService::tell(const Entry &entry, const char *signal, GVariant *arguments) const {
    if (entry.sender.empty()) {
        // It was kept from another time.
        g_variant_unref(g_variant_ref_sink(arguments));
        return;
    }
    g_dbus_connection_emit_signal(bus_, entry.sender.c_str(), path, busName, signal, arguments, nullptr);
}

void NotificationService::publish() const {
    std::vector<Notification> all;
    for (const Entry &each : entries_) {
        all.push_back(each.notification);
    }
    // Without a bus they are not here, but nobody took them away.
    if (bus_) {
        keep(all);
    }
    performOnMainThread([handler = handler_, all = std::move(all)] { (*handler)(all); });
}

void NotificationService::invoke(uint32_t id, std::string action) {
    perform([this, id, action = std::move(action)] {
        const auto entry = find(id);
        if (entry == entries_.end()) {
            return;
        }
        if (entry->opened && action == defaultAction) {
            performOnMainThread(entry->opened);
        }
        if (std::ranges::find(entry->keys, action) != entry->keys.end()) {
            tell(*entry, "ActionInvoked", g_variant_new("(us)", id, action.c_str()));
        }
        if (!entry->isResident) {
            take(entry, Reason::Dismissed);
            publish();
        }
    });
}

void NotificationService::post(Notification notification, std::function<void()> opened) {
    perform([this, notification = std::move(notification), opened = std::move(opened)] {
        // The last one of the same is enough.
        std::erase_if(entries_, [&](const Entry &each) {
            return each.sender.empty() && each.notification.application == notification.application;
        });
        Entry entry{.notification = notification, .opened = opened};
        while (entry.notification.id == 0) {
            entry.notification.id = find(++lastId_) == entries_.end() ? lastId_ : 0;
        }
        entry.notification.arrival = ++arrivals_;
        entry.notification.time = morphglass::currentCalendarDate();
        entry.notification.duration = usualDuration;
        entries_.insert(entries_.begin(), std::move(entry));
        publish();
    });
}

void NotificationService::takeLater(uint32_t id, Reason reason) {
    perform([this, id, reason] {
        if (const auto entry = find(id); entry != entries_.end()) {
            take(entry, reason);
            publish();
        }
    });
}

void NotificationService::removeAll() {
    perform([this] {
        while (!entries_.empty()) {
            take(std::prev(entries_.end()), Reason::Dismissed);
        }
        publish();
    });
}

} // namespace dewmorph
