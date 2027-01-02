//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Plugins/PluginService.h"
#include "Language/Language.h"
#include "Services/Json.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <glib.h>
#include <sstream>

namespace dewmorph {
namespace {

constexpr size_t maxUpdateBytes = 256 * 1024;
constexpr unsigned cleanRunSeconds = 30;
constexpr std::array<unsigned, 4> restartBackoffMs{1000, 2000, 5000, 15000};
constexpr unsigned maxFastCrashes = 5;

std::string jsonEventLine(
    const std::string &event,
    const std::string &id = {},
    std::optional<bool> open = {},
    const std::string &value = {}
) {
    std::string line = R"({"event":)" + quoted(event);
    if (!id.empty()) {
        line += R"(,"id":)" + quoted(id);
    }
    if (!value.empty()) {
        line += R"(,"value":)" + quoted(value);
    }
    if (open) {
        line += std::string(R"(,"open":)") + (*open ? "true" : "false");
    }
    line += "}\n";
    return line;
}

std::string lastNonEmptyLine(const std::string &output) {
    std::istringstream stream(output);
    std::string last;
    for (std::string line; std::getline(stream, line);) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.find_first_not_of(" \t") != std::string::npos) {
            last = std::move(line);
        }
    }
    return last;
}

void terminateProcess(GSubprocess *proc) {
    if (!proc) {
        return;
    }
    g_subprocess_send_signal(proc, SIGTERM);
    g_subprocess_force_exit(proc);
}

} // namespace

struct PluginService::Entry {
    PluginItem item{};
    // Of its settings, what it was told or what it said last.
    PluginValues known{};
    bool wanted = false;
    bool running = false;
    bool isPopoverOpen = false;
    unsigned fastCrashes = 0;
    std::chrono::steady_clock::time_point startedAt{};

    // Stream mode state.
    GSubprocess *process = nullptr;
    GDataInputStream *stdoutStream = nullptr;
    GOutputStream *stdinStream = nullptr;
    GCancellable *cancellable = nullptr;

    // Poll mode state.
    GSource *pollTimer = nullptr;
    bool pollInFlight = false;
    std::string pollBuffer{};
    GInputStream *pollStream = nullptr;

    // Restart backoff timer.
    GSource *restartTimer = nullptr;
    uint64_t generation = 0;

    // Owner back-pointer for GLib callbacks.
    PluginService *owner = nullptr;
};

PluginService::PluginService(Handler changed, std::vector<std::filesystem::path> roots)
    : handler_(std::make_shared<Handler>(std::move(changed))), roots_(std::move(roots)) {
    loop_.start([] { return true; }, [] {});
}

PluginService::~PluginService() {
    // Stop all child processes on the service thread before destroying the loop.
    std::atomic<bool> cleaned{false};
    loop_.perform([this, &cleaned] {
        for (auto &[id, entry] : entries_) {
            stopEntry(*entry, true);
        }
        entries_.clear();
        cleaned = true;
    });
    for (int i = 0; i < 200 && !cleaned.load(); ++i) {
        g_usleep(5000);
    }
    loop_.stop();
}

void PluginService::setEnabledOverrides(std::map<std::string, bool> overrides) {
    loop_.perform([this, overrides = std::move(overrides)]() mutable {
        overrides_ = std::move(overrides);
        if (!loaded_) {
            manifests_ = discoverPlugins(roots_);
            loaded_ = true;
        }
        reconcile();
    });
}

void PluginService::setValues(std::map<std::string, PluginValues> values) {
    loop_.perform([this, values = std::move(values)]() mutable {
        values_ = std::move(values);
        for (const auto &[id, entry] : entries_) {
            sendValues(*entry);
        }
    });
}

void PluginService::sendValues(Entry &entry) {
    const auto kept = values_.find(entry.item.manifest.id);
    if (!entry.running || kept == values_.end()) {
        return;
    }
    const auto &manifest = entry.item.manifest;
    bool isNew = false;
    for (const auto &[setting, value] : manifest.valid(kept->second)) {
        auto &known = entry.known[setting];
        if (known == value) {
            continue;
        }
        known = value;
        isNew = true;
        if (manifest.mode == PluginMode::Stream) {
            writeEvent(entry, jsonEventLine("setting", setting, {}, value));
        }
    }
    if (isNew && manifest.mode == PluginMode::Poll) {
        runPoll(entry, "setting");
    }
}

