//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Island/MediaView.h"
#include "Applications/ApplicationIcon.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NowPlayingView/NowPlayingView.h"
#include "Morphglass/Views/WaveformView/WaveformView.h"
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double titleSize = 13;
constexpr double artistSize = 11;
constexpr double lineGap = 2;
// Between the names and what they have at their sides.
constexpr double namesGap = 12;

// Something round, from the pill to the card.
struct Place {
    double x;
    double y;
    double side;
    double cornerRadius = 0;
};

// Measured on videos of an iPhone, whose pill is 5.6 times as wide as it is tall, and in the card where
// Morphglass has them. The name of a song is as the island of Noctalia had it.
constexpr Place pillArtwork{8, 5.5, 19, 5};
constexpr Place songArtwork{10, 10, 44, 10};
constexpr Place cardArtwork{20, 20, 60, 10};
// From the right edge.
constexpr Place pillWaveform{25, 6.5, 17};
constexpr Place songWaveform{38, 23, 18};
constexpr Place cardWaveform{44, 33.5, 20};

Place between(const Place &from, const Place &to, double progress) {
    return {
        std::lerp(from.x, to.x, progress),
        std::lerp(from.y, to.y, progress),
        std::lerp(from.side, to.side, progress),
        std::lerp(from.cornerRadius, to.cornerRadius, progress)
    };
}

} // namespace

std::shared_ptr<MediaView> MediaView::create(MediaItem item, std::shared_ptr<const MediaActions> actions) {
    std::shared_ptr<MediaView> view(new MediaView());
    const auto levels = actions->levels;
    view->player_ = std::make_shared<ItemPlayer>(item, std::move(actions));
    view->setAnimatableData({0, 0});

    view->card_ = NowPlayingView::create(view->player_, NowPlayingStyle::Island);
    view->cardHolder_ = RevealView::create(view->card_);
    view->addSubview(view->cardHolder_);

    view->names_ = std::make_shared<View>();
    view->names_->setBounds({0, 0, songSize.width, songSize.height});
    const auto addName = [&](double size, FontWeight weight, float strength) {
        const auto name = std::make_shared<Label>();
        name->setFont(Font::systemFont(size, weight));
        name->setTextColor(Color::white().withAlphaComponent(strength));
        view->names_->addSubview(name);
        return name;
    };
    view->title_ = addName(titleSize, FontWeight::Bold, 1);
    view->artist_ = addName(artistSize, FontWeight::Regular, 0.65F);
    view->namesHolder_ = RevealView::create(view->names_);
    view->artwork_ = std::make_shared<ImageView>();
    view->artwork_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    view->artwork_->setClipsToBounds(true);
    view->artwork_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    view->artworkHolder_ = RevealView::create(view->artwork_);
    view->waveform_ = WaveformView::create();
    if (levels) {
        view->waveform_->setLevelSource(levels);
        view->card_->setWaveformLevelSource(levels);
    }
    view->waveformHolder_ = RevealView::create(view->waveform_);
    for (const auto &holder : {view->namesHolder_, view->artworkHolder_, view->waveformHolder_}) {
        holder->setUserInteractionEnabled(false);
        view->addSubview(holder);
    }
    view->setItem(std::move(item));
    return view;
}

const MediaItem &MediaView::item() const {
    return player_->item();
}

void MediaView::setItem(MediaItem item) {
    if (!artwork_->image() || item.artwork != player_->item().artwork ||
        item.iconNames != player_->item().iconNames) {
        showArtwork(item);
    }
    waveform_->setPlaying(item.playing);
    card_->setNowPlaying(nullptr, item.title, item.artist);
    title_->setText(item.title);
    artist_->setText(item.artist);
    setNeedsLayout();
    card_->setTrackHandler(
        item.canGoNext || item.canGoPrevious ? [player = player_](bool forward) { player->skip(forward); }
                                             : std::function<void(bool)>()
    );
    player_->setItem(std::move(item));
}

