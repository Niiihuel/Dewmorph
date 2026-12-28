//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tray/TrayService.h"
#include "Applications/ApplicationIcon.h"
#include "Images/Pixels.h"
#include "Services/DBus.h"
#include <algorithm>
#include <cstdio>
#include <set>
#include <utility>

namespace dewmorph {
namespace {
using morphglass::Image;

constexpr const char *watcherName = "org.kde.StatusNotifierWatcher";
constexpr const char *watcherPath = "/StatusNotifierWatcher";
constexpr const char *itemInterface = "org.kde.StatusNotifierItem";
constexpr const char *menuInterface = "com.canonical.dbusmenu";
constexpr const char *usualPath = "/StatusNotifierItem";
constexpr const char *description = R"(<node><interface name="org.kde.StatusNotifierWatcher">
<method name="RegisterStatusNotifierItem"><arg type="s" direction="in"/></method>
<method name="RegisterStatusNotifierHost"><arg type="s" direction="in"/></method>
<property name="RegisteredStatusNotifierItems" type="as" access="read"/>
<property name="IsStatusNotifierHostRegistered" type="b" access="read"/>
<property name="ProtocolVersion" type="i" access="read"/>
<signal name="StatusNotifierItemRegistered"><arg type="s"/></signal>
<signal name="StatusNotifierItemUnregistered"><arg type="s"/></signal>
<signal name="StatusNotifierHostRegistered"/>
</interface></node>)";

// What a program that goes wrong can fill the header and the memory with.
constexpr size_t mostItems = 64;
constexpr size_t mostRows = 500;
constexpr int deepestMenu = 8;
constexpr glong longestText = 200;
constexpr int largestIcon = 1024;

constexpr unsigned gatherInMilliseconds = 50;

constexpr double iconHeight = 17;
// Sharp at twice the size it is shown.
constexpr int sharpHeight = 2 * static_cast<int>(iconHeight);
// Between the darkest and the lightest of what is still one gray.
constexpr int grayRange = 48;

// Without the marks of the keys, which are for a menu that the keyboard goes through.
std::string titleOf(const std::string &label) {
    std::string title;
    for (size_t index = 0; index < label.size(); ++index) {
        // Of two, one is to be seen.
        index += label[index] == '_';
        if (index < label.size()) {
            title += label[index];
        }
    }
    return dbus::cut(title.c_str(), longestText);
}

std::vector<TrayRow> readRows(GVariant *children, int depth, std::set<int> &known) {
    std::vector<TrayRow> rows;
    const gsize count = g_variant_n_children(children);
    for (gsize index = 0; index < count && known.size() < mostRows; ++index) {
        g_autoptr(GVariant) child = nullptr;
        g_variant_get_child(children, index, "v", &child);
        if (!g_variant_is_of_type(child, G_VARIANT_TYPE("(ia{sv}av)"))) {
            continue;
        }
        TrayRow row;
        g_autoptr(GVariant) properties = nullptr;
        g_autoptr(GVariant) inside = nullptr;
        g_variant_get(child, "(i@a{sv}@av)", &row.id, &properties, &inside);
        const auto property = [&](const char *name) {
            return dbus::Value(g_variant_lookup_value(properties, name, nullptr));
        };
        const auto isUnlessSaid = [&](const char *name) {
            const auto value = property(name);
            return !value || dbus::isTrue(value.get());
        };
        row.title = titleOf(dbus::text(property("label").get()));
        row.isLine = dbus::text(property("type").get()) == "separator";
        // Its number is how it is known.
        if (!isUnlessSaid("visible") || (row.title.empty() && !row.isLine) || !known.insert(row.id).second) {
            continue;
        }
        row.isEnabled = isUnlessSaid("enabled");
        row.isMarkable = !dbus::text(property("toggle-type").get()).empty();
        row.isMarked = row.isMarkable && dbus::number(property("toggle-state").get()) == 1;
        row.isMenu = depth < deepestMenu && dbus::text(property("children-display").get()) == "submenu";
        if (row.isMenu) {
            row.rows = readRows(inside, depth + 1, known);
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

} // namespace

std::vector<TrayRow> sentRows(GVariant *rows) {
    std::set<int> known;
    return rows && g_variant_is_of_type(rows, G_VARIANT_TYPE("av")) ? readRows(rows, 0, known)
                                                                    : std::vector<TrayRow>{};
}

std::shared_ptr<const Image> sentIcon(GVariant *sizes) {
    if (!sizes || !g_variant_is_of_type(sizes, G_VARIANT_TYPE("a(iiay)"))) {
        return nullptr;
    }
    dbus::Value best;
    int bestWidth = 0;
    int bestHeight = 0;
    for (gsize index = 0; index < g_variant_n_children(sizes); ++index) {
        int width = 0;
        int height = 0;
        GVariant *data = nullptr;
        g_variant_get_child(sizes, index, "(ii@ay)", &width, &height, &data);
        dbus::Value bytes(data);
        if (width < 1 || height < 1 || width > largestIcon || height > largestIcon ||
            g_variant_n_children(data) < size_t(width) * height * 4) {
            continue;
        }
        // The smallest that is sharp, or the largest when none is.
        if (!best ||
            (bestHeight < sharpHeight ? height > bestHeight : height >= sharpHeight && height < bestHeight)) {
            best = std::move(bytes);
            bestWidth = width;
            bestHeight = height;
        }
    }
    if (!best) {
        return nullptr;
    }
    gsize count = 0;
    const auto *bytes = static_cast<const uint8_t *>(g_variant_get_fixed_array(best.get(), &count, 1));
    std::vector<uint32_t> values(size_t(bestWidth) * bestHeight);
    for (size_t index = 0; index < values.size(); ++index) {
        const uint8_t *pixel = bytes + index * 4;
        const uint32_t alpha = pixel[0];
        const auto channel = [&](int place) { return (pixel[place] * alpha + 127) / 255; };
        values[index] = alpha << 24 | channel(1) << 16 | channel(2) << 8 | channel(3);
    }
    return Image::fromSource(std::make_shared<Pixels>(bestWidth, bestHeight, std::move(values), false));
}

std::shared_ptr<const Image> headerIcon(const std::shared_ptr<const Image> &image) {
    const auto size = image->pixelSize();
    const auto icon = Image::fromSource(image->source(), size.height / iconHeight);
    std::vector<uint8_t> pixels;
    if (!image->source()->rasterize(size_t(size.width), size_t(size.height), size, pixels)) {
        return icon;
    }
    int darkest = 255;
    int lightest = 0;
    for (size_t index = 0; index + 3 < pixels.size(); index += 4) {
        const int alpha = pixels[index + 3];
        // The edges say little of the color.
        for (size_t channel = 0; channel < 3 && alpha >= 128; ++channel) {
            const int value = std::min(pixels[index + channel] * 255 / alpha, 255);
            darkest = std::min(darkest, value);
            lightest = std::max(lightest, value);
        }
    }
    return lightest - darkest < grayRange
               ? icon->withRenderingMode(morphglass::ImageRenderingMode::AlwaysTemplate)
               : icon;
}

TrayService::TrayService(Handler changed) : handler_(std::make_shared<Handler>(std::move(changed))) {}

void TrayService::open(GDBusConnection *bus) {
    static constexpr GDBusInterfaceVTable methods{.method_call = called, .get_property = asked};
    GDBusNodeInfo *node = g_dbus_node_info_new_for_xml(description, nullptr);
    bus_ = bus;
    object_ = g_dbus_connection_register_object(
        bus, watcherPath, node->interfaces[0], &methods, this, nullptr, nullptr
    );
    g_dbus_node_info_unref(node);
    for (const char *interface : {itemInterface, menuInterface}) {
        subscriptions_.push_back(g_dbus_connection_signal_subscribe(
            bus,
            nullptr,
            interface,
            nullptr,
            nullptr,
            nullptr,
            G_DBUS_SIGNAL_FLAGS_NONE,
            signaled,
            this,
            nullptr
        ));
    }
    // It waits in line for the name.
    name_ = g_bus_own_name_on_connection(
        bus,
        watcherName,
        G_BUS_NAME_OWNER_FLAGS_NONE,
        nullptr,
        [](GDBusConnection *, const char *, gpointer) {
            std::fprintf(
                stderr,
                "Dewmorph: another program has the icons of the programs, and they come here when it ends\n"
            );
        },
        nullptr,
        nullptr
    );
}

void TrayService::close() {
    if (!bus_) {
        return;
    }
    g_bus_unown_name(name_);
    for (const unsigned subscription : subscriptions_) {
        g_dbus_connection_signal_unsubscribe(bus_, subscription);
    }
    subscriptions_.clear();
    for (const Entry &entry : entries_) {
        g_bus_unwatch_name(entry.watch);
    }
    entries_.clear();
    g_dbus_connection_unregister_object(bus_, object_);
    bus_ = nullptr;
    publish();
}

void TrayService::called(
    GDBusConnection *,
    const char *sender,
    const char *,
    const char *,
    const char *method,
    GVariant *arguments,
    GDBusMethodInvocation *invocation,
    gpointer data
) {
    const char *service = nullptr;
    g_variant_get(arguments, "(&s)", &service);
    // Other hosts may come too, and need nothing from here.
    if (std::string_view(method) == "RegisterStatusNotifierItem" &&
        !static_cast<TrayService *>(data)->add(service, sender)) {
        g_dbus_method_invocation_return_dbus_error(
            invocation, "org.freedesktop.DBus.Error.InvalidArgs", "It is not an icon"
        );
        return;
    }
    g_dbus_method_invocation_return_value(invocation, nullptr);
}

GVariant *TrayService::asked(
    GDBusConnection *,
    const char *,
    const char *,
    const char *,
    const char *property,
    GError **,
    gpointer data
) {
    const std::string_view name(property);
    if (name == "IsStatusNotifierHostRegistered") {
        return g_variant_new_boolean(true);
    }
    if (name == "ProtocolVersion") {
        return g_variant_new_int32(0);
    }
    GVariantBuilder all;
    g_variant_builder_init(&all, G_VARIANT_TYPE_STRING_ARRAY);
    for (const Entry &entry : static_cast<TrayService *>(data)->entries_) {
        g_variant_builder_add(&all, "s", (entry.name + entry.path).c_str());
    }
    return g_variant_builder_end(&all);
}

void TrayService::signaled(
    GDBusConnection *,
    const char *sender,
    const char *path,
    const char *interface,
    const char *signal,
    GVariant *,
    gpointer data
) {
    auto &self = *static_cast<TrayService *>(data);
    const bool isMenu = std::string_view(interface) == menuInterface;
    if (std::string_view(signal) == "ItemActivationRequested") {
        return;
    }
    for (Entry &entry : self.entries_) {
        if (entry.owner == sender && (isMenu ? entry.menu : entry.path) == path) {
            isMenu ? self.readMenuLater(entry) : self.readLater(entry);
        }
    }
}

bool TrayService::add(const std::string &service, const char *sender) {
    // Some give the path of the icon, and others the name where it is.
    const bool isPath = g_variant_is_object_path(service.c_str());
    if (!isPath && !g_dbus_is_name(service.c_str())) {
        return false;
    }
    const std::string name = isPath ? sender : service;
    const std::string path = isPath ? service : usualPath;
    const auto known = std::ranges::find_if(entries_, [&](const Entry &each) {
        return each.name == name && each.path == path;
    });
    if (known != entries_.end()) {
        readLater(*known);
        return true;
    }
    if (entries_.size() >= mostItems) {
        return false;
    }
    Entry &entry = entries_.emplace_back();
    entry.item.number = ++lastNumber_;
    entry.name = name;
    entry.path = path;
    // It is read once the name is there, which it tells also when it was already.
    entry.watch = g_bus_watch_name_on_connection(
        bus_,
        name.c_str(),
        G_BUS_NAME_WATCHER_FLAGS_NONE,
        [](GDBusConnection *, const char *name, const char *owner, gpointer data) {
            auto &self = *static_cast<TrayService *>(data);
            for (Entry &entry : self.entries_) {
                if (entry.name == name) {
                    entry.owner = owner;
                    self.readLater(entry);
                }
            }
        },
        [](GDBusConnection *, const char *name, gpointer data) {
            static_cast<TrayService *>(data)->removeAll(name);
        },
        this,
        nullptr
    );
    tell("StatusNotifierItemRegistered", entry);
    return true;
}

void TrayService::removeAll(const std::string &name) {
    std::erase_if(entries_, [&](const Entry &entry) {
        if (entry.name != name) {
            return false;
        }
        g_bus_unwatch_name(entry.watch);
        tell("StatusNotifierItemUnregistered", entry);
        return true;
    });
    publish();
}

TrayService::Entry *TrayService::find(uint32_t number) {
    const auto entry =
        std::ranges::find_if(entries_, [&](const Entry &each) { return each.item.number == number; });
    return entry == entries_.end() ? nullptr : &*entry;
}

void TrayService::readLater(Entry &entry) {
    if (std::exchange(entry.isReading, true)) {
        return;
    }
    perform(
        [this, number = entry.item.number] {
            Entry *entry = find(number);
            if (!entry) {
                return;
            }
            entry->isReading = false;
            dbus::call(
                bus_,
                {entry->name.c_str(), entry->path, "org.freedesktop.DBus.Properties"},
                "GetAll",
                g_variant_new("(s)", itemInterface),
                ending(),
                [this, number](GVariant *reply) {
                    Entry *entry = find(number);
                    if (entry && reply && g_variant_is_of_type(reply, G_VARIANT_TYPE("(a{sv})"))) {
                        const dbus::Value properties(g_variant_get_child_value(reply, 0));
                        read(*entry, properties.get());
                    }
                }
            );
        },
        gatherInMilliseconds
    );
}

void TrayService::read(Entry &entry, GVariant *properties) {
    const auto property = [&](const std::string &name) {
        return dbus::Value(g_variant_lookup_value(properties, name.c_str(), nullptr));
    };
    const auto text = [&](const std::string &name) { return dbus::text(property(name).get()); };

    const std::string status = text("Status");
    entry.isShown = status != "Passive";
    std::string name = text("Title");
    if (const auto tip = property("ToolTip");
        name.empty() && tip && g_variant_is_of_type(tip.get(), G_VARIANT_TYPE("(sa(iiay)ss)"))) {
        name = dbus::text(dbus::Value(g_variant_get_child_value(tip.get(), 2)).get());
    }
    entry.item.name = dbus::cut((name.empty() ? text("Id") : name).c_str(), longestText);
    const auto isOnlyMenu = property("ItemIsMenu");
    entry.item.canOpen = isOnlyMenu && !dbus::isTrue(isOnlyMenu.get());

    const auto picture = [&](const std::string &kind) {
        const auto image = themeIcon(text(kind + "Name"), text("IconThemePath"));
        return image ? image : sentIcon(property(kind + "Pixmap").get());
    };
    auto image = status == "NeedsAttention" ? picture("AttentionIcon") : nullptr;
    if (!image) {
        image = picture("Icon");
    }
    if (!image) {
        std::vector<std::string> names{text("Id"), text("Title")};
        std::erase(names, "");
        image = applicationIcon(names);
    }
    entry.item.icon = image ? headerIcon(image) : nullptr;

    const std::string menu = text("Menu");
    if (menu != entry.menu) {
        entry.menu = menu;
        entry.item.rows.clear();
        // Some fill it only when it is going to be seen, and without rows it would not be.
        show(entry.item.number, 0);
    }
    publish();
}

void TrayService::readMenuLater(Entry &entry) {
    if (std::exchange(entry.isReadingMenu, true)) {
        return;
    }
    perform(
        [this, number = entry.item.number] {
            if (Entry *entry = find(number)) {
                entry->isReadingMenu = false;
                readMenu(*entry);
            }
        },
        gatherInMilliseconds
    );
}

void TrayService::readMenu(const Entry &entry) {
    if (!g_variant_is_object_path(entry.menu.c_str())) {
        return;
    }
    dbus::call(
        bus_,
        {entry.name.c_str(), entry.menu, menuInterface},
        "GetLayout",
        g_variant_new("(iias)", 0, -1, nullptr),
        ending(),
        [this, number = entry.item.number](GVariant *reply) {
            Entry *entry = find(number);
            if (entry && reply && g_variant_is_of_type(reply, G_VARIANT_TYPE("(u(ia{sv}av))"))) {
                g_autoptr(GVariant) rows = nullptr;
                g_variant_get(reply, "(u(i@a{sv}@av))", nullptr, nullptr, nullptr, &rows);
                entry->item.rows = sentRows(rows);
                publish();
            }
        }
    );
}

void TrayService::callMenu(const Entry &entry, const char *method, GVariant *arguments) {
    const dbus::Value held(g_variant_ref_sink(arguments));
    if (g_variant_is_object_path(entry.menu.c_str())) {
        dbus::call(bus_, {entry.name.c_str(), entry.menu, menuInterface}, method, held.get(), ending());
    }
}

void TrayService::activate(uint32_t item) {
    perform([this, item] {
        if (const Entry *entry = find(item)) {
            dbus::call(
                bus_,
                {entry->name.c_str(), entry->path, itemInterface},
                "Activate",
                g_variant_new("(ii)", 0, 0),
                ending()
            );
        }
    });
}

void TrayService::show(uint32_t item, int row) {
    perform([this, item, row] {
        if (const Entry *entry = find(item)) {
            callMenu(*entry, "AboutToShow", g_variant_new("(i)", row));
            // Whatever it answers, since not all of them say that it changed.
            readMenu(*entry);
        }
    });
}

void TrayService::choose(uint32_t item, int row) {
    perform([this, item, row] {
        if (const Entry *entry = find(item)) {
            callMenu(*entry, "Event", g_variant_new("(isvu)", row, "clicked", g_variant_new_int32(0), 0U));
        }
    });
}

void TrayService::tell(const char *signal, const Entry &entry) const {
    g_dbus_connection_emit_signal(
        bus_,
        nullptr,
        watcherPath,
        watcherName,
        signal,
        g_variant_new("(s)", (entry.name + entry.path).c_str()),
        nullptr
    );
}

void TrayService::publish() const {
    std::vector<TrayItem> all;
    for (const Entry &each : entries_) {
        if (each.isShown) {
            all.push_back(each.item);
        }
    }
    performOnMainThread([handler = handler_, all = std::move(all)] { (*handler)(all); });
}

} // namespace dewmorph
