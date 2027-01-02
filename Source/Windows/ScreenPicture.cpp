//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/ScreenPicture.h"
#include "Images/Pixels.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Scene/ImageContent.h"
#include "Services/ServiceLoop.h"
#include "Windows/BareWindow.h"
#include "Windows/ScreenMemory.h"
#include "Backdrop.h"
#include "CardBuffers.h"
#include "ImageCopyCapture.h"
#include "ImageCaptureSource.h"
#include "ScreenCopy.h"
#include "ToplevelList.h"
#include <algorithm>
#include <cerrno>
#include <condition_variable>
#include <cstring>
#include <drm_fourcc.h>
#include <map>
#include <mutex>
#include <optional>
#include <poll.h>
#include <set>
#include <sys/eventfd.h>
#include <sys/mman.h>
#include <thread>
#include <unistd.h>
#include <vector>
#include <wayland-client.h>

namespace dewmorph {
namespace {
using namespace morphglass;
using Clock = std::chrono::steady_clock;

constexpr std::chrono::milliseconds leastPatience{50};

template <class Proxy, auto Destroy>
using Owned = std::unique_ptr<Proxy, decltype([](Proxy *proxy) { Destroy(proxy); })>;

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
    bool isForWindow;
    bool isBeneath;
    wl_shm *memory = nullptr;
    zwlr_screencopy_manager_v1 *screens = nullptr;
    dewmorph_backdrop_manager_v1 *backdrops = nullptr;
    zwp_linux_dmabuf_v1 *card = nullptr;
    ext_foreign_toplevel_list_v1 *windows = nullptr;
    ext_foreign_toplevel_image_capture_source_manager_v1 *sources = nullptr;
    ext_image_copy_capture_manager_v1 *sessions = nullptr;
};

constexpr wl_registry_listener registryListener{
    .global =
        [](void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
            auto &globals = *static_cast<Globals *>(data);
            const auto bind = [&]<class Proxy>(Proxy *&proxy, const wl_interface &wanted, uint32_t least) {
                if (std::strcmp(interface, wanted.name) == 0 && version >= least) {
                    proxy = static_cast<Proxy *>(wl_registry_bind(registry, name, &wanted, least));
                }
            };
            bind(globals.memory, wl_shm_interface, 1);
            if (!globals.isForWindow) {
                bind(globals.screens, zwlr_screencopy_manager_v1_interface, 3);
                if (globals.isBeneath) {
                    bind(globals.backdrops, dewmorph_backdrop_manager_v1_interface, 1);
                    bind(globals.card, zwp_linux_dmabuf_v1_interface, 4);
                }
                return;
            }
            bind(globals.windows, ext_foreign_toplevel_list_v1_interface, 1);
            bind(globals.sources, ext_foreign_toplevel_image_capture_source_manager_v1_interface, 1);
            bind(globals.sessions, ext_image_copy_capture_manager_v1_interface, 1);
        },
    .global_remove = [](void *, wl_registry *, uint32_t) {},
};

struct Frame : ScreenLayout {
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

// Those that there are, by the name that the compositor has for each.
using Handle = Owned<ext_foreign_toplevel_handle_v1, ext_foreign_toplevel_handle_v1_destroy>;
using Handles = std::map<ext_foreign_toplevel_handle_v1 *, std::pair<Handle, std::string>>;

constexpr ext_foreign_toplevel_handle_v1_listener handleListener{
    .closed = [](void *, ext_foreign_toplevel_handle_v1 *) {},
    .done = [](void *, ext_foreign_toplevel_handle_v1 *) {},
    .title = [](void *, ext_foreign_toplevel_handle_v1 *, const char *) {},
    .app_id = [](void *, ext_foreign_toplevel_handle_v1 *, const char *) {},
    .identifier = [](
                      void *data, ext_foreign_toplevel_handle_v1 *handle, const char *identifier
                  ) { static_cast<Handles *>(data)->at(handle).second = identifier; },
};

constexpr ext_foreign_toplevel_list_v1_listener windowsListener{
    .toplevel =
        [](void *data, ext_foreign_toplevel_list_v1 *, ext_foreign_toplevel_handle_v1 *handle) {
            static_cast<Handles *>(data)->try_emplace(handle, Handle(handle), "");
            ext_foreign_toplevel_handle_v1_add_listener(handle, &handleListener, data);
        },
    .finished = [](void *, ext_foreign_toplevel_list_v1 *) {},
};

// What the pictures of a window have to be like, which changes with its size. It is told in any order.
struct Session {
    Frame wanted;
    bool hasFormat = false;
    bool isStopped = false;
};

constexpr ext_image_copy_capture_session_v1_listener sessionListener{
    .buffer_size =
        [](void *data, ext_image_copy_capture_session_v1 *, uint32_t width, uint32_t height) {
            Frame &wanted = static_cast<Session *>(data)->wanted;
            wanted.width = width;
            wanted.height = height;
        },
    .shm_format =
        [](void *data, ext_image_copy_capture_session_v1 *, uint32_t format) {
            auto &session = *static_cast<Session *>(data);
            // The first one that is known stays.
            if (!session.hasFormat && layoutOf(format)) {
                session.hasFormat = true;
                session.wanted.format = format;
            }
        },
    .dmabuf_device = [](void *, ext_image_copy_capture_session_v1 *, wl_array *) {},
    .dmabuf_format = [](void *, ext_image_copy_capture_session_v1 *, uint32_t, wl_array *) {},
    .done =
        [](void *data, ext_image_copy_capture_session_v1 *) {
            auto &session = *static_cast<Session *>(data);
            Frame &wanted = session.wanted;
            wanted.stride = session.hasFormat ? wanted.width * layoutOf(wanted.format)->bytes : 0;
            wanted.isDescribed = true;
        },
    .stopped = [](void *data,
                  ext_image_copy_capture_session_v1 *) { static_cast<Session *>(data)->isStopped = true; },
};

constexpr ext_image_copy_capture_frame_v1_listener windowFrameListener{
    .transform = [](void *, ext_image_copy_capture_frame_v1 *, uint32_t) {},
    .damage = [](void *, ext_image_copy_capture_frame_v1 *, int32_t, int32_t, int32_t, int32_t) {},
    .presentation_time = [](void *, ext_image_copy_capture_frame_v1 *, uint32_t, uint32_t, uint32_t) {},
    .ready = [](void *data,
                ext_image_copy_capture_frame_v1 *) { static_cast<Frame *>(data)->isReady = true; },
    .failed = [](void *data,
                 ext_image_copy_capture_frame_v1 *,
                 uint32_t) { static_cast<Frame *>(data)->hasFailed = true; },
};

// The ways of laying out a picture that the compositor takes from the graphics card.
struct Ways {
    struct Entry {
        uint32_t format;
        uint32_t unused;
        uint64_t way;
    };

