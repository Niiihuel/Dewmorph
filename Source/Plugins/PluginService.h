//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Plugins/PluginTypes.h"
#include "Services/ServiceLoop.h"
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace dewmorph {

// Runs discovered out-of-process plugins (stream or poll mode) on a dedicated GLib thread
// and delivers immutable item snapshots to the main thread.
class PluginService final {
    public:
    // All that are on, also those with nothing to show in the bar.
    using Handler = std::function<void(const std::vector<PluginItem> &)>;

    explicit PluginService(Handler changed, std::vector<std::filesystem::path> roots = pluginSearchDirectories());

    ~PluginService();

    PluginService(const PluginService &) = delete;

    PluginService &operator=(const PluginService &) = delete;

    // Applies per-plugin enable/disable overrides (kept.ini) and reconciles running plugins.
    void setEnabledOverrides(std::map<std::string, bool> overrides);

    // What was chosen of each plugin in the settings, by its id. It is told of what it does not know.
    void setValues(std::map<std::string, PluginValues> values);

    // Re-scans plugin search directories and reconciles running plugins.
    void reload();

    void sendClick(const std::string &id);

    void sendAction(const std::string &id, const std::string &action, const std::string &value = {});

    void setPopoverOpen(const std::string &id, bool isOpen);

    private:
    struct Entry;

    void reconcile();

    void startEntry(Entry &entry);

    void stopEntry(Entry &entry, bool clearState);

    void startStream(Entry &entry);

    void readNextLine(Entry &entry, uint64_t generation);

    void writeEvent(Entry &entry, const std::string &jsonLine);

    void sendValues(Entry &entry);

    // Takes what it sent, and whether its settings are what it was told.
    void receive(Entry &entry, const std::string &line);

    void startPoll(Entry &entry);

    void runPoll(
        Entry &entry,
        const std::string &event,
        const std::string &action = {},
        std::optional<bool> popover = {},
        const std::string &value = {}
    );

    void readPollChunk(Entry &entry, uint64_t generation);

    void scheduleRestart(Entry &entry);

    void publish() const;

    const std::shared_ptr<Handler> handler_;
    const std::vector<std::filesystem::path> roots_;
    std::vector<PluginManifest> manifests_;
    bool loaded_ = false;
    std::map<std::string, bool> overrides_;
    std::map<std::string, PluginValues> values_;
    std::map<std::string, std::unique_ptr<Entry>> entries_;
    uint32_t lastNumber_ = 0;
    ServiceLoop loop_;
};

} // namespace dewmorph
