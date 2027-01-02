//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Dock/Dock.h"
#include "Services/SystemBus.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace dewmorph {

// What niri leaves between the windows and what is at each edge of the screen.
struct WindowSpace {
    // That of niri when its configuration has none.
    double gaps = 16;
    double top = 0;
    double bottom = 0;
    double left = 0;
    double right = 0;
    // Of the windows.
    double cornerRadius = 0;

    bool operator==(const WindowSpace &) const = default;
};

// What the settings change of it, and nothing of what they never did.
struct WindowShape {
    std::optional<double> gaps{};
    std::optional<double> cornerRadius{};

    bool operator==(const WindowShape &) const = default;
};

// From the text of a configuration of niri. Of what is there twice, the last.
WindowSpace readWindowSpace(const std::string &configuration);

// That of the user, or nothing where the space cannot be changed from here.
// shortcut: only niri's; read Hyprland's gaps_out when it is used again.
std::optional<WindowSpace> userWindowSpace();

WindowShape readWindowShape(const std::string &configuration);

std::string writtenWindowShape(const WindowShape &shape);

// What was wrong, or empty. What `change` has not stays as it was.
std::string setUserWindowShape(const WindowShape &change);

// Tells of it at first and after each change, whoever writes the configuration.
class WindowSpaceWatch final : public SystemService {
    public:
    using Handler = std::function<void(const std::optional<WindowSpace> &)>;

    // Called on the main thread.
    explicit WindowSpaceWatch(Handler changed) : handler_(std::make_shared<Handler>(std::move(changed))) {}

    protected:
    void open(GDBusConnection *bus) override;

    void close() override;

    private:
    const std::shared_ptr<Handler> handler_;
    std::vector<GFileMonitor *> monitors_;
};

// What the header and the Dock reserve besides their own size for the windows to stay this far from them.
int extraUnderHeader(const std::optional<WindowSpace> &space, int wanted);

int extraBesideDock(const std::optional<WindowSpace> &space, morphglass::DockEdge edge, int wanted);

} // namespace dewmorph
