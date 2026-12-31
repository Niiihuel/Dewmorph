//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Services/ServiceLoop.h"
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct ext_data_control_device_v1;
struct ext_data_control_manager_v1;
struct ext_data_control_offer_v1;
struct ext_data_control_source_v1;
struct wl_display;
struct wl_registry;
struct wl_seat;
struct _GSource;

namespace dewmorph {

// Something that was copied.
struct Clipping {
    // As Wayland calls it: a text, a list of files or a picture.
    std::string type;
    std::shared_ptr<const std::string> data;
    // In a line.
    std::string title;
    // What else it is found by.
    std::string words{};
    // Of a picture, for a screen of twice the pixels. Null for the others.
    std::shared_ptr<const morphglass::Image> icon{};
    std::chrono::system_clock::time_point time{};
    // Its own while Dewmorph runs.
    uint32_t number = 0;
};

// The one of the types that is read, or nothing: a password that its manager marks is not for a history.
std::optional<std::string> wantedType(const std::vector<std::string> &offered);

// Those that are kept for when the program that has it closes: that one, and what a program that pastes may
// take in place of it. Nothing of what is not for a history.
std::vector<std::string> keptTypes(const std::vector<std::string> &offered);

// What `type` asks for of what is kept, or null: a text goes by many names.
std::shared_ptr<const std::string>
dataOf(const std::map<std::string, std::shared_ptr<const std::string>> &kept, const std::string &type);

// Nothing when there is nothing to see in it.
std::optional<Clipping> clippingOf(std::string type, std::string data);

// Puts it first, once, and forgets what is old or takes too much memory. Those of macOS last 8 hours too.
void remember(
    std::vector<Clipping> &all, std::optional<Clipping> one, std::chrono::system_clock::time_point now
);

// Tells what is copied in any program, through ext-data-control, and copies it again: when they ask for it,
// and when the program that had it closes, for it to be there still. Nothing of it goes to the disk. In a
// compositor without it, there is nothing.
class ClipboardService final {
    public:
    // Called on the main thread, and not for what is copied from here.
    using Handler = std::function<void(const Clipping &)>;

    explicit ClipboardService(Handler copied);

    ~ClipboardService();

    ClipboardService(const ClipboardService &) = delete;

    ClipboardService &operator=(const ClipboardService &) = delete;

    void copy(const Clipping &clipping);

    private:
    struct Listeners;
    using Contents = std::map<std::string, std::shared_ptr<const std::string>>;

    // One of the types that are being read.
    struct Reading {
        ClipboardService *service;
        std::string type;
        // The one for the history.
        bool isMain = false;
        int pipe = -1;
        std::string data{};
        _GSource *source = nullptr;
    };

    bool open();

    void close();

    void take(ext_data_control_offer_v1 *offer);

    // Whether there is more to come.
    bool read(Reading &reading);

    void end(const Reading &reading);

    void endReading();

    void offer(Contents contents);

    // Nobody has what was copied any more.
    void lose();

    const std::shared_ptr<Handler> handler_;
    // Of the thread.
    wl_display *display_ = nullptr;
    wl_seat *seat_ = nullptr;
    ext_data_control_manager_v1 *manager_ = nullptr;
    ext_data_control_device_v1 *device_ = nullptr;
    _GSource *events_ = nullptr;
    std::map<ext_data_control_offer_v1 *, std::vector<std::string>> offers_;
    std::vector<std::unique_ptr<Reading>> readings_;
    // What another program has copied, for when it closes, and whether it has.
    Contents kept_;
    bool isLost_ = false;
    // What this has copied, or null.
    ext_data_control_source_v1 *source_ = nullptr;
    Contents copied_;
    ServiceLoop loop_;
};

} // namespace dewmorph
