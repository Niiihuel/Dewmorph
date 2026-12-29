//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Services/SystemBus.h"
#include <functional>
#include <string>
#include <vector>

namespace dewmorph {

// What a program has in its menu.
struct TrayRow {
    int id = 0;
    std::string title{};
    // Between the others, with nothing in it.
    bool isLine = false;
    bool isEnabled = true;
    // Whether it can have a mark, and has it.
    bool isMarkable = false;
    bool isMarked = false;
    // Whether it opens `rows`, which its program may fill only then.
    bool isMenu = false;
    std::vector<TrayRow> rows{};
};

// The icon that a program adds to the header.
struct TrayItem {
    // Its own while Dewmorph runs: a program that comes again has another.
    uint32_t number = 0;
    std::string name{};
    // What the program calls it, which is the same the next time. Others may have the same one.
    std::string id{};
    // Of the program, or 0 when it is not known.
    uint32_t process = 0;
    // Null when it cannot be read.
    std::shared_ptr<const morphglass::Image> icon{};
    // Whether it says that it does something besides its menu.
    bool canOpen = false;
    std::vector<TrayRow> rows{};
};

struct TrayActions {
    // What a press on the icon does in other desktops, most often to show its window.
    std::function<void(uint32_t item)> open;
    // The rows of a row, or all with 0, are going to be seen.
    std::function<void(uint32_t item, int row)> show;
    std::function<void(uint32_t item, int row)> choose;
};

// The rows that a program sends, av of (ia{sv}av), without those that are hidden or not what they say.
std::vector<TrayRow> sentRows(GVariant *rows);

// The best for the header of the sizes that a program sends, a(iiay), or null when there is none.
std::shared_ptr<const morphglass::Image> sentIcon(GVariant *sizes);

// As tall as the others of the header, and of their color when it is of a single gray.
std::shared_ptr<const morphglass::Image> headerIcon(const std::shared_ptr<const morphglass::Image> &image);

// Where the programs of the session add their icons, as the StatusNotifierItem of KDE and freedesktop.org,
// with their menus as com.canonical.dbusmenu. It is on the bus of the session. When another program does this
// already, it starts when that one ends, and the programs come then.
class TrayService final : public SystemService {
    public:
    // Called on the main thread with all there are, in the order they came.
    using Handler = std::function<void(const std::vector<TrayItem> &)>;

    explicit TrayService(Handler changed);

    void activate(uint32_t item);

    void show(uint32_t item, int row);

    void choose(uint32_t item, int row);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    struct Entry {
        TrayItem item;
        std::string name;
        std::string path;
        // Of its menu, or empty.
        std::string menu;
        // Who has the name, whose signals come from there.
        std::string owner;
        unsigned watch = 0;
        // Whether it is known, and wants to be seen.
        bool isShown = false;
        bool isReading = false;
        bool isReadingMenu = false;
    };

    static void called(
        GDBusConnection *bus,
        const char *sender,
        const char *path,
        const char *interface,
        const char *method,
        GVariant *arguments,
        GDBusMethodInvocation *invocation,
        gpointer data
    );

    static GVariant *asked(
        GDBusConnection *bus,
        const char *sender,
        const char *path,
        const char *interface,
        const char *property,
        GError **error,
        gpointer data
    );

    static void signaled(
        GDBusConnection *bus,
        const char *sender,
        const char *path,
        const char *interface,
        const char *signal,
        GVariant *arguments,
        gpointer data
    );

    // False when it is not something to call, or there are too many.
    bool add(const std::string &service, const char *sender);

    // Those of a program that ended.
    void removeAll(const std::string &name);

    // Null once it is gone.
    Entry *find(uint32_t number);

    // A moment later, once for all that changes until then.
    void readLater(Entry &entry);

    void readMenuLater(Entry &entry);

    void readProcess(const Entry &entry);

    void read(Entry &entry, GVariant *properties);

    void readMenu(const Entry &entry);

    void callMenu(const Entry &entry, const char *method, GVariant *arguments);

    void tell(const char *signal, const Entry &entry) const;

    void publish() const;

    const std::shared_ptr<Handler> handler_;
    GDBusConnection *bus_ = nullptr;
    unsigned object_ = 0;
    unsigned name_ = 0;
    std::vector<unsigned> subscriptions_;
    uint32_t lastNumber_ = 0;
    std::vector<Entry> entries_;
};

} // namespace dewmorph