    std::vector<Entry> table;
    std::set<uint64_t> found;
};

constexpr zwp_linux_dmabuf_feedback_v1_listener waysListener{
    .done = [](void *, zwp_linux_dmabuf_feedback_v1 *) {},
    .format_table =
        [](void *data, zwp_linux_dmabuf_feedback_v1 *, int32_t file, uint32_t size) {
            auto &table = static_cast<Ways *>(data)->table;
            table.clear();
            if (void *bytes = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, file, 0); bytes != MAP_FAILED) {
                table.resize(size / sizeof(Ways::Entry));
                std::memcpy(table.data(), bytes, table.size() * sizeof(Ways::Entry));
                munmap(bytes, size);
            }
            close(file);
        },
    .main_device = [](void *, zwp_linux_dmabuf_feedback_v1 *, wl_array *) {},
    .tranche_done = [](void *, zwp_linux_dmabuf_feedback_v1 *) {},
    .tranche_target_device = [](void *, zwp_linux_dmabuf_feedback_v1 *, wl_array *) {},
    .tranche_formats =
        [](void *data, zwp_linux_dmabuf_feedback_v1 *, wl_array *indices) {
            auto &ways = *static_cast<Ways *>(data);
            const auto *first = static_cast<const uint16_t *>(indices->data);
            for (size_t at = 0; at < indices->size / sizeof(uint16_t); ++at) {
                if (first[at] < ways.table.size() && ways.table[first[at]].format == DRM_FORMAT_XRGB8888) {
                    ways.found.insert(ways.table[first[at]].way);
                }
            }
        },
    .tranche_flags = [](void *, zwp_linux_dmabuf_feedback_v1 *, uint32_t) {},
};

// Whether the compositor takes memory of the card, which it is asked about: what it does not take would end the
// connection otherwise.
struct Accepted {
    wl_buffer *buffer = nullptr;
    bool isAnswered = false;
};

constexpr zwp_linux_buffer_params_v1_listener acceptedListener{
    .created =
        [](void *data, zwp_linux_buffer_params_v1 *, wl_buffer *buffer) {
            *static_cast<Accepted *>(data) = {.buffer = buffer, .isAnswered = true};
        },
    .failed = [](void *data,
                 zwp_linux_buffer_params_v1 *) { static_cast<Accepted *>(data)->isAnswered = true; },
};

// Runs the events of the queue, and no others, until `done`, the deadline or an interruption.
template <class Condition>
bool wait(
    wl_display *display, wl_event_queue *queue, int interruption, Clock::time_point deadline, Condition done
) {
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
        std::array<pollfd, 2> sources{
            {{.fd = wl_display_get_fd(display), .events = POLLIN, .revents = 0},
             {.fd = interruption, .events = POLLIN, .revents = 0}}
        };
        const int count = left > 0 ? poll(sources.data(), sources.size(), static_cast<int>(left)) : 0;
        if (count <= 0 || sources[1].revents != 0) {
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

// What the compositor writes in, for it and for what draws it.
struct Buffer {
    std::shared_ptr<ScreenMemory> memory;
    Owned<wl_buffer, wl_buffer_destroy> proxy;
};

wl_buffer *shareMemory(wl_shm *shared, const ScreenMemory &memory) {
    const ScreenLayout &layout = memory.layout();
    const auto stride = static_cast<int32_t>(layout.stride);
    const auto height = static_cast<int32_t>(layout.height);
    wl_shm_pool *pool = wl_shm_create_pool(shared, memory.file(), stride * height);
    wl_buffer *buffer =
        wl_shm_pool_create_buffer(pool, 0, static_cast<int32_t>(layout.width), height, stride, layout.format);
    wl_shm_pool_destroy(pool);
    return buffer;
}

// One of the pictures of what is behind, where the compositor left it.
class LivePixels final : public lightmorph::ImageSource {
    public:
    explicit LivePixels(std::shared_ptr<const ScreenMemory> memory) : memory_(std::move(memory)) {
        frame_.planes[0] = memory_->plane();
        frame_.planeCount = 1;
        frame_.width = memory_->layout().width;
        frame_.height = memory_->layout().height;
    }

    lightmorph::Size pixelSize() const override {
        return {static_cast<double>(frame_.width), static_cast<double>(frame_.height)};
    }

    const lightmorph::VideoFrame *videoFrame() const override {
        return &frame_;
    }

    bool isOpaque() const override {
        return true;
    }

    // For what does not draw it from there.
    bool rasterize(
        size_t width, size_t height, lightmorph::Size size, std::vector<uint8_t> &output
    ) const override {
        auto values = memory_->values();
        if (values.empty()) {
            return false;
        }
        for (uint32_t &value : values) {
            value |= 0xff000000U;
        }
        return Pixels(frame_.width, frame_.height, std::move(values), true)
            .rasterize(width, height, size, output);
    }

    // What the ones after it come from, which the first one has until it is followed.
    mutable std::shared_ptr<ScreenSource> next;

    private:
    std::shared_ptr<const ScreenMemory> memory_;
    lightmorph::VideoFrame frame_;
};

} // namespace

struct ScreenSource::Connection {
    wl_display *display = nullptr;
    wl_output *output = nullptr;
    PictureSubject subject;

    // The last ones go first, and the queue after all that is in it.
    Owned<wl_event_queue, wl_event_queue_destroy> queue{};
    Owned<void, wl_proxy_wrapper_destroy> wrapper{};
    Owned<wl_registry, wl_registry_destroy> registry{};
    Owned<wl_shm, wl_shm_destroy> memory{};
    Owned<zwlr_screencopy_manager_v1, zwlr_screencopy_manager_v1_destroy> screens{};
    Owned<dewmorph_backdrop_manager_v1, dewmorph_backdrop_manager_v1_destroy> backdrops{};
    Owned<zwp_linux_dmabuf_v1, zwp_linux_dmabuf_v1_destroy> cardBuffers{};
    Owned<ext_foreign_toplevel_list_v1, ext_foreign_toplevel_list_v1_destroy> windows{};
    Owned<
        ext_foreign_toplevel_image_capture_source_manager_v1,
        ext_foreign_toplevel_image_capture_source_manager_v1_destroy>
        sources{};
    Owned<ext_image_copy_capture_manager_v1, ext_image_copy_capture_manager_v1_destroy> sessions{};
    Handles handles{};
    Owned<ext_image_capture_source_v1, ext_image_capture_source_v1_destroy> source{};
    Owned<ext_image_copy_capture_session_v1, ext_image_copy_capture_session_v1_destroy> session{};
    Session state{};

    // Null where the picture has to go through the processor.
    std::shared_ptr<gbm_device> card{};
    Ways ways{};
    // The compositor writes one while the others are read.
    std::vector<Buffer> buffers{};
    std::shared_ptr<ScreenMemory> written{};
    Frame frame{};
    std::shared_ptr<ScreenMemory> taken{};
    Frame picture{};
    // Of what is written.
    wl_buffer *target = nullptr;
    Owned<zwlr_screencopy_frame_v1, zwlr_screencopy_frame_v1_destroy> screenRequest{};
    Owned<ext_image_copy_capture_frame_v1, ext_image_copy_capture_frame_v1_destroy> windowRequest{};

    const int interruption = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);

    ~Connection() {
        close(interruption);
    }

    bool isPending() const {
        return screenRequest || windowRequest;
    }

    template <class Condition> bool waitUntil(Clock::time_point deadline, Condition done) {
        return wait(display, queue.get(), interruption, deadline, done);
    }

    // Until the compositor has answered to all that it was asked.
    bool synchronize(Clock::time_point deadline) {
        const Owned<wl_callback, wl_callback_destroy> callback(
            wl_display_sync(static_cast<wl_display *>(wrapper.get()))
        );
        bool isDone = false;
        static constexpr wl_callback_listener listener{.done = [](void *data, wl_callback *, uint32_t) {
            *static_cast<bool *>(data) = true;
        }};
        wl_callback_add_listener(callback.get(), &listener, &isDone);
        return waitUntil(deadline, [&] { return isDone; });
    }

    bool open(Clock::time_point deadline) {
        // SDL's events stay for SDL.
        queue.reset(wl_display_create_queue(display));
        wrapper.reset(wl_proxy_create_wrapper(display));
        wl_proxy_set_queue(static_cast<wl_proxy *>(wrapper.get()), queue.get());
        registry.reset(wl_display_get_registry(static_cast<wl_display *>(wrapper.get())));
        Globals globals{.isForWindow = !subject.window.empty(), .isBeneath = subject.beneath != nullptr};
        wl_registry_add_listener(registry.get(), &registryListener, &globals);
        const bool hasAnswered = synchronize(deadline);
        memory.reset(globals.memory);
        screens.reset(globals.screens);
        backdrops.reset(globals.backdrops);
        cardBuffers.reset(globals.card);
        windows.reset(globals.windows);
        sources.reset(globals.sources);
        sessions.reset(globals.sessions);
        if (!hasAnswered || !memory) {
            return false;
        }
        if (subject.window.empty()) {
            return screens && findCard(deadline);
        }
        if (!windows || !sources || !sessions) {
            return false;
        }
        ext_foreign_toplevel_list_v1_add_listener(windows.get(), &windowsListener, &handles);
        // The first time it tells which there are, and the second one what they are called.
        if (!synchronize(deadline) || !synchronize(deadline)) {
            return false;
        }
        const auto wanted = std::ranges::find_if(handles, [this](const auto &each) {
            return each.second.second == subject.window;
        });
        if (wanted == handles.end()) {
            return false;
        }
        source.reset(
            ext_foreign_toplevel_image_capture_source_manager_v1_create_source(sources.get(), wanted->first)
        );
        session.reset(ext_image_copy_capture_manager_v1_create_session(
            sessions.get(),
            source.get(),
            subject.showsPointer ? EXT_IMAGE_COPY_CAPTURE_MANAGER_V1_OPTIONS_PAINT_CURSORS : 0
        ));
        ext_image_copy_capture_session_v1_add_listener(session.get(), &sessionListener, &state);
        return true;
    }

    // False only when the compositor does not answer.
    bool findCard(Clock::time_point deadline) {
        if (!backdrops || !cardBuffers) {
            return true;
        }
        const Owned<zwp_linux_dmabuf_feedback_v1, zwp_linux_dmabuf_feedback_v1_destroy> feedback(
            zwp_linux_dmabuf_v1_get_default_feedback(cardBuffers.get())
        );
        zwp_linux_dmabuf_feedback_v1_add_listener(feedback.get(), &waysListener, &ways);
        if (!synchronize(deadline)) {
            return false;
        }
        card = openCard();
        return true;
    }

    Buffer makeBuffer(const ScreenLayout &layout, Clock::time_point deadline) {
        if (card && layout.format == WL_SHM_FORMAT_XRGB8888) {
            if (Buffer buffer = makeBufferOnCard(layout, deadline); buffer.proxy) {
                return buffer;
            }
            card = nullptr;
        }
        Buffer buffer{.memory = ScreenMemory::make(layout), .proxy = nullptr};
        if (buffer.memory) {
            buffer.proxy.reset(shareMemory(memory.get(), *buffer.memory));
        }
        return buffer;
    }

    Buffer makeBufferOnCard(const ScreenLayout &layout, Clock::time_point deadline) {
        Buffer buffer{
            .memory = ScreenMemory::makeOnCard(card, layout, {ways.found.begin(), ways.found.end()}),
            .proxy = nullptr
        };
        if (!buffer.memory) {
            return buffer;
        }
        const auto plane = buffer.memory->plane();
        const Owned<zwp_linux_buffer_params_v1, zwp_linux_buffer_params_v1_destroy> request(
            zwp_linux_dmabuf_v1_create_params(cardBuffers.get())
        );
        Accepted accepted;
        zwp_linux_buffer_params_v1_add_listener(request.get(), &acceptedListener, &accepted);
        zwp_linux_buffer_params_v1_add(
            request.get(),
            plane.buffer,
            0,
            static_cast<uint32_t>(plane.offset),
            static_cast<uint32_t>(plane.bytesPerRow),
            static_cast<uint32_t>(plane.modifier >> 32),
            static_cast<uint32_t>(plane.modifier)
        );
        zwp_linux_buffer_params_v1_create(
            request.get(),
            static_cast<int32_t>(layout.width),
            static_cast<int32_t>(layout.height),
            DRM_FORMAT_XRGB8888,
            0
        );
        waitUntil(deadline, [&] { return accepted.isAnswered; });
        buffer.proxy.reset(accepted.buffer);
        return buffer;
    }

    // Whether there is memory for what the compositor is going to write.
    bool prepare(const ScreenLayout &wanted, Clock::time_point deadline) {
        const auto layout = layoutOf(wanted.format);
        constexpr uint32_t largest = 16384;
        if (!layout || wanted.width == 0 || wanted.height == 0 || wanted.width > largest ||
            wanted.height > largest || wanted.stride < wanted.width * layout->bytes ||
            wanted.stride > largest * 8) {
            return false;
        }
        written = nullptr;
        std::erase_if(buffers, [&](const Buffer &each) { return each.memory->layout() != wanted; });
        // What draws keeps the memory until it has been drawn.
        auto free = std::ranges::find_if(buffers, [](const Buffer &each) {
            return each.memory.use_count() == 1;
        });
        if (free == buffers.end()) {
            Buffer made = makeBuffer(wanted, deadline);
            if (!made.proxy) {
                return false;
            }
            free = buffers.insert(buffers.end(), std::move(made));
        }
        written = free->memory;
        target = free->proxy.get();
        return true;
    }

    // Asks for a picture: the first one as it is, and the others once something has changed.
    bool ask(Clock::time_point deadline) {
        frame = {};
        if (session) {
            if (!waitUntil(deadline, [this] { return state.wanted.isDescribed || state.isStopped; }) ||
                state.isStopped || !prepare(state.wanted, deadline)) {
                return false;
            }
            frame = state.wanted;
            windowRequest.reset(ext_image_copy_capture_session_v1_create_frame(session.get()));
            auto *request = windowRequest.get();
            ext_image_copy_capture_frame_v1_add_listener(request, &windowFrameListener, &frame);
            ext_image_copy_capture_frame_v1_attach_buffer(request, target);
            ext_image_copy_capture_frame_v1_damage_buffer(
                request, 0, 0, static_cast<int32_t>(frame.width), static_cast<int32_t>(frame.height)
            );
            ext_image_copy_capture_frame_v1_capture(request);
            return true;
        }
        const SDL_Rect &part = subject.part;
        screenRequest.reset(zwlr_screencopy_manager_v1_capture_output_region(
            screens.get(), subject.showsPointer, output, part.x, part.y, part.w, part.h
        ));
        zwlr_screencopy_frame_v1_add_listener(screenRequest.get(), &frameListener, &frame);
        if (backdrops) {
            dewmorph_backdrop_manager_v1_show_beneath(backdrops.get(), screenRequest.get(), subject.beneath);
        }
        if (!waitUntil(deadline, [this] { return frame.isDescribed || frame.hasFailed; }) ||
            frame.hasFailed || !prepare(frame, deadline)) {
            screenRequest.reset();
            return false;
        }
        (taken ? zwlr_screencopy_frame_v1_copy_with_damage
               : zwlr_screencopy_frame_v1_copy)(screenRequest.get(), target);
        return true;
    }
};

ScreenSource::ScreenSource(SDL_Window *window, PictureSubject subject)
    : connection_(std::make_unique<Connection>()) {
    const SDL_DisplayID screen = SDL_GetDisplayForWindow(window);
    SDL_Rect whole{};
    // shortcut: a turned screen gives its picture unturned, and is left without one; turn it here when
    // someone has such a screen.
    if (subject.window.empty() &&
        SDL_GetCurrentDisplayOrientation(screen) != SDL_GetNaturalDisplayOrientation(screen)) {
        return;
    }
    // Compositors fail when a part leaves the screen.
    if (!SDL_GetDisplayBounds(screen, &whole)) {
        return;
    }
    whole.x = whole.y = 0;
    if (subject.window.empty() && !SDL_GetRectIntersection(&whole, &subject.part, &subject.part)) {
        return;
    }
    connection_->subject = std::move(subject);
    connection_->output = static_cast<wl_output *>(SDL_GetPointerProperty(
        SDL_GetDisplayProperties(screen), SDL_PROP_DISPLAY_WAYLAND_WL_OUTPUT_POINTER, nullptr
    ));
    if (connection_->output) {
        connection_->display = static_cast<wl_display *>(SDL_GetPointerProperty(
            SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr
        ));
    }
}

ScreenSource::~ScreenSource() = default;

ScreenSource::Answer ScreenSource::take(std::chrono::milliseconds patience) {
    Connection &own = *connection_;
    const auto deadline = Clock::now() + patience;
    if (!own.display || (!own.queue && !own.open(deadline))) {
        return Answer::Gone;
    }
    // What a picture is going to be like is told at once, also to who does not wait for it.
    if (!own.isPending() && !own.ask(std::max(deadline, Clock::now() + leastPatience))) {
        return own.state.isStopped ? Answer::Gone : Answer::Late;
    }
    if (!own.waitUntil(deadline, [&] {
            return own.frame.isReady || own.frame.hasFailed || own.state.isStopped;
        })) {
        return Answer::Late;
    }
    own.screenRequest.reset();
    own.windowRequest.reset();
    if (!own.frame.isReady) {
        // The compositor may not draw in what is on the card, and a window that has another size is asked for
        // again.
        if (own.written && own.written->isOnCard()) {
            own.card = nullptr;
            own.written = nullptr;
            own.buffers.clear();
        }
        return own.state.isStopped ? Answer::Gone : Answer::Late;
    }
    own.taken = std::exchange(own.written, nullptr);
    own.picture = own.frame;
    return Answer::Taken;
}

void ScreenSource::interrupt() {
    eventfd_write(connection_->interruption, 1);
}

bool ScreenSource::isBeneath() const {
    return connection_->backdrops != nullptr;
}

ScreenSource::Picture ScreenSource::picture() const {
    const Frame &frame = connection_->picture;
    const uint8_t *bytes = connection_->taken->plane().pixels;
    const auto stride = static_cast<ptrdiff_t>(frame.stride);
    return {
        .format = frame.format,
        .width = frame.width,
        .height = frame.height,
        .firstRow = frame.isUpsideDown ? bytes + stride * (frame.height - 1) : bytes,
        .stride = frame.isUpsideDown ? -stride : stride,
        .bytesPerPixel = layoutOf(frame.format)->bytes
    };
}

std::shared_ptr<const Image> ScreenSource::image() const {
    if (isBeneath() && connection_->picture.format == WL_SHM_FORMAT_XRGB8888 &&
        !connection_->picture.isUpsideDown) {
        return Image::fromSource(
            std::make_shared<LivePixels>(connection_->taken),
            static_cast<double>(connection_->picture.width) / connection_->subject.part.w
        );
    }
    const Picture picture = this->picture();
    const Layout layout = *layoutOf(picture.format);
    const PictureSubject &subject = connection_->subject;
    // The screen has nothing behind it.
    const bool isOpaque = subject.window.empty() || (picture.format != WL_SHM_FORMAT_ARGB8888 &&
                                                     picture.format != WL_SHM_FORMAT_ABGR8888);
    std::vector<uint32_t> values(size_t(picture.width) * picture.height);
    for (uint32_t y = 0; y < picture.height; ++y) {
        const uint8_t *row = picture.firstRow + picture.stride * static_cast<ptrdiff_t>(y);
        uint32_t *to = values.data() + size_t(y) * picture.width;
        for (uint32_t x = 0; x < picture.width; ++x) {
            uint32_t value = 0;
            std::memcpy(&value, row + size_t(x) * layout.bytes, layout.bytes);
            to[x] = (isOpaque ? 0xff000000U : value & 0xff000000U) | (value >> layout.red & 0xffU) << 16 |
                    (value >> layout.green & 0xffU) << 8 | (value >> layout.blue & 0xffU);
        }
    }
    return Image::fromSource(
        std::make_shared<Pixels>(picture.width, picture.height, std::move(values), isOpaque),
        subject.part.w > 0 ? static_cast<double>(picture.width) / subject.part.w : 1
    );
}

std::shared_ptr<const Image>
pictureOf(SDL_Window *window, PictureSubject subject, std::chrono::milliseconds patience) {
    ScreenSource source(window, std::move(subject));
    return source.take(patience) == ScreenSource::Answer::Taken ? source.image() : nullptr;
}

std::shared_ptr<const Image> pictureBehind(SDL_Window *window, SDL_Rect part) {
    const auto source =
        std::make_shared<ScreenSource>(window, PictureSubject{.part = part, .beneath = surfaceOf(window)});
    if (source->take(std::chrono::milliseconds(500)) != ScreenSource::Answer::Taken) {
        return nullptr;
    }
    auto picture = source->image();
    if (const auto *live = dynamic_cast<const LivePixels *>(picture->source().get())) {
        live->next = source;
    }
    return picture;
}

bool isLive(const Image &picture) {
    return dynamic_cast<const LivePixels *>(picture.source().get()) != nullptr;
}

namespace {

// Takes one after another, each once the one before is in its place, so that no more are taken than are seen.
class Follower final : public std::enable_shared_from_this<Follower> {
    public:
    using Changed = std::function<void(const std::shared_ptr<const Image> &)>;

