//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/ScreenPicture.h"
#include "Scene/ImageContent.h"
#include "ScreenCopy.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <optional>
#include <poll.h>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>
#include <wayland-client.h>

namespace dewmorph {
namespace {
using namespace morphglass;
using Clock = std::chrono::steady_clock;

// Longer than that, and the menu is late.
constexpr std::chrono::milliseconds patience{120};

template <class Proxy, auto Destroy>
using Owned = std::unique_ptr<Proxy, decltype([](Proxy *proxy) { Destroy(proxy); })>;

class Pixels final : public lightmorph::ImageSource {
    public:
    Pixels(size_t width, size_t height, std::vector<uint32_t> values)
        : width_(width), height_(height), values_(std::move(values)) {}

    lightmorph::Size pixelSize() const override {
        return {static_cast<double>(width_), static_cast<double>(height_)};
    }

    bool isOpaque() const override {
        return true;
    }

    bool
    rasterize(size_t width, size_t height, lightmorph::Size, std::vector<uint8_t> &output) const override {
        if (width == 0 || height == 0 || width > 16384 || height > 16384) {
            return false;
        }
        output.resize(width * height * 4);
        for (size_t y = 0; y < height; ++y) {
            const uint32_t *row = values_.data() + y * height_ / height * width_;
            for (size_t x = 0; x < width; ++x) {
                std::memcpy(output.data() + (y * width + x) * 4, row + x * width_ / width, 4);
            }
        }
        return true;
    }