void PluginService::receive(Entry &entry, const std::string &line) {
    PluginItem updated = entry.item;
    if (!parsePluginUpdate(line, updated)) {
        return;
    }
    for (const auto &[setting, value] : updated.values) {
        if (auto &known = entry.known[setting]; known != value) {
            known = value;
            ++updated.changes;
        }
    }
    if (updated != entry.item) {
        entry.item = std::move(updated);
        publish();
    }
}

void PluginService::reload() {
    loop_.perform([this] {
        manifests_ = discoverPlugins(roots_);
        loaded_ = true;
        reconcile();
    });
}

void PluginService::sendClick(const std::string &id) {
    loop_.perform([this, id] {
        const auto found = entries_.find(id);
        if (found == entries_.end() || !found->second->wanted) {
            return;
        }
        Entry &entry = *found->second;
        if (entry.item.manifest.mode == PluginMode::Stream) {
            writeEvent(entry, jsonEventLine("click"));
        } else {
            runPoll(entry, "click");
        }
    });
}

void PluginService::sendAction(const std::string &id, const std::string &action, const std::string &value) {
    loop_.perform([this, id, action, value] {
        const auto found = entries_.find(id);
        if (found == entries_.end() || !found->second->wanted) {
            return;
        }
        Entry &entry = *found->second;
        if (entry.item.manifest.mode == PluginMode::Stream) {
            writeEvent(entry, jsonEventLine("action", action, {}, value));
        } else {
            runPoll(entry, "action", action, {}, value);
        }
    });
}

void PluginService::setPopoverOpen(const std::string &id, bool isOpen) {
    loop_.perform([this, id, isOpen] {
        const auto found = entries_.find(id);
        if (found == entries_.end() || !found->second->wanted) {
            return;
        }
        Entry &entry = *found->second;
        if (entry.isPopoverOpen == isOpen) {
            return;
        }
        entry.isPopoverOpen = isOpen;
        if (entry.item.manifest.mode == PluginMode::Stream) {
            writeEvent(entry, jsonEventLine("popover", {}, isOpen));
        } else if (isOpen) {
            runPoll(entry, "popover", {}, isOpen);
        }
    });
}

void PluginService::reconcile() {
    std::map<std::string, PluginManifest> byId;
    for (const PluginManifest &manifest : manifests_) {
        byId.emplace(manifest.id, manifest);
    }

    // Remove or stop entries whose manifest disappeared or changed.
    bool changed = false;
    for (auto it = entries_.begin(); it != entries_.end();) {
        const auto mIt = byId.find(it->first);
        if (mIt == byId.end()) {
            stopEntry(*it->second, true);
            it = entries_.erase(it);
            changed = true;
            continue;
        }
        Entry &entry = *it->second;
        if (entry.item.manifest != mIt->second) {
            stopEntry(entry, true);
            entry.item.manifest = mIt->second;
            entry.item.visible = false;
            entry.item.segments.clear();
            entry.item.menu.clear();
            changed = true;
        }
        ++it;
    }

    // Ensure an entry exists for each discovered manifest and reconcile wanted state.
    for (const auto &[id, manifest] : byId) {
        auto &ptr = entries_[id];
        if (!ptr) {
            ptr = std::make_unique<Entry>();
            ptr->item.number = ++lastNumber_;
            ptr->item.manifest = manifest;
            ptr->owner = this;
        }
        Entry &entry = *ptr;
        const auto ov = overrides_.find(id);
        const bool want = ov != overrides_.end() ? ov->second : manifest.enabledByDefault;
        entry.wanted = want;
        if (want && !entry.running && !entry.restartTimer) {
            entry.fastCrashes = 0;
            startEntry(entry);
        } else if (!want && (entry.running || entry.restartTimer)) {
            stopEntry(entry, true);
            changed = true;
        }
    }

    if (changed) {
        publish();
    }
}

