//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/CompositorService.h"
#include "Applications/ApplicationIcon.h"
#include "Services/ServiceLoop.h"
#include <cstdio>
#include <cstdlib>
#include <gio/gio.h>
#include <gio/gunixsocketaddress.h>
#include <optional>
#include <string_view>
#include <wp/wp.h>

namespace dewmorph {
namespace {

// The seconds that an answer may take.
constexpr unsigned patience = 2;

// WirePlumber's reader, whose format has JSON in it.
struct Release {
    void operator()(WpSpaJson *value) const {
        wp_spa_json_unref(value);
    }
};

using Json = std::unique_ptr<WpSpaJson, Release>;

Json member(const Json &object, const char *key) {
    WpSpaJson *value = nullptr;
    if (object && wp_spa_json_is_object(object.get())) {
        wp_spa_json_object_get(object.get(), key, "J", &value, nullptr);
    }
    return Json(value);
}

// Empty when it is not a text, as null.
std::string text(const Json &value) {
    if (!value || !wp_spa_json_is_string(value.get())) {
        return "";
    }
    g_autofree char *result = wp_spa_json_parse_string(value.get());
    return result ? result : "";
}

bool isTrue(const Json &value) {
    gboolean result = FALSE;
    return value && wp_spa_json_parse_boolean(value.get(), &result) && result;
}

// 0, which no window has, when it is not a number.
int number(const Json &value) {
    int result = 0;
    return value && wp_spa_json_parse_int(value.get(), &result) ? result : 0;
}

} // namespace

void WindowList::read(const char *event) {
    const Json line(wp_spa_json_new_wrap_string(event));
    const std::string kind = text(member(line, "event"));
    const Json data = member(line, "data");
    const auto add = [this](const Json &window) {
        if (const int id = number(member(window, "id"))) {
            windows_[id] = {
                .application = text(member(window, "app-id")),
                .isZoomed = isTrue(member(window, "maximized")),
                .isFullScreen = isTrue(member(window, "fullscreened"))
            };
        }
    };
    if (kind == "windows" && data && wp_spa_json_is_object(data.get())) {
        windows_.clear();
        g_autoptr(WpIterator) iterator = wp_spa_json_new_iterator(data.get());
        g_auto(GValue) value = G_VALUE_INIT;
        // The names of the members, which are the windows' numbers, come between them.
        for (; wp_iterator_next(iterator, &value); g_value_unset(&value)) {
            auto *each = static_cast<WpSpaJson *>(g_value_get_boxed(&value));
            if (wp_spa_json_is_object(each)) {
                add(Json(wp_spa_json_ref(each)));
            }
        }
    } else if (kind == "window-changed") {
        add(data);
    } else if (kind == "window-closed") {
        windows_.erase(number(member(data, "id")));
    } else if (kind == "focused-window-changed") {
        focused_ = number(member(data, "id"));
    }
}

const WindowList::Window *WindowList::focused() const {
    const auto found = windows_.find(focused_);
    return found != windows_.end() ? &found->second : nullptr;
}

std::vector<std::string> WindowList::requests(WindowAction action) const {
    const Window *focused = this->focused();
    if (!focused) {
        return {};
    }
    const auto ask = [](const char *what, int window) {
        return std::string(R"({"action":{")") + what + R"(":{"window-id":)" + std::to_string(window) + "}}}";
    };
    const auto change = [this](const char *what) {
        return std::string(R"({"action-on":{"window":)") + std::to_string(focused_) + R"(,"action":")" +
               what + "\"}}";
    };
    switch (action) {
        case WindowAction::Quit: {
            std::vector<std::string> all;
            for (const auto &[id, window] : windows_) {
                // Windows that do not say whose they are are not of the same application.
                if (id == focused_ ||
                    (!focused->application.empty() && window.application == focused->application)) {
                    all.push_back(ask("close-window", id));
                }
            }
            return all;
        }
        case WindowAction::Close:
            return {ask("close-window", focused_)};
        case WindowAction::Minimize:
            return {ask("minimize-window", focused_)};
        case WindowAction::Zoom:
            return {change("maximize-window-to-edges")};
        case WindowAction::FullScreen:
            return {change("fullscreen-window")};
    }
    return {};
}

class CompositorService::Connection {
    public:
    Connection(std::string path, Handler changed)
        : path_(std::move(path)), handler_(std::make_shared<Handler>(std::move(changed))) {
        loop_.start([this] { return open(); }, [this] { close(); });
    }

