//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "ControlCenter/MediaTile.h"
#include "Applications/ApplicationIcon.h"
#include "Language/Language.h"
#include "Morphglass/Views/NowPlayingView/NowPlayingView.h"

namespace dewmorph {

using namespace morphglass;

namespace {

// Where the kit has the picture, as measured on macOS 27.
const lightmorph::Rect pictureFrame{14, 14, 40, 40};
constexpr double pictureRadius = 7;

} // namespace

std::shared_ptr<MediaTile> MediaTile::create(std::shared_ptr<const MediaActions> actions) {
    std::shared_ptr<MediaTile> tile(new MediaTile());
    tile->actions_ = std::move(actions);
    tile->nowPlaying_ = NowPlayingView::create(nullptr, NowPlayingStyle::Tile);
    tile->nowPlaying_->setOverrideUserInterfaceStyle(UserInterfaceStyle::Unspecified);
    tile->addSubview(tile->nowPlaying_);
    tile->noPicture_ = std::make_shared<View>();
    tile->noPicture_->setUserInteractionEnabled(false);
    tile->noPicture_->setBackgroundColor(Color::label().withAlphaComponent(0.08F));
    tile->noPicture_->layer()->setCornerRadius(pictureRadius);
    tile->noPicture_->setFrame(pictureFrame);
    tile->addSubview(tile->noPicture_);
    tile->setItem({});
    return tile;
}

void MediaTile::layoutSubviews() {
    View::layoutSubviews();
    nowPlaying_->setFrame({0, 0, bounds().size.width, bounds().size.height});
}

void MediaTile::setItem(const std::optional<MediaItem> &item) {
    noPicture_->setHidden(item.has_value());
    if (!item) {
        player_.reset();
        nowPlaying_->setPlayer(nullptr);
        nowPlaying_->setTrackHandler({});
        nowPlaying_->setNowPlaying(nullptr, tr("Not Playing"), "");
        return;
    }
    if (player_ && player_->item().player == item->player) {
        player_->setItem(*item);
    } else {
        player_ = std::make_shared<ItemPlayer>(*item, actions_);
        nowPlaying_->setPlayer(player_);
    }
    nowPlaying_->setNowPlaying(
        item->artwork ? item->artwork->image : applicationIcon(item->iconNames), item->title, item->artist
    );
    nowPlaying_->setTrackHandler(
        item->canGoNext || item->canGoPrevious ? [player = player_](bool forward) { player->skip(forward); }
                                               : std::function<void(bool)>()
    );
}

} // namespace dewmorph
