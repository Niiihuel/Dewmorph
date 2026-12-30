//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/DragSource.h"
#include "Windows/BareWindow.h"
#include <algorithm>
#include <cmath>
#include <csignal>
#include <cstring>
#include <sys/mman.h>
#include <thread>
#include <unistd.h>
#include <utility>
#include <wayland-client.h>

namespace dewmorph {
namespace {

constexpr const char *listType = "text/uri-list";
constexpr const char *textType = "text/plain;charset=utf-8";

// Pixels, of a screen of twice the points.
constexpr double longestSide = 128;
constexpr int iconScale = 2;

template <typename Object> void release(Object *&object, void (*destroy)(Object *)) {
    if (Object *own = std::exchange(object, nullptr)) {
        destroy(own);
    }
}

} // namespace

DragSource::DragSource(SDL_Window *window) : window_(surfaceOf(window)) {
    static constexpr wl_registry_listener globals{
        .global =
            [](void *self, wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
                static_cast<DragSource *>(self)->addGlobal(registry, name, interface, version);
            },
        .global_remove = [](void *, wl_registry *, uint32_t) {},
    };
    wl_display *display = displayOf(window);
    wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &globals, this);
    wl_display_roundtrip(display);
    wl_registry_destroy(registry);
    if (seat_ && manager_) {
        listen();
    }
}

DragSource::~DragSource() {
    end();
    release(device_, wl_data_device_release);
    release(manager_, wl_data_device_manager_destroy);
    release(pointer_, wl_pointer_release);
    release(seat_, wl_seat_destroy);
    release(memory_, wl_shm_destroy);
    release(compositor_, wl_compositor_destroy);
}

void DragSource::addGlobal(wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
    const auto bind = [&]<typename Object>(Object *&object, const wl_interface &known, uint32_t newest) {
        if (!object && std::strcmp(interface, known.name) == 0) {
            object =
                static_cast<Object *>(wl_registry_bind(registry, name, &known, std::min(version, newest)));
        }
    };
    bind(compositor_, wl_compositor_interface, 3);
    bind(memory_, wl_shm_interface, 1);
    // Until 5 its pointer tells of nothing more than is listened to here.
    bind(seat_, wl_seat_interface, 3);
    bind(manager_, wl_data_device_manager_interface, 3);
}

void DragSource::listen() {
    // The one of SDL does not tell which press it was, which the compositor asks for.
    static constexpr wl_pointer_listener buttons{
        .enter = [](void *, wl_pointer *, uint32_t, wl_surface *, wl_fixed_t, wl_fixed_t) {},
        .leave = [](void *, wl_pointer *, uint32_t, wl_surface *) {},
        .motion = [](void *, wl_pointer *, uint32_t, wl_fixed_t, wl_fixed_t) {},
        .button =
            [](void *self, wl_pointer *, uint32_t serial, uint32_t, uint32_t, uint32_t state) {
                static_cast<DragSource *>(self)->press_ =
                    state == WL_POINTER_BUTTON_STATE_PRESSED ? serial : 0;
            },
        .axis = [](void *, wl_pointer *, uint32_t, uint32_t, wl_fixed_t) {},
    };
    static constexpr wl_seat_listener abilities{
        .capabilities =
            [](void *data, wl_seat *seat, uint32_t all) {
                auto &self = *static_cast<DragSource *>(data);
                if ((all & WL_SEAT_CAPABILITY_POINTER) && !self.pointer_) {
                    self.pointer_ = wl_seat_get_pointer(seat);
                    wl_pointer_add_listener(self.pointer_, &buttons, data);
                } else if (!(all & WL_SEAT_CAPABILITY_POINTER)) {
                    release(self.pointer_, wl_pointer_release);
                    self.press_ = 0;
                }
            },
        .name = [](void *, wl_seat *, const char *) {},
    };
    wl_seat_add_listener(seat_, &abilities, this);
    // What is dropped here is for that of SDL. An offer that nothing takes would stay for ever.
    static constexpr wl_data_device_listener offers{
        .data_offer = [](void *, wl_data_device *, wl_data_offer *offer) { wl_data_offer_destroy(offer); },
        .enter = [](void *, wl_data_device *, uint32_t, wl_surface *, wl_fixed_t, wl_fixed_t, wl_data_offer *) {},
        .leave = [](void *, wl_data_device *) {},
        .motion = [](void *, wl_data_device *, uint32_t, wl_fixed_t, wl_fixed_t) {},
        .drop = [](void *, wl_data_device *) {},
        .selection = [](void *, wl_data_device *, wl_data_offer *) {},
    };
    device_ = wl_data_device_manager_get_data_device(manager_, seat_);
    wl_data_device_add_listener(device_, &offers, this);
}

