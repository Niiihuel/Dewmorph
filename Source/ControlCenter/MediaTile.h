//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Media/ItemPlayer.h"
#include "Morphglass/Views/View/View.h"

namespace morphglass {
class NowPlayingView;
}

namespace dewmorph {

// What plays, or played last, as a tile without its glass.
class MediaTile final : public morphglass::View {
    public:
    static constexpr double side = 140;

    static std::shared_ptr<MediaTile> create(std::shared_ptr<const MediaActions> actions);

    void setItem(const std::optional<MediaItem> &item);

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override {
        return {available.width, side};
    }

    protected:
    void layoutSubviews() override;

    private:
    MediaTile() = default;

    std::shared_ptr<const MediaActions> actions_;
    std::shared_ptr<ItemPlayer> player_;
    std::shared_ptr<morphglass::NowPlayingView> nowPlaying_;
    // In the place of the picture while there is none.
    std::shared_ptr<morphglass::View> noPicture_;
};

} // namespace dewmorph
