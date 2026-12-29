//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// How it talks to WirePlumber, and which streams are of applications, come from Noctalia's WirePlumberMixer
// and PipeWireService. Copyright (c) 2026 Noctalia Authors, MIT: see Licenses/Noctalia.txt.

#include "Audio/AudioService.h"
#include "Applications/ApplicationIcon.h"
#include "Services/ServiceLoop.h"
#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <string_view>
#include <utility>
#include <wp/wp.h>
#include <pipewire/core.h>

namespace dewmorph {
namespace {

// The scale of the mixer that is even to the ear, which the other mixers show.
constexpr int cubicScale = 1;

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
    explicit Connection(Handler changed) : handler_(std::make_shared<Handler>(std::move(changed))) {
        loop_.start([this] { return open(); }, [this] { close(); });
    }

    ~Connection() {
        loop_.stop();
    }

    void setVolume(std::vector<uint32_t> nodes, double volume) {
        loop_.perform([this, nodes = std::move(nodes), volume] {
            for (const uint32_t node : nodes) {
                write(node, volume, false);
            }
        });
    }

    void setMuted(std::vector<uint32_t> nodes, bool isMuted) {
        loop_.perform([this, nodes = std::move(nodes), isMuted] {
            for (const uint32_t node : nodes) {
                write(node, {}, isMuted);
            }
        });
    }

    void setOutput(uint32_t node) {
        loop_.perform([this, node] {
            const std::string name = isActive(defaults_) ? outputNames_[node] : "";
            if (!name.empty()) {
                // As `wpctl set-default` does it.
                gboolean done = FALSE;
                g_signal_emit_by_name(
                    defaults_, "set-default-configured-node-name", "Audio/Sink", name.c_str(), &done
                );
            }
        });
    }