bool DragSource::begin(
    const std::vector<std::string> &uris, const std::shared_ptr<const morphglass::Image> &picture
) {
    if (!device_ || !press_ || uris.empty() || source_ ||
        wl_data_device_manager_get_version(manager_) < WL_DATA_SOURCE_SET_ACTIONS_SINCE_VERSION) {
        return false;
    }
    list_.clear();
    for (const std::string &uri : uris) {
        list_ += uri + "\r\n";
    }
    static constexpr wl_data_source_listener listener{
        .target = [](void *, wl_data_source *, const char *) {},
        .send =
            [](void *self, wl_data_source *, const char *, int32_t pipe) {
                // Who asks may read it slowly, or be this same thread.
                std::thread([pipe, text = static_cast<DragSource *>(self)->list_] {
                    // One that goes away before the end is no reason to end.
                    sigset_t broken;
                    sigemptyset(&broken);
                    sigaddset(&broken, SIGPIPE);
                    pthread_sigmask(SIG_BLOCK, &broken, nullptr);
                    for (size_t sent = 0; sent < text.size();) {
                        const ssize_t count = write(pipe, text.data() + sent, text.size() - sent);
                        if (count <= 0) {
                            break;
                        }
                        sent += static_cast<size_t>(count);
                    }
                    close(pipe);
                }).detach();
            },
        .cancelled = [](void *self, wl_data_source *) { static_cast<DragSource *>(self)->end(); },
        .dnd_drop_performed = [](void *, wl_data_source *) {},
        // Who takes them moves them, if that is what was asked for.
        .dnd_finished = [](void *self, wl_data_source *) { static_cast<DragSource *>(self)->end(); },
        .action = [](void *, wl_data_source *, uint32_t) {},
    };
    source_ = wl_data_device_manager_create_data_source(manager_);
    wl_data_source_add_listener(source_, &listener, this);
    wl_data_source_offer(source_, listType);
    wl_data_source_offer(source_, textType);
    wl_data_source_set_actions(
        source_, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY | WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE
    );
    if (picture && compositor_ && memory_) {
        icon_ = wl_compositor_create_surface(compositor_);
    }
    wl_data_device_start_drag(device_, source_, window_, icon_, std::exchange(press_, 0));
    if (icon_) {
        // It has no role before.
        draw(*picture);
    }
    return true;
}

void DragSource::draw(const morphglass::Image &picture) {
    const auto size = picture.pixelSize();
    const double scale = longestSide / std::max({size.width, size.height, 1.0});
    // As the scale asks, each side is of whole points.
    const auto side = [&](double length) {
        return std::max(1, static_cast<int>(std::lround(length * scale / iconScale))) * iconScale;
    };
    const int width = side(size.width);
    const int height = side(size.height);
    std::vector<uint8_t> pixels;
    if (!picture.source() ||
        !picture.source()->rasterize(
            static_cast<size_t>(width),
            static_cast<size_t>(height),
            {static_cast<double>(width), static_cast<double>(height)},
            pixels
        ) ||
        pixels.size() != static_cast<size_t>(width) * static_cast<size_t>(height) * 4) {
        return;
    }
    const auto bytes = static_cast<int32_t>(pixels.size());
    const int file = memfd_create("dewmorph-drag", MFD_CLOEXEC);
    if (file < 0) {
        return;
    }
    if (write(file, pixels.data(), pixels.size()) == static_cast<ssize_t>(pixels.size())) {
        wl_shm_pool *pool = wl_shm_create_pool(memory_, file, bytes);
        pixels_ = wl_shm_pool_create_buffer(pool, 0, width, height, width * 4, WL_SHM_FORMAT_ARGB8888);
        wl_shm_pool_destroy(pool);
        wl_surface_set_buffer_scale(icon_, iconScale);
        // The pointer is in its middle.
        wl_surface_attach(icon_, pixels_, -width / iconScale / 2, -height / iconScale / 2);
        wl_surface_damage(icon_, 0, 0, width, height);
        wl_surface_commit(icon_);
    }
    close(file);
}

void DragSource::end() {
    release(source_, wl_data_source_destroy);
    release(icon_, wl_surface_destroy);
    release(pixels_, wl_buffer_destroy);
}

} // namespace dewmorph
