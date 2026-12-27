//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// Which players and songs count, and how each player is asked to move in a song, come from Noctalia's
// MprisService. Copyright (c) 2026 Noctalia Authors, MIT: see Licenses/Noctalia.txt.

#include "Media/MediaService.h"
#include "Services/ServiceLoop.h"
#include <algorithm>
#include <cmath>
#include <gio/gio.h>
#include <limits>
#include <map>
#include <optional>
#include <string_view>
#include <thread>

namespace dewmorph {
namespace {

constexpr const char *prefix = "org.mpris.MediaPlayer2";
constexpr const char *path = "/org/mpris/MediaPlayer2";
constexpr const char *playerInterface = "org.mpris.MediaPlayer2.Player";
constexpr const char *busName = "org.freedesktop.DBus";
constexpr const char *propertiesInterface = "org.freedesktop.DBus.Properties";

constexpr double microseconds = 1e6;
// How long a song that was paused is still what one listens to.
constexpr std::chrono::seconds recentTime{30};
// Some players tell a new song before they are in it.
constexpr unsigned secondLook = 1000;
// While a time is dragged.
constexpr unsigned seekInterval = 80;

using Value = std::unique_ptr<GVariant, decltype(&g_variant_unref)>;

std::string text(GVariant *value) {
    return value && (g_variant_is_of_type(value, G_VARIANT_TYPE_STRING) ||
                     g_variant_is_of_type(value, G_VARIANT_TYPE_OBJECT_PATH))
               ? g_variant_get_string(value, nullptr)
               : "";
}

// Players do not agree on the type of the numbers either.
double number(GVariant *value) {
    if (!value) {
        return 0;
    }
    switch (g_variant_classify(value)) {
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

std::string joined(GVariant *value) {
    if (!value || !g_variant_is_of_type(value, G_VARIANT_TYPE_STRING_ARRAY)) {
        return text(value);
    }
    g_autofree const char **parts = g_variant_get_strv(value, nullptr);
    std::string result;
    for (const char **part = parts; *part; ++part) {
        if (**part) {
            result += (result.empty() ? "" : ", ") + std::string(*part);
        }
    }
    return result;
}

} // namespace

double MediaItem::currentTime() const {
    const double passed = playing ? std::chrono::duration<double>(Clock::now() - positionTime).count() : 0;
    const double time = std::max(0.0, position + passed * speed);
    return duration > 0 ? std::min(time, duration) : time;
}

class MediaService::Connection {
    public:
    explicit Connection(Handler changed) : handler_(std::make_shared<Handler>(std::move(changed))) {
        loop_.start([this] { return open(); }, [this] { close(); });
    }

    ~Connection() {
        g_cancellable_cancel(ends_);
        loop_.stop();
        g_object_unref(ends_);
    }

    void call(const std::string &name, const char *method) {
        loop_.perform([this, name, method] {
            if (Player *player = find(name)) {
                call(*player, method, nullptr);
            }
        });
    }

    void seek(const std::string &name, double time) {
        loop_.perform([this, name, time] {
            Player *player = find(name);
            if (!player || !player->item.canSeek) {
                return;
            }
            // Only the last of those that come together.
            const bool waits = std::exchange(player->target, time).has_value();
            if (!waits) {
                loop_.perform([this, name] { seekToTarget(name); }, seekInterval);
            }
        });
    }

    private:
    struct Player {
        Connection *connection = nullptr;
        MediaItem item;
        std::string track;
        std::string artworkAddress;
        MediaItem::Clock::time_point started;
        MediaItem::Clock::time_point stopped;
        std::optional<double> target;
        GDBusProxy *proxy = nullptr;
        GCancellable *cancellable = g_cancellable_new();
        // Last, since it ends before the rest.
        std::jthread loader;

        Player() = default;

        Player(const Player &) = delete;

        ~Player() {
            g_cancellable_cancel(cancellable);
            g_object_unref(cancellable);
            if (proxy) {
                g_signal_handlers_disconnect_by_data(proxy, this);
                g_object_unref(proxy);
            }
        }
    };

    Player *find(const std::string &name) {
        const auto found = players_.find(name);
        return found != players_.end() && found->second->proxy ? found->second.get() : nullptr;
    }

    bool open() {
        // Its own connection: the one the libraries share ends the program with the bus.
        g_autofree char *address = g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SESSION, ends_, nullptr);
        if (address) {
            bus_ = g_dbus_connection_new_for_address_sync(
                address,
                static_cast<GDBusConnectionFlags>(
                    G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
                    G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION
                ),
                nullptr,
                ends_,
                nullptr
            );
        }
        if (!bus_) {
            return false;
        }
        g_signal_connect_swapped(
            bus_, "closed", G_CALLBACK(+[](Connection *self) { self->loop_.interrupt(); }), this
        );
        g_dbus_connection_signal_subscribe(
            bus_,
            busName,
            busName,
            "NameOwnerChanged",
            nullptr,
            prefix,
            G_DBUS_SIGNAL_FLAGS_MATCH_ARG0_NAMESPACE,
            [](auto *, auto *, auto *, auto *, auto *, GVariant *parameters, gpointer self) {
                const char *name = nullptr;
                const char *owner = nullptr;
                g_variant_get(parameters, "(&s&s&s)", &name, nullptr, &owner);
                static_cast<Connection *>(self)->setPresent(name, *owner);
            },
            this,
            nullptr
        );
        g_dbus_connection_call(
            bus_,
            busName,
            "/org/freedesktop/DBus",
            busName,
            "ListNames",
            nullptr,
            G_VARIANT_TYPE("(as)"),
            G_DBUS_CALL_FLAGS_NONE,
            -1,
            ends_,
            [](GObject *bus, GAsyncResult *result, gpointer self) {
                g_autoptr(GVariant) reply =
                    g_dbus_connection_call_finish(G_DBUS_CONNECTION(bus), result, nullptr);
                if (!reply) {
                    return;
                }
                g_autoptr(GVariantIter) names = nullptr;
                g_variant_get(reply, "(as)", &names);
                const char *name = nullptr;
                while (g_variant_iter_next(names, "&s", &name)) {
                    static_cast<Connection *>(self)->setPresent(name, true);
                }
            },
            this
        );
        return true;
    }

    void close() {
        players_.clear();
        if (bus_) {
            g_signal_handlers_disconnect_by_data(bus_, this);
            g_dbus_connection_close_sync(bus_, nullptr, nullptr);
            g_clear_object(&bus_);
        }
        publish();
    }

    void setPresent(const std::string &name, bool present) {
        // `playerctld` repeats what another player says.
        if (!name.starts_with(std::string(prefix) + '.') || name == std::string(prefix) + ".playerctld") {
            return;
        }
        // Also when another program takes the name.
        if (players_.erase(name)) {
            changed();
        }
        if (!present) {
            return;
        }
        auto &player = players_[name] = std::make_unique<Player>();
        player->connection = this;
        player->item.player = name;
        g_dbus_proxy_new(
            bus_,
            static_cast<GDBusProxyFlags>(
                G_DBUS_PROXY_FLAGS_GET_INVALIDATED_PROPERTIES | G_DBUS_PROXY_FLAGS_DO_NOT_AUTO_START
            ),
            nullptr,
            name.c_str(),
            path,
            playerInterface,
            player->cancellable,
            [](GObject *, GAsyncResult *result, gpointer data) {
                // A player that is gone cancelled this.
                if (GDBusProxy *proxy = g_dbus_proxy_new_finish(result, nullptr)) {
                    auto &player = *static_cast<Player *>(data);
                    player.proxy = proxy;
                    player.connection->meet(player);
                }
            },
            player.get()
        );
    }

    void meet(Player &player) {
        g_signal_connect_swapped(
            player.proxy,
            "g-properties-changed",
            G_CALLBACK(+[](Player *player) { player->connection->read(*player); }),
            &player
        );
        g_signal_connect(
            player.proxy,
            "g-signal",
            G_CALLBACK(+[](GDBusProxy *, char *, char *signal, GVariant *parameters, Player *player) {
                if (std::string_view(signal) == "Seeked" &&
                    g_variant_is_of_type(parameters, G_VARIANT_TYPE("(x)"))) {
                    gint64 position = 0;
                    g_variant_get(parameters, "(x)", &position);
                    player->connection->setPosition(*player, static_cast<double>(position) / microseconds);
                }
            }),
            &player
        );
        for (const char *name : {"DesktopEntry", "Identity"}) {
            get(player, prefix, name, [](Player &player, GVariant *value) {
                if (auto icon = text(value); !icon.empty()) {
                    player.item.iconNames.push_back(std::move(icon));
                    player.connection->changed();
                }
            });
        }
        read(player);
    }

    using Receiver = void (*)(Player &player, GVariant *value);

    void get(Player &player, const char *interface, const char *name, Receiver receiver) {
        struct Request {
            Player *player;
            Receiver receiver;
        };

        g_dbus_connection_call(
            bus_,
            player.item.player.c_str(),
            path,
            propertiesInterface,
            "Get",
            g_variant_new("(ss)", interface, name),
            G_VARIANT_TYPE("(v)"),
            G_DBUS_CALL_FLAGS_NO_AUTO_START,
            -1,
            player.cancellable,
            [](GObject *bus, GAsyncResult *result, gpointer data) {
                const std::unique_ptr<Request> request(static_cast<Request *>(data));
                g_autoptr(GVariant) reply =
                    g_dbus_connection_call_finish(G_DBUS_CONNECTION(bus), result, nullptr);
                if (reply) {
                    g_autoptr(GVariant) value = nullptr;
                    g_variant_get(reply, "(v)", &value);
                    request->receiver(*request->player, value);
                }
            },
            new Request{&player, receiver}
        );
    }

    void read(Player &player) {
        const auto property = [&](const char *name) {
            return Value(g_dbus_proxy_get_cached_property(player.proxy, name), g_variant_unref);
        };
        MediaItem &item = player.item;
        const auto now = MediaItem::Clock::now();
        // From here it goes on as it says now.
        item.position = item.currentTime();
        item.positionTime = now;
        const bool playing = text(property("PlaybackStatus").get()) == "Playing";
        const bool resumes = std::exchange(item.playing, playing) != playing;
        if (resumes) {
            (playing ? player.started : player.stopped) = now;
            if (!playing) {
                loop_.perform([this] { changed(); }, std::chrono::milliseconds(recentTime).count() + 100);
            }
        }
        // Some say that a paused song goes at no speed.
        const double speed = number(property("Rate").get());
        item.speed = speed > 0 ? speed : 1;
        const bool canControl = isTrue(property("CanControl").get());
        item.canSeek = canControl && isTrue(property("CanSeek").get());
        item.canGoNext = canControl && isTrue(property("CanGoNext").get());
        item.canGoPrevious = canControl && isTrue(property("CanGoPrevious").get());

        g_autoptr(GVariant) metadata = g_dbus_proxy_get_cached_property(player.proxy, "Metadata");
        const auto entry = [&](const char *name) {
            return Value(
                metadata && g_variant_is_of_type(metadata, G_VARIANT_TYPE_VARDICT)
                    ? g_variant_lookup_value(metadata, name, nullptr)
                    : nullptr,
                g_variant_unref
            );
        };
        auto track = text(entry("mpris:trackid").get());
        if (track.ends_with("/NoTrack")) {
            track.clear();
        }
        auto title = text(entry("xesam:title").get());
        auto artist = joined(entry("xesam:artist").get());
        const bool isAnother = track != player.track || title != item.title;
        if (isAnother) {
            item.position = 0;
        }
        player.track = std::move(track);
        item.title = std::move(title);
        item.artist = std::move(artist);
        const double length = number(entry("mpris:length").get());
        // What is live lasts for as long as the number can say.
        const bool isLive = length >= static_cast<double>(std::numeric_limits<gint64>::max()) / 1024;
        item.duration =
            isLive ? std::numeric_limits<double>::infinity() : std::max(0.0, length / microseconds);
        load(player, text(entry("mpris:artUrl").get()));
        if (isAnother || resumes) {
            askPosition(player);
            loop_.perform(
                [this, name = item.player] {
                    if (Player *player = find(name)) {
                        askPosition(*player);
                    }
                },
                secondLook
            );
        }
        changed();
    }

    void askPosition(Player &player) {
        get(player, playerInterface, "Position", [](Player &player, GVariant *value) {
            // While it is moved, it is where it is going.
            if (!player.target) {
                player.connection->setPosition(player, number(value) / microseconds);
            }
        });
    }

    void setPosition(Player &player, double position) {
        player.item.position = position;
        player.item.positionTime = MediaItem::Clock::now();
        changed();
    }

    void load(Player &player, std::string address) {
        if (address == player.artworkAddress) {
            return;
        }
        player.artworkAddress = address;
        if (address.empty()) {
            player.loader = {};
            player.item.artwork = nullptr;
            return;
        }
        // The picture there was stays until this one comes.
        player.loader = std::jthread([this, name = player.item.player, address](const std::stop_token &stop) {
            auto artwork = loadArtwork(address, stop);
            loop_.perform([this, name, address, artwork = std::move(artwork)] {
                if (Player *player = find(name); player && player->artworkAddress == address) {
                    player->item.artwork = artwork;
                    changed();
                }
            });
        });
    }

    void call(Player &player, const char *method, GVariant *parameters) {
        g_dbus_proxy_call(
            player.proxy, method, parameters, G_DBUS_CALL_FLAGS_NO_AUTO_START, -1, nullptr, nullptr, nullptr
        );
    }

    void seekToTarget(const std::string &name) {
        Player *player = find(name);
        if (!player || !player->target) {
            return;
        }
        const double time = *std::exchange(player->target, std::nullopt);
        const double offset = time - player->item.currentTime();
        // Spotify does not move to a place, only from where it is.
        if (player->track.empty() || name.find("spotify") != std::string::npos) {
            call(*player, "Seek", g_variant_new("(x)", static_cast<gint64>(offset * microseconds)));
        } else {
            const auto place = static_cast<gint64>(time * microseconds);
            call(*player, "SetPosition", g_variant_new("(ox)", player->track.c_str(), place));
        }
        setPosition(*player, time);
    }

    // Changes come in bursts, and one look at the end is enough.
    void changed() {
        if (!std::exchange(publishes_, true)) {
            loop_.perform([this] {
                publishes_ = false;
                publish();
            });
        }
    }

    void publish() {
        if (loop_.isStopping()) {
            return;
        }
        std::vector<Player *> players;
        for (const auto &[name, player] : players_) {
            // Before a song there is only a player that is open.
            if (!player->item.title.empty() || !player->item.artist.empty()) {
                players.push_back(player.get());
            }
        }
        std::ranges::stable_sort(players, std::greater(), [](const Player *player) {
            return std::pair(player->item.playing, player->started);
        });
        std::vector<MediaItem> items;
        const auto now = MediaItem::Clock::now();
        for (Player *player : players) {
            const bool stoppedNow =
                player->stopped != MediaItem::Clock::time_point() && now - player->stopped < recentTime;
            player->item.recent = player->item.playing || stoppedNow;
            items.push_back(player->item);
        }
        performOnMainThread([handler = std::weak_ptr(handler_), items = std::move(items)] {
            if (const auto changed = handler.lock()) {
                (*changed)(items);
            }
        });
    }

    // Of the main thread, which gets nothing more once this is gone.
    const std::shared_ptr<Handler> handler_;
    GCancellable *const ends_ = g_cancellable_new();
    ServiceLoop loop_;

    // Of the thread.
    GDBusConnection *bus_ = nullptr;
    std::map<std::string, std::unique_ptr<Player>> players_;
    bool publishes_ = false;
};

MediaService::MediaService(Handler changed) : connection_(std::make_unique<Connection>(std::move(changed))) {}

MediaService::~MediaService() = default;

void MediaService::setPlaying(const std::string &player, bool playing) {
    connection_->call(player, playing ? "Play" : "Pause");
}

void MediaService::skip(const std::string &player, bool forward) {
    connection_->call(player, forward ? "Next" : "Previous");
}

void MediaService::seek(const std::string &player, double time) {
    connection_->seek(player, time);
}

} // namespace dewmorph