    private:
    bool open() {
        wp_init(static_cast<WpInitFlags>(WP_INIT_PIPEWIRE | WP_INIT_SPA_TYPES));
        cancellable_ = g_cancellable_new();
        // The module would change the limits of the whole process, for sound that this does not play.
        core_ = wp_core_new(loop_.context(), nullptr, wp_properties_new("module.rt", "false", nullptr));
        if (!core_) {
            return false;
        }
        g_signal_connect_swapped(
            core_, "disconnected", G_CALLBACK(+[](Connection *self) { self->loop_.interrupt(); }), this
        );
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
        captures_ = wp_object_manager_new();
        for (const char *mediaClass :
             {"Audio/Source*", "Audio/Duplex", "Video/Source*", "Stream/Input/Audio", "Stream/Input/Video"}) {
            wp_object_manager_add_interest(
                captures_,
                WP_TYPE_NODE,
                WP_CONSTRAINT_TYPE_PW_GLOBAL_PROPERTY,
                "media.class",
                "#s",
                mediaClass,
                nullptr
            );
        }
        wp_object_manager_add_interest(captures_, WP_TYPE_LINK, nullptr);
        for (const GType type : {WP_TYPE_NODE, WP_TYPE_LINK}) {
            wp_object_manager_request_object_features(captures_, type, WP_PIPEWIRE_OBJECT_FEATURES_MINIMAL);
        }
        g_signal_connect_swapped(captures_, "objects-changed", G_CALLBACK(changed), this);
        g_signal_connect(
            captures_,
            "object-added",
            G_CALLBACK(+[](WpObjectManager *, GObject *object, Connection *self) {
                if (WP_IS_LINK(object)) {
                    g_signal_connect_swapped(object, "state-changed", G_CALLBACK(changed), self);
                }
            }),
            this
        );
        wp_core_install_object_manager(core_, captures_);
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
        for (WpObjectManager **manager : {&nodes_, &captures_}) {
            if (*manager) {
                g_signal_handlers_disconnect_by_data(*manager, this);
                g_clear_object(manager);
            }
        }
        if (core_) {
            g_signal_handlers_disconnect_by_data(core_, this);
            if (wp_core_is_connected(core_)) {
                wp_core_disconnect(core_);
            }
            g_clear_object(&core_);
        }
        publish();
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
            self->loop_.perform([self] {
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
        if (state == published_ || loop_.isStopping()) {
            return;
        }
        published_ = state;
        performOnMainThread([handler = std::weak_ptr(handler_), state = std::move(state)] {
            if (const auto changed = handler.lock()) {
                (*changed)(state);
            }
        });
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

        outputNames_.clear();
        for (const auto &[id, node] : nodes) {
            const bool isOutput = id == output;
            if (property(node, "media.class") == "Audio/Sink") {
                outputNames_[id] = property(node, "node.name");
                state.outputs.push_back(
                    {id,
                     describe(node).name,
                     property(node, "device.icon-name"),
                     isOutput,
                     bluetoothAddress(outputNames_[id])}
                );
            }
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
        guint input = PW_ID_ANY;
        g_signal_emit_by_name(defaults_, "get-default-node", "Audio/Source", &input);
        if (AudioStream stream{.nodes = {input}, .name = "Microphone"};
            input != PW_ID_ANY && readVolume(input, stream)) {
            state.input = std::move(stream);
        }
        readCaptures(state);
        readInputs(state);
        return state;
    }

    void readInputs(AudioState &state) {
        g_autoptr(WpIterator) iterator =
            wp_object_manager_new_filtered_iterator(captures_, WP_TYPE_NODE, nullptr);
        g_auto(GValue) value = G_VALUE_INIT;
        for (; wp_iterator_next(iterator, &value); g_value_unset(&value)) {
            auto *node = static_cast<WpPipewireObject *>(g_value_get_object(&value));
            const std::string kind = property(node, "media.class");
            if (kind.starts_with("Audio/Source") || kind == "Audio/Duplex") {
                state.inputs.push_back({property(node, "node.name"), describe(node).name});
            }
        }
        std::ranges::sort(state.inputs, {}, &AudioInput::name);
    }

    // From the links that something runs through, since a stream does not say what it is of.
    void readCaptures(AudioState &state) {
        std::set<std::string> listeners;
        std::set<std::string> watchers;
        g_autoptr(WpIterator) iterator =
            wp_object_manager_new_filtered_iterator(captures_, WP_TYPE_LINK, nullptr);
        g_auto(GValue) value = G_VALUE_INIT;
        for (; wp_iterator_next(iterator, &value); g_value_unset(&value)) {
            auto *link = static_cast<WpLink *>(g_value_get_object(&value));
            if (wp_link_get_state(link, nullptr) != WP_LINK_STATE_ACTIVE) {
                continue;
            }
            guint32 ids[4]{};
            wp_link_get_linked_object_ids(link, &ids[0], &ids[1], &ids[2], &ids[3]);
            const auto node = [this](guint32 id) {
                return static_cast<WpPipewireObject *>(wp_object_manager_lookup(
                    captures_, WP_TYPE_NODE, WP_CONSTRAINT_TYPE_G_PROPERTY, "bound-id", "=u", id, nullptr
                ));
            };
            g_autoptr(WpPipewireObject) source = node(ids[0]);
            g_autoptr(WpPipewireObject) stream = node(ids[2]);
            if (!source || !stream || !isApplication(stream)) {
                continue;
            }
            const std::string kind = property(stream, "media.class");
            if (kind == "Stream/Input/Audio") {
                listeners.insert(programName(stream));
            } else if (kind == "Stream/Input/Video" && property(source, "media.role") == "Camera") {
                // The others are of screens.
                watchers.insert(programName(stream));
            }
        }
        state.listeners.assign(listeners.begin(), listeners.end());
        state.watchers.assign(watchers.begin(), watchers.end());
    }

    // As the menus have it: many programs give the name of what they are made with.
    std::string programName(WpPipewireObject *node) {
        const std::string program = property(node, "application.process.binary");
        const auto [known, isNew] = programNames_.try_emplace(program);
        if (isNew) {
            known->second = installedName(program);
        }
        return known->second.value_or(describe(node).name);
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

    void write(uint32_t node, std::optional<double> volume, bool isMuted) {
        if (!isActive(mixer_)) {
            return;
        }
        GVariantBuilder builder;
        g_variant_builder_init(&builder, G_VARIANT_TYPE_VARDICT);
        if (volume) {
            g_variant_builder_add(&builder, "{sv}", "volume", g_variant_new_double(*volume));
        }
        g_variant_builder_add(&builder, "{sv}", "mute", g_variant_new_boolean(isMuted));
        g_autoptr(GVariant) values = g_variant_ref_sink(g_variant_builder_end(&builder));
        gboolean done = FALSE;
        g_signal_emit_by_name(mixer_, "set-volume", node, values, &done);
    }

    // Of the main thread, which gets nothing more once this is gone.
    const std::shared_ptr<Handler> handler_;
    ServiceLoop loop_;

    // Of the thread.
    GCancellable *cancellable_ = nullptr;
    WpCore *core_ = nullptr;
    WpObjectManager *nodes_ = nullptr;
    WpObjectManager *captures_ = nullptr;
    WpPlugin *mixer_ = nullptr;
    WpPlugin *defaults_ = nullptr;
    bool publishes_ = false;
    std::map<uint32_t, std::string> outputNames_;
    std::map<std::string, std::optional<std::string>> programNames_;
    AudioState published_;
};

AudioService::AudioService(Handler changed) : connection_(std::make_unique<Connection>(std::move(changed))) {}

AudioService::~AudioService() = default;

void AudioService::setVolume(std::vector<uint32_t> nodes, double volume) {
    connection_->setVolume(std::move(nodes), volume);
}

void AudioService::setMuted(std::vector<uint32_t> nodes, bool isMuted) {
    connection_->setMuted(std::move(nodes), isMuted);
}

void AudioService::setOutput(uint32_t node) {
    connection_->setOutput(node);
}

std::string bluetoothAddress(const std::string &node) {
    constexpr std::string_view prefix = "bluez_output.";
    constexpr size_t length = 17;
    if (!node.starts_with(prefix)) {
        return "";
    }
    std::string address = node.substr(prefix.size(), length);
    std::ranges::replace(address, '_', ':');
    return address;
}

double heardVolume(const std::optional<AudioStream> &stream) {
    return stream && !stream->muted ? std::min(stream->volume, 1.0) : 0;
}

} // namespace dewmorph
