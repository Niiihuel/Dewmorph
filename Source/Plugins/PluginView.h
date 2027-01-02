//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Views/View/View.h"
#include "Plugins/PluginTypes.h"
#include <vector>

namespace morphglass {
class ImageView;
class Label;
} // namespace morphglass

namespace dewmorph {

// Resolves a plugin semantic tone or RGB override to a Morphglass Color.
morphglass::Color pluginToneColor(PluginTone tone);
morphglass::Color pluginColor(const PluginColor &color);

// Renders a plugin's declarative segments natively inside the Dewmorph StatusBar.
class PluginView final : public morphglass::View {
    public:
    static constexpr double viewHeight = 20;
    static constexpr double segmentGap = 5;

    static std::shared_ptr<PluginView> create();

    void setSegments(const std::vector<PluginSegment> &segments);

    const std::vector<PluginSegment> &segments() const {
        return segments_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    private:
    struct Slot {
        SegmentKind kind = SegmentKind::Text;
        std::shared_ptr<morphglass::View> container;
        std::shared_ptr<morphglass::Label> first;
        std::shared_ptr<morphglass::Label> second;
        std::shared_ptr<morphglass::ImageView> symbol;
        std::shared_ptr<morphglass::View> fill;
        double progress = 0;
        double minWidth = 0;
        double symbolSize = 0;
        std::string symbolName{};
    };

    PluginView() = default;

    void rebuild();

    void apply(size_t index, const PluginSegment &segment);

    double widthOf(const Slot &slot) const;

    std::vector<PluginSegment> segments_;
    std::vector<Slot> slots_;
};

} // namespace dewmorph