    ~Connection() {
        loop_.stop();
    }

    void perform(WindowAction action) {
        loop_.perform([this, action] {
            for (const std::string &request : windows_.requests(action)) {
                ask(request);
            }
        });
    }

    void askLater(std::string request) {
        loop_.perform([this, request = std::move(request)] { ask(request); });
    }

    private:
    GSocketConnection *connect(unsigned timeout) {
        g_autoptr(GSocketClient) client = g_socket_client_new();
        g_socket_client_set_timeout(client, timeout);
        g_autoptr(GSocketAddress) address = g_unix_socket_address_new(path_.c_str());
        return g_socket_client_connect(client, G_SOCKET_CONNECTABLE(address), nullptr, nullptr);
    }

    static bool write(GSocketConnection *socket, const std::string &request) {
        const std::string line = request + "\n";
        GOutputStream *output = g_io_stream_get_output_stream(G_IO_STREAM(socket));
        return g_output_stream_write_all(output, line.data(), line.size(), nullptr, nullptr, nullptr);
    }

    // On a connection of its own, since the other one only tells what happens.
    void ask(const std::string &request) {
        g_autoptr(GSocketConnection) socket = connect(patience);
        if (!socket || !write(socket, request)) {
            std::fprintf(stderr, "Dewmorph: the compositor does not listen\n");
            return;
        }
        g_autoptr(GDataInputStream) input =
            g_data_input_stream_new(g_io_stream_get_input_stream(G_IO_STREAM(socket)));
        g_autofree char *answer = g_data_input_stream_read_line(input, nullptr, nullptr, nullptr);
        if (answer && std::string_view(answer).starts_with(R"({"error")")) {
            std::fprintf(stderr, "Dewmorph: the compositor says %s\n", answer);
        }
    }

    bool open() {
        cancellable_ = g_cancellable_new();
        socket_ = connect(0);
        if (!socket_ || !write(socket_, R"("subscribe")")) {
            return false;
        }
        input_ = g_data_input_stream_new(g_io_stream_get_input_stream(G_IO_STREAM(socket_)));
        next();
        return true;
    }

    void close() {
        g_cancellable_cancel(cancellable_);
        g_clear_object(&cancellable_);
        g_clear_object(&input_);
        g_clear_object(&socket_);
        windows_ = {};
        publish();
    }

    void next() {
        g_data_input_stream_read_line_async(input_, G_PRIORITY_DEFAULT, cancellable_, received, this);
    }

    static void received(GObject *input, GAsyncResult *result, gpointer data) {
        g_autoptr(GError) error = nullptr;
        g_autofree char *line =
            g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(input), result, nullptr, &error);
        // What was cancelled is of a connection that is gone.
        if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
            return;
        }
        auto &self = *static_cast<Connection *>(data);
        if (!line) {
            self.loop_.interrupt();
            return;
        }
        self.windows_.read(line);
        self.publish();
        self.next();
    }

    void publish() {
        ApplicationState state;
        if (const WindowList::Window *window = windows_.focused()) {
            // Its entry is a file, and windows tell of themselves many times a second.
            const auto [name, isNew] = names_.try_emplace(window->application);
            if (isNew) {
                name->second = applicationName(window->application);
            }
            state = {
                .name = name->second, .isZoomed = window->isZoomed, .isFullScreen = window->isFullScreen
            };
        }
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

    const std::string path_;
    // Of the main thread, which gets nothing more once this is gone.
    const std::shared_ptr<Handler> handler_;
    ServiceLoop loop_;

    // Of the thread.
    GCancellable *cancellable_ = nullptr;
    GSocketConnection *socket_ = nullptr;
    GDataInputStream *input_ = nullptr;
    WindowList windows_;
    std::map<std::string, std::string> names_;
    ApplicationState published_;
};

CompositorService::CompositorService(Handler changed) {
    if (const char *path = std::getenv("AQUA_SOCKET_PATH"); path && *path) {
        connection_ = std::make_unique<Connection>(path, std::move(changed));
    }
}

CompositorService::~CompositorService() = default;

void CompositorService::perform(WindowAction action) {
    if (connection_) {
        connection_->perform(action);
    }
}

bool CompositorService::lock() {
    if (connection_) {
        connection_->askLater(R"({"action":"lock"})");
    }
    return connection_ != nullptr;
}

bool CompositorService::sleep() {
    if (connection_) {
        connection_->askLater(R"({"action":"suspend"})");
    }
    return connection_ != nullptr;
}

} // namespace dewmorph
