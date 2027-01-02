//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <functional>

namespace morphglass {
class ImageView;
class Slider;
} // namespace morphglass

namespace dewmorph {

// A white slider between what is least and what is most, as a Mac has them in its Control Center and in what
// opens from it.
class SliderRow final : public morphglass::View {
    public:
    static std::shared_ptr<SliderRow> brightness(std::function<void(double)> changed);

    static std::shared_ptr<SliderRow> volume(std::function<void(double)> changed);

    // That of one application.
    static std::shared_ptr<SliderRow> volume(const char *name, std::function<void(double)> changed);

    static std::shared_ptr<SliderRow> microphone(std::function<void(double)> changed);

    // From clear to tinted.
    static std::shared_ptr<SliderRow> glass(std::function<void(double)> changed);

    // Without symbols.
    static std::shared_ptr<SliderRow> plain(const char *name, std::function<void(double)> changed);

    // As in the settings of a Mac: in the accent and with the thumb of the kit, and with marks under it at
    // these parts of it. The thumb may only stop at them.
    void setForForm(const std::vector<double> &marks, bool stopsAtMarks = false);

    // Of a symbol, which goes out of the room of the slider in a row.
    bool hasSymbols() const {
        return low_.symbol != nullptr;
    }

    // The one that is dragged stays under the pointer.
    void setValue(double value);

    // As wide as it may be, or as at the end of a row of the settings. A narrow one has only the first
    // symbol, as on a Mac.
    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    // From its side: the middle of the symbol, and where the track is.
    struct End {
        const char *symbol;
        double middle;
        double track;
    };

    static std::shared_ptr<SliderRow>
    create(const char *name, const End &low, const End &high, std::function<void(double)> changed);

    End low_{};
    End high_{};
    std::shared_ptr<morphglass::ImageView> lowSymbol_;
    std::shared_ptr<morphglass::ImageView> highSymbol_;
    std::shared_ptr<morphglass::Slider> slider_;
};

} // namespace dewmorph
