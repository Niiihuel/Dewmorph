//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// How it talks to WirePlumber, and which streams are of applications, come from Noctalia's WirePlumberMixer
// and PipeWireService. Copyright (c) 2026 Noctalia Authors, MIT: see Licenses/Noctalia.txt.

#include "Audio/AudioService.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <thread>
#include <utility>
#include <wp/wp.h>
#include <pipewire/core.h>

namespace dewmorph {
namespace {

constexpr guint retryDelay = 2000;

// The scale of the mixer that is even to the ear, which the other mixers show.
constexpr int cubicScale = 1;

struct Message {
    std::weak_ptr<AudioService::Handler> handler;
    AudioState state;
};

void deliver(void *data) {
    const std::unique_ptr<Message> message(static_cast<Message *>(data));
    if (const auto handler = message->handler.lock()) {
        (*handler)(message->state);
    }
}

std::string property(WpPipewireObject *node, const char *key) {
    const char *value = wp_pipewire_object_get_property(node, key);
    return value ? value : "";
}

// Not the filters and loopbacks that also play into the output.
bool isApplication(WpPipewireObject *node) {
    if (!property(node, "node.link-group").empty() || property(node, "node.passive") == "true") {
        return false;
    }
    const bool hasTarget = !property(node, "target.object").empty() || !property(node, "node.target").empty();
    return !hasTarget || !property(node, "application.name").empty() ||
           !property(node, "application.id").empty() || !property(node, "application.process.binary").empty();
}

AudioStream describe(WpPipewireObject *node) {
    AudioStream stream;
    for (const char *key :
         {"application.name", "node.description", "application.process.binary", "node.name"}) {
        if (stream.name = property(node, key); !stream.name.empty()) {
            break;
        }
    }
    for (const char *key :
         {"application.icon-name", "application.id", "application.process.binary", "application.name"}) {
        if (auto name = property(node, key); !name.empty()) {
            stream.iconNames.push_back(std::move(name));
        }
    }
    return stream;
}

} // namespace

class AudioService::Connection {
    public:
    explicit Connection(Handler changed)
        : handler_(std::make_shared<Handler>(std::move(changed))), context_(g_main_context_new()),
          loop_(g_main_loop_new(context_, FALSE)), thread_([this] { run(); }) {}

    ~Connection() {
        ends_ = true;
        perform([this] { g_main_loop_quit(loop_); });
        thread_.join();
        g_main_loop_unref(loop_);
        g_main_context_unref(context_);
    }

    void setVolume(std::vector<uint32_t> nodes, double volume) {
        perform([this, nodes = std::move(nodes), volume] {
            for (const uint32_t node : nodes) {
                write(node, volume);
            }
        });
    }

    private:
    // On the thread. Always through the loop, which also waits for work that came before it ran.
    void perform(std::function<void()> work, guint delay = 0) {
        GSource *source = delay ? g_timeout_source_new(delay) : g_idle_source_new();
        g_source_set_priority(source, G_PRIORITY_DEFAULT);
        g_source_set_callback(
            source,
            [](gpointer data) -> gboolean {
                (*static_cast<std::function<void()> *>(data))();
                return G_SOURCE_REMOVE;
            },
            new std::function<void()>(std::move(work)),
            [](gpointer data) { delete static_cast<std::function<void()> *>(data); }
        );
        g_source_attach(source, context_);
        g_source_unref(source);
    }

    void run() {
        // What WirePlumber starts reports to the context that is the thread's own.
        g_main_context_push_thread_default(context_);
        wp_init(static_cast<WpInitFlags>(WP_INIT_PIPEWIRE | WP_INIT_SPA_TYPES));
        while (!ends_) {
            if (open()) {
                g_main_loop_run(loop_);
            }
            close();
            if (!ends_) {
                publish();
                perform([this] { g_main_loop_quit(loop_); }, retryDelay);
                g_main_loop_run(loop_);
            }
        }
        g_main_context_pop_thread_default(context_);
    }