void PluginService::startEntry(Entry &entry) {
    if (!entry.wanted || entry.running || loop_.isStopping()) {
        return;
    }
    if (entry.restartTimer) {
        g_source_destroy(entry.restartTimer);
        g_source_unref(entry.restartTimer);
        entry.restartTimer = nullptr;
    }
    ++entry.generation;
    entry.running = true;
    entry.startedAt = std::chrono::steady_clock::now();
    if (entry.item.manifest.mode == PluginMode::Stream) {
        startStream(entry);
        sendValues(entry);
    } else {
        startPoll(entry);
    }
}

void PluginService::stopEntry(Entry &entry, bool clearState) {
    ++entry.generation;
    entry.running = false;
    entry.pollInFlight = false;
    if (entry.restartTimer) {
        g_source_destroy(entry.restartTimer);
        g_source_unref(entry.restartTimer);
        entry.restartTimer = nullptr;
    }
    if (entry.pollTimer) {
        g_source_destroy(entry.pollTimer);
        g_source_unref(entry.pollTimer);
        entry.pollTimer = nullptr;
    }
    if (entry.cancellable) {
        g_cancellable_cancel(entry.cancellable);
        g_clear_object(&entry.cancellable);
    }
    g_clear_object(&entry.stdoutStream);
    g_clear_object(&entry.pollStream);
    entry.stdinStream = nullptr; // owned by entry.process
    if (entry.process) {
        terminateProcess(entry.process);
        g_clear_object(&entry.process);
    }
    entry.pollBuffer.clear();
    entry.known.clear();
    if (clearState) {
        entry.item.visible = false;
        entry.item.segments.clear();
        entry.item.menu.clear();
        entry.item.accessibility.clear();
    }
}

void PluginService::startStream(Entry &entry) {
    const PluginManifest &manifest = entry.item.manifest;
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(static_cast<GSubprocessFlags>(
        G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE
    ));
    g_subprocess_launcher_set_cwd(launcher, manifest.directory.c_str());
    g_subprocess_launcher_setenv(launcher, "DEWMORPH_PLUGIN_API", std::to_string(pluginApiVersion).c_str(), TRUE);
    g_subprocess_launcher_setenv(launcher, "DEWMORPH_PLUGIN_ID", manifest.id.c_str(), TRUE);
    g_subprocess_launcher_setenv(launcher, "DEWMORPH_LANGUAGE", userLanguage().c_str(), TRUE);

    g_autoptr(GError) error = nullptr;
    const char *argv[] = {manifest.executable.c_str(), nullptr};
    GSubprocess *proc = g_subprocess_launcher_spawnv(launcher, argv, &error);
    if (!proc) {
        std::fprintf(stderr, "Dewmorph plugin '%s' failed to start: %s\n", manifest.id.c_str(), error->message);
        scheduleRestart(entry);
        return;
    }
    entry.process = proc;
    entry.stdinStream = g_subprocess_get_stdin_pipe(proc);
    entry.cancellable = g_cancellable_new();
    entry.stdoutStream = g_data_input_stream_new(g_subprocess_get_stdout_pipe(proc));
    g_data_input_stream_set_newline_type(entry.stdoutStream, G_DATA_STREAM_NEWLINE_TYPE_ANY);
    readNextLine(entry, entry.generation);
}

void PluginService::readNextLine(Entry &entry, uint64_t generation) {
    if (!entry.stdoutStream || !entry.cancellable || entry.generation != generation) {
        return;
    }
    struct ReadContext {
        Entry *entry;
        uint64_t generation;
    };
    auto *ctx = new ReadContext{&entry, generation};
    g_data_input_stream_read_line_async(
        entry.stdoutStream,
        G_PRIORITY_DEFAULT,
        entry.cancellable,
        [](GObject *source, GAsyncResult *res, gpointer userData) {
            std::unique_ptr<ReadContext> ctx(static_cast<ReadContext *>(userData));
            gsize length = 0;
            g_autoptr(GError) error = nullptr;
            g_autofree char *raw =
                g_data_input_stream_read_line_finish_utf8(G_DATA_INPUT_STREAM(source), res, &length, &error);
            if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
                return;
            }
            Entry &e = *ctx->entry;
            if (e.generation != ctx->generation || !e.running) {
                return;
            }
            if (error || !raw) {
                if (error) {
                    std::fprintf(
                        stderr,
                        "Dewmorph plugin '%s' read error: %s\n",
                        e.item.manifest.id.c_str(),
                        error->message
                    );
                }
                e.owner->scheduleRestart(e);
                return;
            }
            if (length > 0 && length <= maxUpdateBytes) {
                e.owner->receive(e, std::string(raw, length));
            }
            e.owner->readNextLine(e, ctx->generation);
        },
        ctx
    );
}

