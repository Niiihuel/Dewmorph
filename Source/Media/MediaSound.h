//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Media/MediaService.h"

namespace dewmorph {

// The node of what a player plays among all that sounds, or nothing. A call, the sound of a notice or another
// program is never it. shortcut: a browser that does not name its sounds, as Chrome, may give those of a call
// that it has at the same time as a video; look at which of them began with the video if that is ever a
// problem.
std::optional<uint32_t> soundOf(const MediaItem &item, const std::vector<AudioPlayback> &playbacks);

} // namespace dewmorph
