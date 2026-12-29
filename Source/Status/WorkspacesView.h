//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Windows/CompositorService.h"

namespace dewmorph {

class HeaderButton;

// A dot for each workspace: long for the one in use, and dim for those without windows. A press goes to it.
class WorkspacesView final : public morphglass::View {
    public:
    static std::shared_ptr<WorkspacesView> create(std::function<void(const std::string &id)> go);

    // What changes goes to its place with the next layout.
    void setWorkspaces(const std::vector<Workspace> &workspaces);

    // Of a workspace, or null.
    std::shared_ptr<morphglass::View> dot(const std::string &id) const;

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    private:
    struct Dot {
        Workspace workspace;
        std::shared_ptr<HeaderButton> button;
        std::shared_ptr<morphglass::View> mark;
        // One that comes does not come from anywhere.
        bool isNew = true;
    };

    WorkspacesView() = default;

    std::function<void(const std::string &id)> go_;
    std::vector<Dot> dots_;
};

} // namespace dewmorph