void PluginService::writeEvent(Entry &entry, const std::string &jsonLine) {
    if (!entry.stdinStream || !entry.running || jsonLine.empty()) {
        return;
    }
    gsize written = 0;
    g_autoptr(GError) error = nullptr;
    // Short single-line JSON event to a pipe buffer; ignore EPIPE if child is exiting.
    g_output_stream_write_all(
        entry.stdinStream, jsonLine.data(), jsonLine.size(), &written, entry.cancellable, &error
    );
    if (!error) {
        g_output_stream_flush(entry.stdinStream, entry.cancellable, nullptr);
    }
}

void PluginService::startPoll(Entry &entry) {
    runPoll(entry, "tick");
    GSource *timer = g_timeout_source_new(entry.item.manifest.intervalMs);
    entry.pollTimer = timer;
    g_source_set_callback(
        timer,
        [](gpointer data) -> gboolean {
            auto *e = static_cast<Entry *>(data);
            if (!e->running || !e->wanted) {
                return G_SOURCE_REMOVE;
            }
            e->owner->runPoll(*e, "tick");
            return G_SOURCE_CONTINUE;
        },
        &entry,
        nullptr
    );
    g_source_attach(timer, loop_.context());
}

void PluginService::runPoll(
    Entry &entry,
    const std::string &event,
    const std::string &action,
    std::optional<bool> popover,
    const std::string &value
) {
    if (!entry.wanted || !entry.running || entry.pollInFlight || loop_.isStopping()) {
        return;
    }
    const PluginManifest &manifest = entry.item.manifest;
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE);
    g_subprocess_launcher_set_cwd(launcher, manifest.directory.c_str());
    g_subprocess_launcher_setenv(launcher, "DEWMORPH_PLUGIN_API", std::to_string(pluginApiVersion).c_str(), TRUE);
    g_subprocess_launcher_setenv(launcher, "DEWMORPH_PLUGIN_ID", manifest.id.c_str(), TRUE);
    g_subprocess_launcher_setenv(launcher, "DEWMORPH_LANGUAGE", userLanguage().c_str(), TRUE);
    g_subprocess_launcher_setenv(launcher, "DEWMORPH_EVENT", event.c_str(), TRUE);
    if (!action.empty()) {
        g_subprocess_launcher_setenv(launcher, "DEWMORPH_ACTION", action.c_str(), TRUE);
    }
    if (!value.empty()) {
        g_subprocess_launcher_setenv(launcher, "DEWMORPH_VALUE", value.c_str(), TRUE);
    }
    if (popover) {
        g_subprocess_launcher_setenv(launcher, "DEWMORPH_POPOVER", *popover ? "1" : "0", TRUE);
    }
    const auto kept = values_.find(manifest.id);
    const PluginValues chosen = kept == values_.end() ? PluginValues() : manifest.valid(kept->second);
    for (const PluginSetting &each : manifest.settings) {
        std::string name = "DEWMORPH_SETTING_";
        for (const char letter : each.id) {
            name += letter == '-' || letter == '.' ? '_' : g_ascii_toupper(letter);
        }
        const auto value = chosen.find(each.id);
        g_subprocess_launcher_setenv(
            launcher, name.c_str(), (value == chosen.end() ? each.value : value->second).c_str(), TRUE
        );
    }

    g_autoptr(GError) error = nullptr;
    const char *argv[] = {manifest.executable.c_str(), nullptr};
    GSubprocess *proc = g_subprocess_launcher_spawnv(launcher, argv, &error);
    if (!proc) {
        std::fprintf(stderr, "Dewmorph plugin '%s' poll failed: %s\n", manifest.id.c_str(), error->message);
        return;
    }
    entry.pollInFlight = true;
    entry.process = proc;
    entry.pollBuffer.clear();
    entry.cancellable = g_cancellable_new();
    entry.pollStream = static_cast<GInputStream *>(g_object_ref(g_subprocess_get_stdout_pipe(proc)));
    readPollChunk(entry, entry.generation);
}

