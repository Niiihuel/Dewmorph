//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Windows/PanelProgram.h"
#include "Morphglass/Events/EventDispatcher.h"
#include <cstdio>
#include <sys/socket.h>
#include <utility>

namespace dewmorph {
namespace {
using namespace morphglass;

// One that falls as it starts would take all of the processor.
constexpr unsigned restartDelay = 5000;

} // namespace

PanelProgram::PanelProgram(
    std::string program, std::string screen, std::function<void(const std::string &word)> told
)
    : name_(std::move(program)), screen_(std::move(screen)),
      handler_(std::make_shared<std::function<void(const std::string &word)>>(std::move(told))) {
    loop_.start([] { return true; }, [this] { hangUp(); });
}

PanelProgram::~PanelProgram() {
    loop_.stop();
}

void PanelProgram::setShown(bool isShown) {
    loop_.perform([this, isShown] {
        if (std::exchange(isShown_, isShown) != isShown) {
            isShown ? start() : hangUp();
        }
    });
}

void PanelProgram::start() {
    int ends[2];
    if (program_ || socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends) != 0) {
        return;
    }
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE);
    g_subprocess_launcher_take_stdin_fd(launcher, ends[1]);
    g_autoptr(GSocket) socket = g_socket_new_from_fd(ends[0], nullptr);
    line_ = g_socket_connection_factory_create_connection(socket);
    words_ = g_data_input_stream_new(g_io_stream_get_input_stream(G_IO_STREAM(line_)));
    ending_ = g_cancellable_new();
    program_ =
        g_subprocess_launcher_spawn(launcher, &error, "/proc/self/exe", name_.c_str(), screen_.c_str(), nullptr);
    if (!program_) {
        std::fprintf(stderr, "Dewmorph: the %s cannot be shown: %s\n", name_.c_str(), error->message);
        hangUp();
        return;
    }
    listen();
    for (const auto &[word, rest] : said_) {
        tell(word, rest);
    }
    g_subprocess_wait_async(
        program_,
        nullptr,
        [](GObject *program, GAsyncResult *, gpointer data) {
            auto *self = static_cast<PanelProgram *>(data);
            // Not one that was told to end.
            if (G_SUBPROCESS(program) != self->program_) {
                return;
            }
            self->hangUp();
            self->loop_.perform(
                [self] {
                    if (self->isShown_) {
                        self->start();
                    }
                },
                restartDelay
            );
        },
        this
    );
}

void PanelProgram::say(const std::string &word, std::string rest) {
    loop_.perform([this, word, rest = std::move(rest)] {
        const auto [known, isNew] = said_.try_emplace(word);
        if (std::exchange(known->second, rest) != rest || isNew) {
            tell(word, rest);
        }
    });
}

void PanelProgram::tell(const std::string &word, const std::string &rest) {
    if (line_) {
        const std::string whole = word + " " + rest + "\n";
        // It may have ended, which is told apart.
        g_output_stream_write_all(
            g_io_stream_get_output_stream(G_IO_STREAM(line_)),
            whole.data(),
            whole.size(),
            nullptr,
            ending_,
            nullptr
        );
    }
}

void PanelProgram::listen() {
    g_data_input_stream_read_line_async(
        words_,
        G_PRIORITY_DEFAULT,
        ending_,
        [](GObject *input, GAsyncResult *result, gpointer data) {
            g_autoptr(GError) error = nullptr;
            g_autofree char *line =
                g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(input), result, nullptr, &error);
            // It ended, and this may have too.
            if (!line) {
                return;
            }
            auto *self = static_cast<PanelProgram *>(data);
            performOnMainThread([handler = std::weak_ptr(self->handler_), word = std::string(line)] {
                if (const auto told = handler.lock()) {
                    (*told)(word);
                }
            });
            self->listen();
        },
        this
    );
}

void PanelProgram::hangUp() {
    if (ending_) {
        g_cancellable_cancel(ending_);
    }
    g_clear_object(&ending_);
    g_clear_object(&program_);
    g_clear_object(&words_);
    if (line_) {
        g_io_stream_close(G_IO_STREAM(line_), nullptr, nullptr);
    }
    g_clear_object(&line_);
}

} // namespace dewmorph
