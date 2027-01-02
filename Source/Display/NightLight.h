//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/ServiceLoop.h"
#include <cstdint>
#include <list>
#include <memory>
#include <optional>
#include <vector>

struct wl_display;
struct wl_output;
struct wl_registry;
struct zwlr_gamma_control_manager_v1;
struct zwlr_gamma_control_v1;

namespace dewmorph {

// Makes the colors of the screens warmer, for the night, with the table of them that the compositor takes for
// each screen (wlr-gamma-control). It has its own connection and thread. The screens are as they were once
// this is gone.
class NightLight final {
    public:
    // Whether it is on, or nothing where the compositor cannot. It goes off by itself when no screen takes
    // it, as while another program does the same. Called on the main thread.
    using Handler = std::function<void(std::optional<bool> isOn)>;

    // `strength` is how warm it is then, from 0 to 1.
    NightLight(Handler changed, bool isOn, double strength);

    ~NightLight();

    NightLight(const NightLight &) = delete;

    NightLight &operator=(const NightLight &) = delete;

    void setOn(bool isOn);

    void setStrength(double strength);

    private:
    struct Screen {
        uint32_t name = 0;
        wl_output *output = nullptr;
        // While it is on.
        zwlr_gamma_control_v1 *control = nullptr;
        // How many values the table has for each color, once the compositor says it.
        uint32_t size = 0;
        double shown = 0;
        bool isRefused = false;
    };

    bool open();

    void close();

    void addGlobal(wl_registry *registry, uint32_t name, const char *interface);

    void removeGlobal(uint32_t name);

    // Brings the screens to what they should show.
    void update();

    // Goes on, little by little, until they are as asked for.
    void move();

    void publish();

    static void release(Screen &screen);

    // Of the main thread, which gets nothing more once this is gone.
    const std::shared_ptr<Handler> handler_;
    ServiceLoop loop_;

    // Of the thread.
    wl_display *display_ = nullptr;
    wl_registry *registry_ = nullptr;
    GSource *events_ = nullptr;
    zwlr_gamma_control_manager_v1 *manager_ = nullptr;
    // They stay where they are, since their events come to them.
    std::list<Screen> screens_;
    bool isOn_;
    double strength_;
    std::optional<bool> published_;
    // From 0 to `NightLight.cpp`'s `steps`.
    int level_ = 0;
    bool isMoving_ = false;
};

// The values of a screen for red, green and blue, one after the other, with `size` of each. `warmth` goes
// from 0, where nothing changes, to 1.
std::vector<uint16_t> colorTable(uint32_t size, double warmth);

// Whether this minute of the day is from one to another, which may be that of the next day. The same one twice
// is all of it.
constexpr bool isBetween(int minute, int from, int to) {
    return from < to ? minute >= from && minute < to : minute >= from || minute < to;
}

} // namespace dewmorph
