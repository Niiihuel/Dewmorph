//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Services/ServiceLoop.h"
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace dewmorph {

// The programs that have a camera of the computer open. The kernel says when one is opened or closed, and the
// open files of the processes say by whom. The ones that see it through PipeWire are told by AudioService.
// shortcut: a process of another user is not seen, since its files cannot be read; ask something with more
// rights if a camera of a system service has to be told.
class CameraService final {
    public:
    // By name, in order. Called on the main thread.
    using Handler = std::function<void(const std::vector<std::string> &programs)>;

    explicit CameraService(Handler changed, std::filesystem::path devices = "/dev");

    ~CameraService();

    CameraService(const CameraService &) = delete;

    CameraService &operator=(const CameraService &) = delete;

    private:
    bool open();

    void close();

    // Programs open them for a moment to know which ones there are.
    void lookSoon();

    void look();

    const std::shared_ptr<Handler> handler_;
    const std::filesystem::path devices_;
    std::vector<std::string> published_;
    int changes_ = -1;
    GSource *source_ = nullptr;
    bool looks_ = false;
    // The last, since its thread uses the others.
    ServiceLoop loop_;
};

} // namespace dewmorph
