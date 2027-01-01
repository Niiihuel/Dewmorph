//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Status/WorkspacesView.h"
#include "Status/StatusIcons.h"
#include "Language/Language.h"
#include "Status/HeaderButton.h"
#include <algorithm>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double side = 6;
constexpr double longSide = 20;
// Half of it at each side, for the press.
constexpr double gap = 8;

double widthOf(const Workspace &workspace) {
    return (workspace.isActive ? longSide : side) + gap;
}

} // namespace

std::shared_ptr<WorkspacesView> WorkspacesView::create(std::function<void(const std::string &id)> go) {
    std::shared_ptr<WorkspacesView> view(new WorkspacesView());
    view->go_ = std::move(go);
    return view;
}

void WorkspacesView::setWorkspaces(const std::vector<Workspace> &workspaces) {
    std::vector<Dot> dots;
    for (const Workspace &each : workspaces) {
        const auto known = std::ranges::find(dots_, each.id, [](const Dot &dot) { return dot.workspace.id; });
        if (known != dots_.end()) {
            dots.push_back(*known);
            dots.back().workspace = each;
        } else {
            const auto mark = std::make_shared<View>();
            mark->setBackgroundColor(inkColor());
            mark->layer()->setCornerRadius(side / 2);
            mark->setUserInteractionEnabled(false);
            const auto button = std::make_shared<HeaderButton>();
            button->addSubview(mark);
            // With the press, as the rest of the header.
            button->addAction([this, id = each.id](const auto &) { go_(id); }, ControlEvent::TouchDown);
            addSubview(button);
            dots.push_back({each, button, mark});
        }
        const Dot &dot = dots.back();
        dot.button->setAccessibilityLabel(tr("Workspace ") + std::to_string(each.index));
        dot.button->setSelected(each.isActive);
        dot.mark->setAlpha(each.isActive ? 1 : each.hasWindows ? 0.6 : 0.3);
    }
    for (const Dot &dot : dots_) {
        if (std::ranges::find(dots, dot.button, &Dot::button) == dots.end()) {
            dot.button->removeFromSuperview();
        }
    }
    dots_ = std::move(dots);
    setNeedsLayout();
}

std::shared_ptr<View> WorkspacesView::dot(const std::string &id) const {
    const auto found = std::ranges::find(dots_, id, [](const Dot &dot) { return dot.workspace.id; });
    return found == dots_.end() ? nullptr : found->button;
}

lightmorph::Size WorkspacesView::sizeThatFits(lightmorph::Size size) const {
    double width = 0;
    for (const Dot &dot : dots_) {
        width += widthOf(dot.workspace);
    }
    return {width, size.height};
}

void WorkspacesView::layoutSubviews() {
    View::layoutSubviews();
    const double height = bounds().size.height;
    double x = 0;
    for (Dot &dot : dots_) {
        const double width = widthOf(dot.workspace);
        const auto place = [&] {
            dot.button->setFrame({x, 0, width, height});
            dot.mark->setFrame({gap / 2, (height - side) / 2, width - gap, side});
        };
        if (std::exchange(dot.isNew, false)) {
            View::performWithoutAnimation(place);
        } else {
            place();
        }
        x += width;
    }
}

} // namespace dewmorph
