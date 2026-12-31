//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Drives/DriveService.h"
#include "Language/Language.h"
#include "Services/DBus.h"
#include <algorithm>

namespace dewmorph {
namespace {

constexpr const char *udisks = "org.freedesktop.UDisks2";
constexpr const char *udisksPath = "/org/freedesktop/UDisks2";
constexpr const char *driveInterface = "org.freedesktop.UDisks2.Drive";
constexpr const char *blockInterface = "org.freedesktop.UDisks2.Block";
constexpr const char *filesystemInterface = "org.freedesktop.UDisks2.Filesystem";

// What was written may take minutes to get to a slow one.
constexpr int noTimeout = G_MAXINT;

struct Volume {
    std::string path;
    std::string label;
    uint64_t size = 0;
    bool isMounted = false;
};

// The largest one first.
std::vector<Volume> volumesOf(const dbus::ManagedObjects &objects, const std::string &drive) {
    std::vector<Volume> all;
    objects.forEach(blockInterface, [&](GDBusProxy *block) {
        if (dbus::text(dbus::property(block, "Drive").get()) != drive ||
            dbus::isTrue(dbus::property(block, "HintIgnore").get()) ||
            dbus::isTrue(dbus::property(block, "HintSystem").get())) {
            return;
        }
        const std::string path = g_dbus_proxy_get_object_path(block);
        const auto files = objects.find(path, filesystemInterface);
        if (!files) {
            return;
        }
        const auto points = dbus::property(files.get(), "MountPoints");
        const auto size = dbus::property(block, "Size");
        all.push_back(
            {path,
             dbus::text(dbus::property(block, "IdLabel").get()),
             size && g_variant_is_of_type(size.get(), G_VARIANT_TYPE_UINT64)
                 ? g_variant_get_uint64(size.get())
                 : 0,
             points && g_variant_is_container(points.get()) && g_variant_n_children(points.get()) > 0}
        );
    });
    std::ranges::sort(all, [](const Volume &one, const Volume &other) {
        return std::tuple(other.size, one.path) < std::tuple(one.size, other.path);
    });
    return all;
}

// Whether an encrypted part of it is open, which is not among its volumes.
bool hasOpenSecret(const dbus::ManagedObjects &objects, const std::string &drive) {
    bool isOpen = false;
    objects.forEach(blockInterface, [&](GDBusProxy *block) {
        const auto behind = dbus::text(dbus::property(block, "CryptoBackingDevice").get());
        const auto proxy = behind.size() > 1 ? objects.find(behind, blockInterface) : nullptr;
        isOpen = isOpen || (proxy && dbus::text(dbus::property(proxy.get(), "Drive").get()) == drive);
    });
    return isOpen;
}

std::string nameOf(GDBusProxy *drive) {
    const auto model = dbus::text(dbus::property(drive, "Model").get());
    const auto name = model.empty() ? dbus::text(dbus::property(drive, "Vendor").get()) : model;
    return name.empty() ? tr("Disk") : name;
}

} // namespace

struct DriveService::Connection {
    GDBusConnection *bus = nullptr;
    // Null until UDisks runs.
    std::unique_ptr<dbus::ManagedObjects> objects;
};

DriveService::DriveService(Handlers handlers) : handlers_(std::make_shared<Handlers>(std::move(handlers))) {}

DriveService::~DriveService() = default;

void DriveService::open(GDBusConnection *bus) {
    connection_ = std::make_unique<Connection>();
    connection_->bus = bus;
    // Nothing else may have started it, and what is plugged in by then is not new.
    dbus::call(
        bus,
        {udisks, udisksPath, "org.freedesktop.DBus.Peer"},
        "Ping",
        nullptr,
        ending(),
        [this](GVariant *reply) {
            if (reply && connection_) {
                connection_->objects = std::make_unique<dbus::ManagedObjects>(
                    connection_->bus, udisks, udisksPath, ending(), [this] { read(); }
                );
            }
        }
    );
}

void DriveService::close() {
    connection_.reset();
    ejecting_.clear();
    ejected_.clear();
    read();
}

void DriveService::read() {
    std::vector<Drive> drives;
    std::set<std::string> ejected;
    if (connection_ && connection_->objects) {
        const dbus::ManagedObjects &objects = *connection_->objects;
        objects.forEach(driveInterface, [&](GDBusProxy *proxy) {
            const auto bus = dbus::text(dbus::property(proxy, "ConnectionBus").get());
            if (bus != "usb" && bus != "sdio" && bus != "ieee1394") {
                return;
            }
            const std::string path = g_dbus_proxy_get_object_path(proxy);
            const auto volumes = volumesOf(objects, path);
            if (volumes.empty()) {
                return;
            }
            if (ejected_.contains(path)) {
                ejected.insert(path);
                return;
            }
            uint64_t size = 0;
            for (const Volume &volume : volumes) {
                size += volume.size;
            }
            const std::string &label = volumes.front().label;
            drives.push_back({path, label.empty() ? nameOf(proxy) : label, size, ejecting_.contains(path)});
        });
        std::ranges::sort(drives, {}, &Drive::path);
    }
    // A reader keeps its place without its card, and the next one is another.
    ejected_ = std::move(ejected);
    if (drives != drives_) {
        drives_ = drives;
        performOnMainThread([handlers = handlers_, drives = std::move(drives)] {
            handlers->changed(drives);
        });
    }
}

void DriveService::show(std::string drive) {
    perform([this, drive = std::move(drive)] {
        if (!connection_ || !connection_->objects || ejecting_.contains(drive)) {
            return;
        }
        // shortcut: only the largest part of it; show the others when a disk with more is used.
        const auto volumes = volumesOf(*connection_->objects, drive);
        if (volumes.empty()) {
            return;
        }
        const auto tell = [this](const char *folder) {
            performOnMainThread([handlers = handlers_, folder = std::filesystem::path(folder)] {
                handlers->opened(folder);
            });
        };
        const std::string &volume = volumes.front().path;
        if (volumes.front().isMounted) {
            const auto files = connection_->objects->find(volume, filesystemInterface);
            const auto points = dbus::property(files.get(), "MountPoints");
            const dbus::Value first(g_variant_get_child_value(points.get(), 0));
            tell(g_variant_get_bytestring(first.get()));
            return;
        }
        GVariantBuilder options;
        g_variant_builder_init(&options, G_VARIANT_TYPE_VARDICT);
        dbus::call(
            connection_->bus,
            {udisks, volume, filesystemInterface},
            "Mount",
            g_variant_new("(a{sv})", &options),
            ending(),
            [tell](GVariant *reply) {
                if (reply) {
                    const dbus::Value folder(g_variant_get_child_value(reply, 0));
                    tell(g_variant_get_string(folder.get(), nullptr));
                }
            },
            noTimeout
        );
    });
}

void DriveService::eject(std::string drive) {
    perform([this, drive = std::move(drive)] {
        if (!connection_ || !connection_->objects || !ejecting_.insert(drive).second) {
            return;
        }
        read();
        std::vector<std::string> mounted;
        for (const Volume &volume : volumesOf(*connection_->objects, drive)) {
            if (volume.isMounted) {
                mounted.push_back(volume.path);
            }
        }
        if (hasOpenSecret(*connection_->objects, drive)) {
            finish(drive, false);
        } else {
            unmount(drive, std::move(mounted));
        }
    });
}

void DriveService::unmount(const std::string &drive, std::vector<std::string> volumes) {
    if (volumes.empty()) {
        turnOff(drive);
        return;
    }
    const std::string volume = volumes.back();
    volumes.pop_back();
    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE_VARDICT);
    dbus::call(
        connection_->bus,
        {udisks, volume, filesystemInterface},
        "Unmount",
        g_variant_new("(a{sv})", &options),
        ending(),
        [this, drive, volumes = std::move(volumes)](GVariant *reply) {
            if (reply && connection_) {
                unmount(drive, volumes);
            } else {
                finish(drive, false);
            }
        },
        noTimeout
    );
}

void DriveService::turnOff(const std::string &drive) {
    const auto proxy = connection_->objects->find(drive, driveInterface);
    const auto can = [&](const char *what) {
        return proxy && dbus::isTrue(dbus::property(proxy.get(), what).get());
    };
    // A card in a reader of the computer has neither, and nothing uses it by now.
    const char *method = can("CanPowerOff") ? "PowerOff" : can("Ejectable") ? "Eject" : nullptr;
    if (!method) {
        finish(drive, true);
        return;
    }
    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE_VARDICT);
    dbus::call(
        connection_->bus,
        {udisks, drive, driveInterface},
        method,
        g_variant_new("(a{sv})", &options),
        ending(),
        [this, drive](GVariant *reply) { finish(drive, reply != nullptr); },
        noTimeout
    );
}

void DriveService::finish(const std::string &drive, bool isSafe) {
    // The bus went away meanwhile, and nobody knows.
    if (!ejecting_.erase(drive)) {
        return;
    }
    if (isSafe) {
        ejected_.insert(drive);
    }
    read();
    performOnMainThread([handlers = handlers_, isSafe] { handlers->ejected(isSafe); });
}

} // namespace dewmorph
