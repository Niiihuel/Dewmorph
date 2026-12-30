//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityDetails.h"
#include "Morphglass/Views/View/View.h"

namespace morphglass {
class Chart;
class Label;
} // namespace morphglass

namespace dewmorph {

// All that is known of a resource, over the programs that use it: a chart of the last two minutes, which tells
// what there was under the pointer, another of its parts, and its numbers.
class ActivityPanel final : public morphglass::View {
    public:
    // The times that are kept, of two seconds each.
    static constexpr size_t length = 60;

    static std::shared_ptr<ActivityPanel> create();

    // Of what there is for it and the programs.
    static double heightWithin(double height);

    void show(const char *title, ResourceUse use, Levels levels, bool isOfBytes);

    const std::string &title() const {
        return name_;
    }

    const std::shared_ptr<morphglass::Chart> &chart() const {
        return chart_;
    }

    // Of what is told over the chart.
    const std::string &value() const;

    protected:
    void layoutSubviews() override;

    private:
    struct Fact {
        std::shared_ptr<morphglass::Label> title;
        std::shared_ptr<morphglass::Label> value;
        // What color a part has in the ring.
        std::shared_ptr<morphglass::View> dot{};
    };

    ActivityPanel() = default;

    // The time under the pointer, from 0 at the start of the chart.
    void point(std::optional<size_t> time);

    void showLevels();

    void showParts(bool isOther);

    std::string name_;
    ResourceUse use_;
    Levels levels_;
    bool isOfBytes_ = false;
    std::optional<size_t> pointed_;
    std::shared_ptr<morphglass::Label> value_;
    std::shared_ptr<morphglass::Label> about_;
    std::shared_ptr<morphglass::Chart> chart_;
    std::shared_ptr<morphglass::Label> partsTitle_;
    std::shared_ptr<morphglass::Chart> parts_;
    std::shared_ptr<morphglass::Label> whole_;
    std::vector<Fact> legend_;
    std::vector<Fact> facts_;
};

} // namespace dewmorph