void PluginService::readPollChunk(Entry &entry, uint64_t generation) {
    if (!entry.pollStream || !entry.cancellable || entry.generation != generation) {
        return;
    }
    struct PollReadContext {
        Entry *entry;
        uint64_t generation;
        std::array<char, 8192> chunk{};
    };
    auto *ctx = new PollReadContext{&entry, generation};
    g_input_stream_read_async(
        entry.pollStream,
        ctx->chunk.data(),
        ctx->chunk.size(),
        G_PRIORITY_DEFAULT,
        entry.cancellable,
        [](GObject *source, GAsyncResult *res, gpointer userData) {
            std::unique_ptr<PollReadContext> ctx(static_cast<PollReadContext *>(userData));
            g_autoptr(GError) error = nullptr;
            const gssize got = g_input_stream_read_finish(G_INPUT_STREAM(source), res, &error);
            if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
                return;
            }
            Entry &e = *ctx->entry;
            if (e.generation != ctx->generation || !e.running) {
                return;
            }
            if (got > 0 && e.pollBuffer.size() < maxUpdateBytes) {
                const size_t keep = std::min(static_cast<size_t>(got), maxUpdateBytes - e.pollBuffer.size());
                e.pollBuffer.append(ctx->chunk.data(), keep);
                e.owner->readPollChunk(e, ctx->generation);
                return;
            }
            e.pollInFlight = false;
            g_clear_object(&e.cancellable);
            g_clear_object(&e.pollStream);
            g_clear_object(&e.process);
            if (!error) {
                const std::string line = lastNonEmptyLine(e.pollBuffer);
                if (!line.empty()) {
                    e.owner->receive(e, line);
                }
            }
            e.pollBuffer.clear();
        },
        ctx
    );
}

void PluginService::scheduleRestart(Entry &entry) {
    const bool wanted = entry.wanted;
    const auto uptime = std::chrono::steady_clock::now() - entry.startedAt;
    stopEntry(entry, true);
    publish();
    if (!wanted || loop_.isStopping()) {
        return;
    }
    if (uptime >= std::chrono::seconds(cleanRunSeconds)) {
        entry.fastCrashes = 0;
    } else {
        ++entry.fastCrashes;
    }
    if (entry.fastCrashes >= maxFastCrashes) {
        std::fprintf(
            stderr,
            "Dewmorph plugin '%s' stopped after %u consecutive crashes\n",
            entry.item.manifest.id.c_str(),
            entry.fastCrashes
        );
        return;
    }
    const size_t idx = std::min<size_t>(entry.fastCrashes ? entry.fastCrashes - 1 : 0, restartBackoffMs.size() - 1);
    const unsigned delay = restartBackoffMs[idx];
    GSource *timer = g_timeout_source_new(delay);
    entry.restartTimer = timer;
    g_source_set_callback(
        timer,
        [](gpointer data) -> gboolean {
            auto *e = static_cast<Entry *>(data);
            if (e->restartTimer) {
                g_source_unref(e->restartTimer);
                e->restartTimer = nullptr;
            }
            if (e->wanted && !e->owner->loop_.isStopping()) {
                e->owner->startEntry(*e);
            }
            return G_SOURCE_REMOVE;
        },
        &entry,
        nullptr
    );
    g_source_attach(timer, loop_.context());
}

void PluginService::publish() const {
    std::vector<PluginItem> snapshot;
    snapshot.reserve(entries_.size());
    for (const auto &[id, entry] : entries_) {
        if (entry->wanted) {
            snapshot.push_back(entry->item);
        }
    }
    performOnMainThread([handler = handler_, snapshot = std::move(snapshot)]() mutable {
        if (*handler) {
            (*handler)(snapshot);
        }
    });
}

} // namespace dewmorph
