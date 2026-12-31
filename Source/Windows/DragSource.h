//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <optional>
#include "Morphglass/Images/Image.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct SDL_Window;
struct wl_buffer;
struct wl_compositor;
struct wl_data_device;
struct wl_data_device_manager;
struct wl_data_offer;
struct wl_data_source;
struct wl_pointer;
struct wl_registry;
struct wl_seat;
struct wl_shm;
struct wl_surface;

namespace dewmorph {

// Gives files or a text to other programs with a drag, which SDL only receives, and tells what is dragged
// over its window before it is dropped, which SDL does not: that one answers them all the same. All on the
// main thread.
class DragSource final {
    public:
    struct Content {
        std::vector<std::string> uris{};
        // Without them.
        std::string text{};
    };

    // Whether someone took it.
    using Handler = std::function<void(bool isTaken)>;

    struct Watch {
        // In points of the window, or nothing once it is gone. What it is comes a little later than the
        // first place, and it stays empty when it is neither files, links nor a text.
        std::function<void(std::optional<lightmorph::Point> place, const Content &content)> moved{};
        std::function<void(const Content &content)> dropped{};
    };

    explicit DragSource(SDL_Window *window, Watch watch);

    ~DragSource();

    DragSource(const DragSource &) = delete;

    DragSource &operator=(const DragSource &) = delete;

    // From here on the compositor has the pointer, until the user lets go. False without a press that goes
    // on, and `ended` is not called.
    bool begin(
        const Content &content, const std::shared_ptr<const morphglass::Image> &picture, Handler ended = {}
    );

    private:
    void addGlobal(wl_registry *registry, uint32_t name, const char *interface, uint32_t version);

    void listen();

    // What goes with the pointer.
    void draw(const morphglass::Image &picture);

    void end(bool isTaken = false);

    void enter(wl_data_offer *offer, lightmorph::Point place);

    // What it is, once it is known.
    void look(uint64_t number, Content content);

    void leave();

    wl_surface *window_ = nullptr;
    wl_compositor *compositor_ = nullptr;
    wl_shm *memory_ = nullptr;
    wl_seat *seat_ = nullptr;
    wl_pointer *pointer_ = nullptr;
    wl_data_device_manager *manager_ = nullptr;
    wl_data_device *device_ = nullptr;
    wl_data_source *source_ = nullptr;
    wl_surface *icon_ = nullptr;
    wl_buffer *pixels_ = nullptr;
    // Of the press that goes on, or none.
    uint32_t press_ = 0;
    std::string list_;
    // For a terminal and what only reads text.
    std::string text_;
    Handler ended_;
    // The user let go of it, and it was asked for after that.
    bool isLetGo_ = false;
    bool isAsked_ = false;
    Watch watch_;
    // The kinds of the one that is over the window, or of the next one.
    std::vector<std::string> types_;
    wl_data_offer *offer_ = nullptr;
    std::optional<lightmorph::Point> place_;
    // Of the drag that is read. Another one, or none, makes what is still to come useless.
    uint64_t number_ = 0;
    std::optional<Content> found_;
    bool isDropped_ = false;
    // Gone with this.
    std::shared_ptr<bool> life_ = std::make_shared<bool>();
};

} // namespace dewmorph