    Follower(std::shared_ptr<ScreenSource> source, Changed changed)
        : source_(std::move(source)), changed_(std::move(changed)) {}

    ~Follower() {
        thread_.request_stop();
        source_->interrupt();
    }

    void start() {
        thread_ = std::jthread([this, weak = weak_from_this()](const std::stop_token &stops) {
            while (!stops.stop_requested()) {
                const auto answer = source_->take(std::chrono::seconds(10));
                if (answer == ScreenSource::Answer::Gone) {
                    return;
                }
                std::unique_lock lock(mutex_);
                if (answer == ScreenSource::Answer::Late) {
                    // A compositor that says no at once is not asked without end.
                    wakes_.wait_for(lock, stops, std::chrono::milliseconds(100), [] { return false; });
                    continue;
                }
                isSeen_ = false;
                performOnMainThread([weak, picture = source_->image()] {
                    if (const auto self = weak.lock()) {
                        self->changed_(picture);
                        const std::scoped_lock guard(self->mutex_);
                        self->isSeen_ = true;
                        self->wakes_.notify_all();
                    }
                });
                wakes_.wait(lock, stops, [this] { return isSeen_; });
            }
        });
    }

    private:
    const std::shared_ptr<ScreenSource> source_;
    const Changed changed_;
    std::mutex mutex_;
    std::condition_variable_any wakes_;
    bool isSeen_ = true;
    // The last one, for it to end before the others go.
    std::jthread thread_;
};

class LiveView final : public ImageView {
    public:
    using ImageView::ImageView;

    std::shared_ptr<void> following;
};

} // namespace

std::shared_ptr<void>
follow(const Image &picture, std::function<void(const std::shared_ptr<const Image> &)> changed) {
    const auto *live = dynamic_cast<const LivePixels *>(picture.source().get());
    if (!live || !live->next) {
        return nullptr;
    }
    auto follower = std::make_shared<Follower>(std::exchange(live->next, nullptr), std::move(changed));
    follower->start();
    return follower;
}

std::shared_ptr<ImageView> makeLiveView(const std::shared_ptr<const Image> &picture) {
    const auto view = std::make_shared<LiveView>(picture);
    view->following =
        follow(*picture, [weak = std::weak_ptr<LiveView>(view)](const std::shared_ptr<const Image> &next) {
            if (const auto shown = weak.lock()) {
                shown->setImage(next);
            }
        });
    return view;
}

} // namespace dewmorph