    private:
    size_t width_;
    size_t height_;
    // BGRA in memory.
    std::vector<uint32_t> values_;
};

// Where the upper 8 bits of each color are.
struct Layout {
    int red;
    int green;
    int blue;
    uint32_t bytes = 4;
};

std::optional<Layout> layoutOf(uint32_t format) {
    switch (format) {
        case WL_SHM_FORMAT_ARGB8888:
        case WL_SHM_FORMAT_XRGB8888:
            return Layout{16, 8, 0};
        case WL_SHM_FORMAT_ABGR8888:
        case WL_SHM_FORMAT_XBGR8888:
            return Layout{0, 8, 16};
        case WL_SHM_FORMAT_ARGB2101010:
        case WL_SHM_FORMAT_XRGB2101010:
            return Layout{22, 12, 2};
        case WL_SHM_FORMAT_ABGR2101010:
        case WL_SHM_FORMAT_XBGR2101010:
            return Layout{2, 12, 22};
        case WL_SHM_FORMAT_RGB888:
            return Layout{16, 8, 0, 3};
        case WL_SHM_FORMAT_BGR888:
            return Layout{0, 8, 16, 3};
        default:
            return {};
    }
}

struct Globals {
    wl_shm *memory = nullptr;
    zwlr_screencopy_manager_v1 *manager = nullptr;
};

constexpr wl_registry_listener registryListener{
    .global =
        [](void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
            auto &globals = *static_cast<Globals *>(data);
            if (std::strcmp(interface, wl_shm_interface.name) == 0) {
                globals.memory =
                    static_cast<wl_shm *>(wl_registry_bind(registry, name, &wl_shm_interface, 1));
            } else if (
                std::strcmp(interface, zwlr_screencopy_manager_v1_interface.name) == 0 && version >= 3
            ) {
                globals.manager = static_cast<zwlr_screencopy_manager_v1 *>(
                    wl_registry_bind(registry, name, &zwlr_screencopy_manager_v1_interface, 3)
                );
            }
        },
    .global_remove = [](void *, wl_registry *, uint32_t) {},
};

struct Frame {
    uint32_t format = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t stride = 0;
    bool isDescribed = false;
    bool isUpsideDown = false;
    bool isReady = false;
    bool hasFailed = false;
};

constexpr zwlr_screencopy_frame_v1_listener frameListener{
    .buffer =
        [](void *data,
           zwlr_screencopy_frame_v1 *,
           uint32_t format,
           uint32_t width,
           uint32_t height,
           uint32_t stride) {
            auto &frame = *static_cast<Frame *>(data);
            frame.format = format;
            frame.width = width;
            frame.height = height;
            frame.stride = stride;
        },
    .flags =
        [](void *data, zwlr_screencopy_frame_v1 *, uint32_t flags) {
            static_cast<Frame *>(data)->isUpsideDown = flags & ZWLR_SCREENCOPY_FRAME_V1_FLAGS_Y_INVERT;
        },
    .ready = [](
                 void *data, zwlr_screencopy_frame_v1 *, uint32_t, uint32_t, uint32_t
             ) { static_cast<Frame *>(data)->isReady = true; },
    .failed = [](void *data, zwlr_screencopy_frame_v1 *) { static_cast<Frame *>(data)->hasFailed = true; },
    .damage = [](void *, zwlr_screencopy_frame_v1 *, uint32_t, uint32_t, uint32_t, uint32_t) {},
    .linux_dmabuf = [](void *, zwlr_screencopy_frame_v1 *, uint32_t, uint32_t, uint32_t) {},
    .buffer_done = [](void *data,
                      zwlr_screencopy_frame_v1 *) { static_cast<Frame *>(data)->isDescribed = true; },
};

// Runs the events of the queue, and no others, until `done` or the deadline.
template <class Condition>
bool wait(wl_display *display, wl_event_queue *queue, Clock::time_point deadline, Condition done) {
    while (true) {
        if (wl_display_dispatch_queue_pending(display, queue) < 0) {
            return false;
        }
        if (done()) {
            return true;
        }
        if (wl_display_prepare_read_queue(display, queue) != 0) {
            continue;
        }
        wl_display_flush(display);
        const auto left = std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now()).count();
        pollfd socket{.fd = wl_display_get_fd(display), .events = POLLIN, .revents = 0};
        const int count = left > 0 ? poll(&socket, 1, static_cast<int>(left)) : 0;
        if (count <= 0) {
            wl_display_cancel_read(display);
            if (count < 0 && errno == EINTR) {
                continue;
            }
            return false;
        }
        if (wl_display_read_events(display) < 0) {
            return false;
        }
    }
}

// Memory that the compositor writes.
class Buffer final {
    public:
    Buffer(wl_shm *memory, const Frame &frame) : size_(size_t(frame.stride) * frame.height) {
        const int file = memfd_create("dewmorph", MFD_CLOEXEC);
        if (file < 0) {
            return;
        }
        if (ftruncate(file, static_cast<off_t>(size_)) == 0) {
            bytes_ = mmap(nullptr, size_, PROT_READ, MAP_SHARED, file, 0);
        }
        if (bytes_ != MAP_FAILED) {
            wl_shm_pool *pool = wl_shm_create_pool(memory, file, static_cast<int32_t>(size_));
            buffer_.reset(wl_shm_pool_create_buffer(
                pool,
                0,
                static_cast<int32_t>(frame.width),
                static_cast<int32_t>(frame.height),
                static_cast<int32_t>(frame.stride),
                frame.format
            ));
            wl_shm_pool_destroy(pool);
        }
        close(file);
    }

    ~Buffer() {
        if (bytes_ != MAP_FAILED) {
            munmap(bytes_, size_);
        }
    }

    Buffer(const Buffer &) = delete;

    Buffer &operator=(const Buffer &) = delete;

    wl_buffer *get() const {
        return buffer_.get();
    }

    const uint8_t *bytes() const {
        return static_cast<const uint8_t *>(bytes_);
    }

    private:
    size_t size_;
    void *bytes_ = MAP_FAILED;
    Owned<wl_buffer, wl_buffer_destroy> buffer_;
};

} // namespace

