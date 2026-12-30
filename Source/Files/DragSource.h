//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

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
struct wl_data_source;
struct wl_pointer;
struct wl_registry;
struct wl_seat;
struct wl_shm;
struct wl_surface;

namespace dewmorph {

// Gives files to other programs with a drag, which SDL only receives. All on the main thread.
class DragSource final {
    public:
    explicit DragSource(SDL_Window *window);

    ~DragSource();

    DragSource(const DragSource &) = delete;

    DragSource &operator=(const DragSource &) = delete;

    // From here on the compositor has the pointer, until the user lets go. False without a press that goes on.
    bool begin(const std::vector<std::string> &uris, const std::shared_ptr<const morphglass::Image> &picture);

    private:
    void addGlobal(wl_registry *registry, uint32_t name, const char *interface, uint32_t version);

    void listen();

    // What goes with the pointer.
    void draw(const morphglass::Image &picture);

    void end();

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
};

} // namespace dewmorph
