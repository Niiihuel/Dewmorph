//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Services/ServiceLoop.h"
#include <SDL3/SDL.h>
#include <memory>

namespace dewmorph {
namespace {

using Work = std::function<void()>;

constexpr unsigned retryDelay = 2000;

} // namespace

ServiceLoop::ServiceLoop() : context_(g_main_context_new()), loop_(g_main_loop_new(context_, FALSE)) {}

ServiceLoop::~ServiceLoop() {
    stop();
    g_main_loop_unref(loop_);
    g_main_context_unref(context_);
}

void ServiceLoop::start(std::function<bool()> open, std::function<void()> close) {
    // Before there is another thread: GLib locks itself up when one asks for the files while another one asks
    // for the settings, both for the first time.
    g_vfs_get_default();
    thread_ = std::thread([this, open = std::move(open), close = std::move(close)] {
        // What the libraries start here reports to the context that is the thread's own.
        g_main_context_push_thread_default(context_);
        while (!stops_) {
            if (open()) {
                g_main_loop_run(loop_);
            }
            close();
            if (!stops_) {
                perform([this] { interrupt(); }, retryDelay);
                g_main_loop_run(loop_);
            }
        }
        g_main_context_pop_thread_default(context_);
    });
}

void ServiceLoop::stop() {
    if (thread_.joinable()) {
        stops_ = true;
        // Through the loop, which may not run yet.
        perform([this] { interrupt(); });
        thread_.join();
    }
}

void ServiceLoop::interrupt() {
    g_main_loop_quit(loop_);
}

void ServiceLoop::perform(Work work, unsigned delayInMilliseconds) {
    GSource *source = delayInMilliseconds ? g_timeout_source_new(delayInMilliseconds) : g_idle_source_new();
    g_source_set_priority(source, G_PRIORITY_DEFAULT);
    g_source_set_callback(
        source,
        [](gpointer data) -> gboolean {
            (*static_cast<Work *>(data))();
            return G_SOURCE_REMOVE;
        },
        new Work(std::move(work)),
        [](gpointer data) { delete static_cast<Work *>(data); }
    );
    g_source_attach(source, context_);
    g_source_unref(source);
}

void performOnMainThread(Work work) {
    auto held = std::make_unique<Work>(std::move(work));
    const auto run = [](void *data) { (*std::unique_ptr<Work>(static_cast<Work *>(data)))(); };
    if (SDL_RunOnMainThread(run, held.get(), false)) {
        // `run` has it now.
        (void)held.release();
    }
}

} // namespace dewmorph
