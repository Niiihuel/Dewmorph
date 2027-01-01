//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Updates/NotesView.h"
#include "Language/Language.h"
#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/PlayerView/PlayerView.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using Kind = NoteBlock::Kind;

constexpr double side = 20;
constexpr double edge = 14;
constexpr double textSize = 13;
constexpr double headingSize = 15;
constexpr double bulletWidth = 16;
constexpr double mediaRadius = 14;
constexpr double mostMediaHeight = 360;
// Of what has not come yet, and of a video until it is known.
constexpr lightmorph::Size usualMedia{640, 360};

double gapBefore(Kind kind) {
    return kind == Kind::Heading ? 18 : kind == Kind::Media ? 12 : kind == Kind::Text ? 8 : 5;
}

} // namespace

void NotesView::setNotes(const UpdateNotes &notes) {
    if (notes.releases != releases_) {
        releases_ = notes.releases;
        for (const Part &old : parts_) {
            old.view->removeFromSuperview();
        }
        parts_.clear();
        const auto add = [&](const NoteBlock &block) {
            std::shared_ptr<View> view;
            if (block.kind == Kind::Media) {
                view = std::make_shared<ActivityIndicatorView>();
                std::static_pointer_cast<ActivityIndicatorView>(view)->startAnimating();
            } else {
                const auto label = std::make_shared<Label>();
                const bool isHeading = block.kind == Kind::Heading;
                label->setFont(
                    isHeading ? Font::systemFont(headingSize, FontWeight::Semibold)
                              : Font::systemFont(textSize)
                );
                label->setTextColor(Color::label());
                label->setNumberOfLines(0);
                label->setText(block.text);
                if (block.kind == Kind::Item) {
                    const auto bullet = std::make_shared<Label>();
                    bullet->setFont(label->font());
                    bullet->setTextColor(Color::secondaryLabel());
                    bullet->setText("•");
                    bullet->setAccessibilityElementsHidden(true);
                    const auto size = bullet->sizeThatFits({bulletWidth, 100});
                    bullet->setFrame({-bulletWidth, 0, bulletWidth, size.height});
                    label->addSubview(bullet);
                }
                view = label;
            }
            addSubview(view);
            parts_.push_back({.block = block, .view = std::move(view), .natural = usualMedia});
        };
        for (const ReleaseNotes &release : releases_) {
            // With one alone, the page already says which.
            if (releases_.size() > 1) {
                add({Kind::Heading, tr("Version ") + release.version});
            }
            std::ranges::for_each(release.blocks, add);
        }
        ++revision_;
    }
    for (Part &part : parts_) {
        const auto media = notes.media.find(part.block.text);
        if (part.block.kind != Kind::Media || part.isLoaded || media == notes.media.end()) {
            continue;
        }
        part.isLoaded = true;
        ++revision_;
        part.view->removeFromSuperview();
        if (const auto &picture = media->second.picture) {
            const auto view = std::make_shared<ImageView>(picture);
            view->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
            part.natural = picture->pixelSize();
            part.view = view;
        } else if (!media->second.video.empty()) {
            const auto player = PlayerView::create(MediaPlayer::open(media->second.video));
            // It would only fill this window.
            player->setAllowsFullScreen(false);
            part.view = player;
        } else {
            part.view = std::make_shared<View>();
            part.natural = {};
        }
        part.view->setClipsToBounds(true);
        part.view->layer()->setCornerRadius(mediaRadius);
        part.view->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        addSubview(part.view);
    }
    setNeedsLayout();
}

double NotesView::stack(double width, bool moves) const {
    const double room = std::max(1.0, width - 2 * side);
    double top = edge;
    for (const Part &part : parts_) {
        const Kind kind = part.block.kind;
        lightmorph::Rect frame{side, top + (&part == &parts_.front() ? 0 : gapBefore(kind)), room, 0};
        if (kind == Kind::Media) {
            if (part.natural.width <= 0 || part.natural.height <= 0) {
                continue;
            }
            const double scale =
                std::min({room / part.natural.width, mostMediaHeight / part.natural.height, 1.0});
            frame.size = {std::round(part.natural.width * scale), std::round(part.natural.height * scale)};
            frame.origin.x = side + (room - frame.size.width) / 2;
        } else {
            const double indent = kind == Kind::Item ? bulletWidth : 0;
            frame.origin.x += indent;
            frame.size.width -= indent;
            frame.size.height = std::ceil(part.view->sizeThatFits({frame.size.width, 100000}).height);
        }
        if (moves) {
            part.view->setFrame(frame);
        }
        top = frame.origin.y + frame.size.height;
    }
    return top + edge;
}

lightmorph::Size NotesView::sizeThatFits(lightmorph::Size available) const {
    return {available.width, stack(available.width, false)};
}

void NotesView::layoutSubviews() {
    View::layoutSubviews();
    stack(bounds().size.width, true);
}

} // namespace dewmorph
