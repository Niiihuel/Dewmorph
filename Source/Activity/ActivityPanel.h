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

// The strip under the table, as in a Mac: a chart of the last two minutes of a resource, between its numbers.
class ActivityPanel final : public morphglass::View {
    public:
    static constexpr double height = 116;
    // The times that are kept, of two seconds each.
    static constexpr size_t length = 60;

    static std::shared_ptr<ActivityPanel> create();

    void show(const char *title, const ResourceUse &use, const Levels &levels, bool isOfBytes);

    const std::string &title() const;

    protected:
    void layoutSubviews() override;

    private:
    struct Fact {
        std::shared_ptr<morphglass::Label> title;
        std::shared_ptr<morphglass::Label> value;
    };

    ActivityPanel() = default;

    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> value_;
    std::shared_ptr<morphglass::Label> about_;
    std::shared_ptr<morphglass::Chart> chart_;
    std::vector<Fact> facts_;
};

} // namespace dewmorph