    bool open() {
        cancellable_ = g_cancellable_new();
        // The module would change the limits of the whole process, for sound that this does not play.
        core_ = wp_core_new(context_, nullptr, wp_properties_new("module.rt", "false", nullptr));
        if (!core_) {
            return false;
        }
        g_signal_connect_swapped(core_, "disconnected", G_CALLBACK(g_main_loop_quit), loop_);
        if (!wp_core_connect(core_)) {
            return false;
        }
        nodes_ = wp_object_manager_new();
        for (const char *mediaClass : {"Audio/Sink", "Stream/Output/Audio"}) {
            wp_object_manager_add_interest(
                nodes_,
                WP_TYPE_NODE,
                WP_CONSTRAINT_TYPE_PW_GLOBAL_PROPERTY,
                "media.class",
                "=s",
                mediaClass,
                nullptr
            );
        }
        wp_object_manager_request_object_features(nodes_, WP_TYPE_NODE, WP_PIPEWIRE_OBJECT_FEATURES_MINIMAL);
        g_signal_connect_swapped(nodes_, "objects-changed", G_CALLBACK(changed), this);
        wp_core_install_object_manager(core_, nodes_);
        load("libwireplumber-module-mixer-api", mixerLoaded);
        load("libwireplumber-module-default-nodes-api", defaultsLoaded);
        return true;
    }

    void close() {
        g_cancellable_cancel(cancellable_);
        g_clear_object(&cancellable_);
        for (WpPlugin **plugin : {&mixer_, &defaults_}) {
            if (*plugin) {
                g_signal_handlers_disconnect_by_data(*plugin, this);
                g_clear_object(plugin);
            }
        }
        if (nodes_) {
            g_signal_handlers_disconnect_by_data(nodes_, this);
            g_clear_object(&nodes_);
        }
        if (core_) {
            g_signal_handlers_disconnect_by_data(core_, loop_);
            if (wp_core_is_connected(core_)) {
                wp_core_disconnect(core_);
            }
            g_clear_object(&core_);
        }
    }

    void load(const char *module, GAsyncReadyCallback loaded) {
        wp_core_load_component(core_, module, "module", nullptr, nullptr, cancellable_, loaded, this);
    }

    // What was cancelled is of a connection that is gone.
    static bool succeeded(gboolean result, GError *error, const char *what) {
        if (!result && !g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
            std::fprintf(stderr, "Dewmorph: no %s: %s\n", what, error ? error->message : "unknown error");
        }
        g_clear_error(&error);
        return result;
    }

    static void mixerLoaded(GObject *core, GAsyncResult *result, gpointer data) {
        static_cast<Connection *>(data)->activate(core, result, "mixer-api", &Connection::mixer_);
    }

    static void defaultsLoaded(GObject *core, GAsyncResult *result, gpointer data) {
        static_cast<Connection *>(data)->activate(core, result, "default-nodes-api", &Connection::defaults_);
    }

    void activate(GObject *core, GAsyncResult *result, const char *name, WpPlugin *Connection::*plugin) {
        GError *error = nullptr;
        const gboolean loaded = wp_core_load_component_finish(WP_CORE(core), result, &error);
        if (!succeeded(loaded, error, name) || core != G_OBJECT(core_)) {
            return;
        }
        this->*plugin = wp_plugin_find(core_, name);
        if (this->*plugin) {
            wp_object_activate(
                WP_OBJECT(this->*plugin), WP_PLUGIN_FEATURE_ENABLED, cancellable_, activated, this
            );
        }
    }

    static void activated(GObject *plugin, GAsyncResult *result, gpointer data) {
        GError *error = nullptr;
        const gboolean active = wp_object_activate_finish(WP_OBJECT(plugin), result, &error);
        auto &self = *static_cast<Connection *>(data);
        if (!succeeded(active, error, "volume control") ||
            (plugin != G_OBJECT(self.mixer_) && plugin != G_OBJECT(self.defaults_))) {
            return;
        }
        if (plugin == G_OBJECT(self.mixer_)) {
            g_object_set(plugin, "scale", cubicScale, nullptr);
        }
        g_signal_connect_swapped(plugin, "changed", G_CALLBACK(changed), data);
        changed(&self);
    }

    // Changes come in bursts, and one look at the end is enough.
    static void changed(Connection *self) {
        if (!std::exchange(self->publishes_, true)) {
            self->perform([self] {
                self->publishes_ = false;
                self->publish();
            });
        }
    }

