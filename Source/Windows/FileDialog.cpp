//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/FileDialog.h"
#include "Services/ServiceLoop.h"
#include <cstdio>
#include <memory>

namespace dewmorph {
namespace {

using Answer = std::function<void(std::optional<std::string>)>;

void SDLCALL answer(void *data, const char *const *files, int) {
    const std::shared_ptr<Answer> done(static_cast<Answer *>(data));
    if (!files) {
        std::fprintf(stderr, "Dewmorph: there is nothing to choose a file with: %s\n", SDL_GetError());
    }
    std::optional<std::string> file;
    if (files && *files) {
        file = *files;
    }
    // It may be told on another thread.
    performOnMainThread([done, file] { (*done)(file); });
}

void ask(SDL_Window *window, const char *kind, const char *extensions, Answer done) {
    const SDL_DialogFileFilter filter{kind, extensions};
    SDL_ShowOpenFileDialog(answer, new Answer(std::move(done)), window, &filter, 1, nullptr, false);
}

} // namespace

void chooseFile(SDL_Window *window, const char *kind, const char *extensions, std::function<void(std::string)> done) {
    ask(window, kind, extensions, [done = std::move(done)](const auto &file) {
        if (file) {
            done(*file);
        }
    });
}

void chooseNewFile(SDL_Window *window, const std::string &proposed, std::function<void(std::string)> done) {
    SDL_ShowSaveFileDialog(
        answer,
        new Answer([done = std::move(done)](const auto &file) {
            if (file) {
                done(*file);
            }
        }),
        window,
        nullptr,
        0,
        proposed.c_str()
    );
}

std::optional<std::string> waitForFile(SDL_Window *, const char *kind, const char *extensions) {
    std::optional<std::string> chosen;
    bool isAnswered = false;
    // Over no window, since its own is not seen yet.
    ask(nullptr, kind, extensions, [&](const auto &file) {
        chosen = file;
        isAnswered = true;
    });
    for (SDL_Event event; !isAnswered && SDL_WaitEvent(&event);) {
    }
    return chosen;
}

} // namespace dewmorph
