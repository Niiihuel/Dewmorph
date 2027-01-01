//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityDetails.h"
#include "Morphglass/Views/View/View.h"
#include <array>

namespace morphglass {
class Label;
class ShapeView;
} // namespace morphglass

namespace dewmorph {

// What is known of a resource, under the programs that use it, as in the Activity Monitor of a Mac: a box
// with two lists and a chart of the last two minutes.
class ActivityPanel final : public morphglass::View {
    public:
    // The times that are kept, of two seconds each.
    static constexpr size_t length = 60;

    static constexpr double height = 116.5;

    static std::shared_ptr<ActivityPanel> create();

    void show(ResourceUse use, Levels levels);

    const ResourceUse &use() const {
        return use_;
    }

    protected:
    void layoutSubviews() override;

    private:
    struct Line {
        std::shared_ptr<morphglass::Label> title;
        std::shared_ptr<morphglass::Label> value;
        // Under it, between it and the next one.
        std::shared_ptr<morphglass::View> line;
    };

    static constexpr size_t most = 4;

    ActivityPanel() = default;

    static void showLines(const std::array<Line, most> &lines, const std::vector<ResourceUse::Fact> &facts);

    ResourceUse use_;
    Levels levels_;
    std::shared_ptr<morphglass::View> edge_;
    std::shared_ptr<morphglass::ShapeView> box_;
    std::array<std::shared_ptr<morphglass::View>, 2> walls_;
    std::array<Line, most> facts_;
    std::array<Line, most> others_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::View> titleLine_;
    // One for each level.
    std::array<std::shared_ptr<morphglass::ShapeView>, 2> areas_;
    // That of the battery.
    std::shared_ptr<morphglass::Label> pastTitle_;
    std::shared_ptr<morphglass::View> pastLine_;
    std::shared_ptr<morphglass::ShapeView> past_;
};

} // namespace dewmorph