    bool isActive(WpPlugin *plugin) const {
        return plugin && (wp_object_get_active_features(WP_OBJECT(plugin)) & WP_PLUGIN_FEATURE_ENABLED);
    }

    void publish() {
        AudioState state = read();
        if (state == published_) {
            return;
        }
        published_ = state;
        auto message = std::make_unique<Message>(handler_, std::move(state));
        if (SDL_RunOnMainThread(deliver, message.get(), false)) {
            // `deliver` has it now.
            (void)message.release();
        }
    }

    AudioState read() {
        AudioState state;
        if (!nodes_ || !isActive(mixer_) || !isActive(defaults_)) {
            return state;
        }
        guint output = PW_ID_ANY;
        g_signal_emit_by_name(defaults_, "get-default-node", "Audio/Sink", &output);

        // In an order that does not change while they sound.
        std::vector<std::pair<uint32_t, WpPipewireObject *>> nodes;
        g_autoptr(WpIterator) iterator = wp_object_manager_new_iterator(nodes_);
        g_auto(GValue) value = G_VALUE_INIT;
        for (; wp_iterator_next(iterator, &value); g_value_unset(&value)) {
            // The manager keeps it.
            auto *node = static_cast<WpPipewireObject *>(g_value_get_object(&value));
            nodes.emplace_back(wp_proxy_get_bound_id(WP_PROXY(node)), node);
        }
        std::sort(nodes.begin(), nodes.end());

        for (const auto &[id, node] : nodes) {
            const bool isOutput = id == output;
            if (!isOutput && (property(node, "media.class") == "Audio/Sink" || !isApplication(node))) {
                continue;
            }
            AudioStream stream = describe(node);
            stream.nodes = {id};
            if (!readVolume(id, stream)) {
                continue;
            }
            if (isOutput) {
                state.output = std::move(stream);
                continue;
            }
            const auto same = std::find_if(
                state.applications.begin(), state.applications.end(), [&](const AudioStream &other) {
                    return other.name == stream.name;
                }
            );
            if (same == state.applications.end()) {
                state.applications.push_back(std::move(stream));
            } else {
                same->nodes.push_back(id);
                same->volume = std::max(same->volume, stream.volume);
                same->muted = same->muted && stream.muted;
            }
        }
        return state;
    }

    bool readVolume(uint32_t node, AudioStream &stream) {
        g_autoptr(GVariant) volume = nullptr;
        g_signal_emit_by_name(mixer_, "get-volume", node, &volume);
        gboolean muted = FALSE;
        if (!volume || !g_variant_lookup(volume, "volume", "d", &stream.volume)) {
            return false;
        }
        g_variant_lookup(volume, "mute", "b", &muted);
        stream.muted = muted;
        return true;
    }

    void write(uint32_t node, double volume) {
        if (!isActive(mixer_)) {
            return;
        }
        GVariantBuilder builder;
        g_variant_builder_init(&builder, G_VARIANT_TYPE_VARDICT);
        g_variant_builder_add(&builder, "{sv}", "volume", g_variant_new_double(volume));
        g_variant_builder_add(&builder, "{sv}", "mute", g_variant_new_boolean(FALSE));
        g_autoptr(GVariant) values = g_variant_ref_sink(g_variant_builder_end(&builder));
        gboolean done = FALSE;
        g_signal_emit_by_name(mixer_, "set-volume", node, values, &done);
    }

    // Of the main thread, which gets nothing more once this is gone.
    const std::shared_ptr<Handler> handler_;
    GMainContext *const context_;
    GMainLoop *const loop_;
    std::atomic<bool> ends_ = false;

    // Of the thread.
    GCancellable *cancellable_ = nullptr;
    WpCore *core_ = nullptr;
    WpObjectManager *nodes_ = nullptr;
    WpPlugin *mixer_ = nullptr;
    WpPlugin *defaults_ = nullptr;
    bool publishes_ = false;
    AudioState published_;

    // Last, since it uses the rest.
    std::thread thread_;
};

AudioService::AudioService(Handler changed) : connection_(std::make_unique<Connection>(std::move(changed))) {}

AudioService::~AudioService() = default;

void AudioService::setVolume(std::vector<uint32_t> nodes, double volume) {
    connection_->setVolume(std::move(nodes), volume);
}

} // namespace dewmorph
