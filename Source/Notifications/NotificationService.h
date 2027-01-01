//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Services/SystemBus.h"
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace dewmorph {

// What a program tells.
struct Notification {
    struct Action {
        std::string key;
        std::string title;

        bool operator==(const Action &) const = default;
    };

    uint32_t id = 0;
    // Higher than that of all that came before it, also when it takes the place of one.
    uint64_t arrival = 0;
    // As people call the program, and the name of its entry in the menus, or its own when it gives none.
    std::string application{};
    std::string entry{};
    std::string title{};
    std::string text{};
    // Of what it tells, or of the program. Null when there is none.
    std::shared_ptr<const morphglass::Image> image{};
    std::chrono::local_seconds time{};
    // Its buttons. What a press on itself does is not one of them.
    std::vector<Action> actions{};
    // How long it is over the windows, in seconds. 0 is until it is answered.
    double duration = 0;
    // Whether it is gone after that.
    bool isTransient = false;
    // Whether it comes even when one is not to be disturbed.
    bool isUrgent = false;
    // Of the specification, such as `call.incoming`. Most say none.
    std::string category{};
    // The program that sent it and those that started it, to know its window from others of the same kind.
    std::vector<uint32_t> processes{};
};

struct NotificationActions {
    // What a press on it does, which goes to its program.
    std::function<void(const Notification &)> open;
    // One of its buttons.
    std::function<void(uint32_t id, const std::string &action)> invoke;
    std::function<void(uint32_t id)> remove;
    // Of one that is transient, once it was seen.
    std::function<void(uint32_t id)> expire;
    std::function<void()> removeAll;
};

// Without the marks that some programs write in it although this says that it takes none.
std::string plainText(std::string_view text);

// The picture that a program sends with a notification, (iiibiiay), or null when it is not what it says.
std::shared_ptr<const morphglass::Image> sentPicture(GVariant *value);

// Where the programs of the session send their notifications, as the specification of freedesktop.org says.
// It is on the bus of the session. When another program does this already, it starts when that one ends.
class NotificationService final : public SystemService {
    public:
    // Called on the main thread with all there are, the newest first.
    using Handler = std::function<void(const std::vector<Notification> &)>;

    explicit NotificationService(Handler changed);

    // The key of a press on the notification itself.
    static constexpr const char *defaultAction = "default";

    // Tells its program, if it knows of the action, and takes the notification away unless it asked to stay.
    void invoke(uint32_t id, std::string action);

    void remove(uint32_t id) {
        takeLater(id, Reason::Dismissed);
    }

    void expire(uint32_t id) {
        takeLater(id, Reason::Expired);
    }

    void removeAll();

    // One of the shell's own, with its title and its text. A press on it calls `opened` on the main thread.
    void post(Notification notification, std::function<void()> opened);

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    enum class Reason : uint32_t { Expired = 1, Dismissed = 2, Closed = 3 };

    struct Entry {
        Notification notification;
        // None for those of the shell, and for one that was kept from another time.
        std::string sender;
        std::function<void()> opened{};
        std::vector<std::string> keys;
        bool isResident = false;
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

    uint32_t add(GVariant *arguments, const char *sender);

    // A file, or a name in the theme of icons or of a program.
    std::shared_ptr<const morphglass::Image> picture(const std::string &source);

    std::vector<Entry>::iterator find(uint32_t id);

    // To be published after it.
    void take(std::vector<Entry>::iterator entry, Reason reason);

    void takeLater(uint32_t id, Reason reason);

    void tell(const Entry &entry, const char *signal, GVariant *arguments) const;

    void publish() const;

    const std::shared_ptr<Handler> handler_;
    GDBusConnection *bus_ = nullptr;
    unsigned object_ = 0;
    unsigned name_ = 0;
    // The newest first.
    std::vector<Entry> entries_;
    uint32_t lastId_ = 0;
    uint64_t arrivals_ = 0;
    // To look for one goes through all the programs there are.
    std::map<std::string, std::string> names_;
    std::map<std::string, std::shared_ptr<const morphglass::Image>> icons_;
};

} // namespace dewmorph