// The picture of the song, or who plays it.
void MediaView::showArtwork(const MediaItem &item) {
    auto image = item.artwork ? item.artwork->image : applicationIcon(item.iconNames);
    const bool isNote = !image;
    if (isNote) {
        image = Image::systemNamed("music.note");
    }
    const auto color = item.artwork ? std::optional(item.artwork->color) : std::nullopt;
    // One goes into the other.
    View::animate(mode_ == Mode::Hidden ? 0 : 0.3, [&] {
        artwork_->setImage(image);
        artwork_->setBackgroundColor(isNote ? Color::withWhite(0.22) : Color::clear());
    });
    artwork_->setTintColor(Color::white().withAlphaComponent(0.65));
    waveform_->setColor(color.value_or(Color::white()));
    card_->setWaveformColor(color);
}

void MediaView::setVolume(double volume, bool muted) {
    player_->setOutput(volume, muted);
}

void MediaView::setMode(Mode mode) {
    const Mode previous = std::exchange(mode_, mode);
    if (previous == mode) {
        return;
    }
    if (previous == Mode::Hidden) {
        // It appears where it goes.
        View::performWithoutAnimation([&] { morph(); });
    }
    if (mode == Mode::Card) {
        card_->setShowsVolume(false, false);
    }
    cardHolder_->setRevealed(mode == Mode::Card);
    cardHolder_->setUserInteractionEnabled(mode == Mode::Card);
    namesHolder_->setRevealed(mode == Mode::Song);
    artworkHolder_->setRevealed(mode != Mode::Hidden);
    waveformHolder_->setRevealed(mode == Mode::Pill || mode == Mode::Song);
}

void MediaView::morph() {
    if (mode_ != Mode::Hidden) {
        setAnimatableData({mode_ == Mode::Song ? 1.0 : 0.0, mode_ == Mode::Card ? 1.0 : 0.0});
    }
}

void MediaView::showVolume() {
    // Its row is there at once, and the island uncovers it.
    card_->setShowsVolume(true, false);
}

double MediaView::cardHeight() const {
    return card_->sizeThatFits({cardWidth, 0}).height;
}

void MediaView::animatableDataDidChange() {
    setNeedsLayout();
}

void MediaView::layoutSubviews() {
    View::layoutSubviews();
    const lightmorph::Size size = bounds().size;
    for (const auto &holder : {cardHolder_, namesHolder_, artworkHolder_, waveformHolder_}) {
        holder->setFrame(bounds());
    }
    // The card grows and shrinks with the island, from its top edge.
    const double scale = size.width / cardWidth;
    const double height = cardHeight();
    card_->setBounds({0, 0, cardWidth, height});
    card_->setTransform(lightmorph::Transform3D::scale(scale, scale));
    card_->setCenter({size.width / 2, height * scale / 2});

    // So do the names, which are never over what they have at their sides.
    const double namesScale = size.width / songSize.width;
    names_->setTransform(lightmorph::Transform3D::scale(namesScale, namesScale));
    names_->setCenter({size.width / 2, songSize.height * namesScale / 2});
    const double left = songArtwork.x + songArtwork.side + namesGap;
    const double room = songSize.width - left - songWaveform.x - namesGap;
    const double titleHeight = title_->sizeThatFits({room, 0}).height;
    const double artistHeight = artist_->text().empty() ? 0 : artist_->sizeThatFits({room, 0}).height;
    const double gap = artistHeight > 0 ? lineGap : 0;
    const double top = (songSize.height - titleHeight - gap - artistHeight) / 2;
    title_->setFrame({left, top, room, titleHeight});
    artist_->setFrame({left, top + titleHeight + gap, room, artistHeight});

    const double song = animatableData()[0];
    const double progress = animatableData()[1];
    const Place artwork = between(between(pillArtwork, songArtwork, song), cardArtwork, progress);
    artwork_->setFrame({artwork.x, artwork.y, artwork.side, artwork.side});
    artwork_->layer()->setCornerRadius(artwork.cornerRadius);
    const Place waveform = between(between(pillWaveform, songWaveform, song), cardWaveform, progress);
    const double waveformScale = waveform.side / WaveformView::size.width;
    waveform_->setBounds({0, 0, WaveformView::size.width, WaveformView::size.height});
    waveform_->setTransform(lightmorph::Transform3D::scale(waveformScale, waveformScale));
    waveform_->setCenter({size.width - waveform.x + waveform.side / 2, waveform.y + waveform.side / 2});
}

} // namespace dewmorph