std::shared_ptr<const Image> pictureOfScreen(SDL_Window *window, SDL_Rect part) {
    const SDL_DisplayID screen = SDL_GetDisplayForWindow(window);
    auto *display = static_cast<wl_display *>(SDL_GetPointerProperty(
        SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr
    ));
    auto *output = static_cast<wl_output *>(SDL_GetPointerProperty(
        SDL_GetDisplayProperties(screen), SDL_PROP_DISPLAY_WAYLAND_WL_OUTPUT_POINTER, nullptr
    ));
    // shortcut: a turned screen gives its picture unturned, and is left without one; turn it here when
    // someone has such a screen.
    if (!display || !output ||
        SDL_GetCurrentDisplayOrientation(screen) != SDL_GetNaturalDisplayOrientation(screen)) {
        return nullptr;
    }
    // Compositors fail when a part leaves the screen.
    SDL_Rect whole{};
    if (!SDL_GetDisplayBounds(screen, &whole)) {
        return nullptr;
    }
    whole.x = whole.y = 0;
    if (!SDL_GetRectIntersection(&whole, &part, &part)) {
        return nullptr;
    }
    const auto deadline = Clock::now() + patience;
    // SDL's events stay for SDL.
    const Owned<wl_event_queue, wl_event_queue_destroy> queue(wl_display_create_queue(display));
    const Owned<void, wl_proxy_wrapper_destroy> wrapper(wl_proxy_create_wrapper(display));
    wl_proxy_set_queue(static_cast<wl_proxy *>(wrapper.get()), queue.get());
    const Owned<wl_registry, wl_registry_destroy> registry(
        wl_display_get_registry(static_cast<wl_display *>(wrapper.get()))
    );
    Globals globals;
    wl_registry_add_listener(registry.get(), &registryListener, &globals);
    const Owned<wl_callback, wl_callback_destroy> listed(
        wl_display_sync(static_cast<wl_display *>(wrapper.get()))
    );
    bool isListed = false;
    static constexpr wl_callback_listener listedListener{.done = [](void *data, wl_callback *, uint32_t) {
        *static_cast<bool *>(data) = true;
    }};
    wl_callback_add_listener(listed.get(), &listedListener, &isListed);
    const bool hasAnswered = wait(display, queue.get(), deadline, [&] { return isListed; });
    const Owned<wl_shm, wl_shm_destroy> memory(globals.memory);
    const Owned<zwlr_screencopy_manager_v1, zwlr_screencopy_manager_v1_destroy> manager(globals.manager);
    if (!hasAnswered || !memory || !manager) {
        return nullptr;
    }

    const Owned<zwlr_screencopy_frame_v1, zwlr_screencopy_frame_v1_destroy> request(
        zwlr_screencopy_manager_v1_capture_output_region(
            manager.get(), 0, output, part.x, part.y, part.w, part.h
        )
    );
    Frame frame;
    zwlr_screencopy_frame_v1_add_listener(request.get(), &frameListener, &frame);
    if (!wait(display, queue.get(), deadline, [&] { return frame.isDescribed || frame.hasFailed; })) {
        return nullptr;
    }
    const auto layout = layoutOf(frame.format);
    constexpr uint32_t largest = 16384;
    if (frame.hasFailed || !layout || frame.width == 0 || frame.height == 0 || frame.width > largest ||
        frame.height > largest || frame.stride < frame.width * layout->bytes || frame.stride > largest * 8) {
        return nullptr;
    }
    const Buffer buffer(memory.get(), frame);
    if (!buffer.get()) {
        return nullptr;
    }
    zwlr_screencopy_frame_v1_copy(request.get(), buffer.get());
    if (!wait(display, queue.get(), deadline, [&] { return frame.isReady || frame.hasFailed; }) ||
        frame.hasFailed) {
        return nullptr;
    }

    std::vector<uint32_t> values(size_t(frame.width) * frame.height);
    for (uint32_t y = 0; y < frame.height; ++y) {
        const uint8_t *row =
            buffer.bytes() + size_t(frame.isUpsideDown ? frame.height - 1 - y : y) * frame.stride;
        uint32_t *to = values.data() + size_t(y) * frame.width;
        for (uint32_t x = 0; x < frame.width; ++x) {
            uint32_t value = 0;
            std::memcpy(&value, row + size_t(x) * layout->bytes, layout->bytes);
            to[x] = 0xff000000U | (value >> layout->red & 0xffU) << 16 |
                    (value >> layout->green & 0xffU) << 8 | (value >> layout->blue & 0xffU);
        }
    }
    return Image::fromSource(
        std::make_shared<Pixels>(frame.width, frame.height, std::move(values)),
        static_cast<double>(frame.width) / part.w
    );
}

} // namespace dewmorph
