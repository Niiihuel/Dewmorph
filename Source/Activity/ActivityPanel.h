//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Activity/ActivityDetails.h"
#include "Activity/ActivityViews.h"

namespace dewmorph {

// All that is known of one resource: a large chart of the last two minutes, its numbers, and how it is
// shared out.
class ActivityPanel final : public morphglass::View {
    public:
    static constexpr double height = 214;

    static std::shared_ptr<ActivityPanel> create();

    void show(const CardLook &look, const ResourceUse &use, const ActivityCard::Levels &levels);

    const std::string &title() const;

    // Those of the numbers that are seen.
    std::vector<std::string> facts() const;

    protected:
    void layoutSubviews() override;

    private:
    struct Fact {
        std::shared_ptr<morphglass::Label> title;
        std::shared_ptr<morphglass::Label> value;
    };

    struct Part {
        std::shared_ptr<morphglass::View> bar;
        std::shared_ptr<morphglass::View> dot;
        std::shared_ptr<morphglass::Label> text;
        double share = 0;
    };

    ActivityPanel() = default;

    // As many as there are to show.
    void makeParts(size_t count);

    void makeCores(size_t count);

    void placeBars();

    std::optional<Resource> resource_;
    ResourceUse use_;
    std::shared_ptr<morphglass::ImageView> symbol_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> about_;
    std::shared_ptr<morphglass::Label> note_;
    std::shared_ptr<morphglass::Chart> chart_;
    std::shared_ptr<morphglass::View> track_;
    std::vector<Fact> facts_;
    std::vector<Part> parts_;
    std::vector<std::shared_ptr<morphglass::View>> cores_;
};

} // namespace dewmorph
