//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Island/MediaView.h"
#include "Applications/ApplicationIcon.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/NowPlayingView/NowPlayingView.h"
#include "Morphglass/Views/WaveformView/WaveformView.h"
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

// Something round, from the pill to the card.
struct Place {
    double x;
    double y;
    double side;
    double cornerRadius = 0;
};

// Measured on videos of an iPhone, whose pill is 5.6 times as wide as it is tall, and in the card where
// Morphglass has them.
constexpr Place pillArtwork{8, 5.5, 19, 5};
constexpr Place cardArtwork{20, 20, 60, 10};
// From the right edge.
constexpr Place pillWaveform{25, 6.5, 17};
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

// The one of the item, for the card.
class MediaView::Player final : public MediaPlayer {
    public:
    Player(MediaItem item, std::shared_ptr<const MediaActions> actions)
        : item_(std::move(item)), actions_(std::move(actions)) {}

    const MediaItem &item() const {
        return item_;
    }

    void setItem(MediaItem item) {
        item_ = std::move(item);
        didChange();
    }

    void setOutput(double volume, bool muted) {
        volume_ = volume;
        muted_ = muted;
        didChange();
    }

    double duration() const override {
        return item_.duration;
    }

    double currentTime() const override {
        return item_.currentTime();
    }

    void seek(double time) override {
        if (item_.canSeek) {
            move(time);
            actions_->seek(item_.player, time);
        }
        didChange();
    }

    bool isPlaying() const override {
        return item_.playing;
    }

    void play() override {
        setPlaying(true);
    }

    void pause() override {
        setPlaying(false);
    }

    void skip(bool forward) {
        actions_->skip(item_.player, forward);
    }

    double speed() const override {
        return item_.speed;
    }

    void setSpeed(double) override {}

    double volume() const override {
        return volume_;
    }

    void setVolume(double volume) override {
        setOutput(volume, false);
        actions_->setVolume(volume);
    }

    bool isMuted() const override {
        return muted_;
    }

    // The output stops being muted when its volume is set.
    void setMuted(bool) override {}

    private:
    // At once, without waiting for the player to say it.
    void setPlaying(bool playing) {
        move(currentTime());
        item_.playing = playing;
        actions_->setPlaying(item_.player, playing);
        didChange();
    }

    void move(double time) {
        item_.position = time;
        item_.positionTime = MediaItem::Clock::now();
    }

    MediaItem item_;
    std::shared_ptr<const MediaActions> actions_;
    double volume_ = 0;
    bool muted_ = false;
};

std::shared_ptr<MediaView> MediaView::create(MediaItem item, std::shared_ptr<const MediaActions> actions) {
    std::shared_ptr<MediaView> view(new MediaView());
    view->player_ = std::make_shared<Player>(item, std::move(actions));
    view->setAnimatableData({0});

    view->card_ = NowPlayingView::create(view->player_, NowPlayingStyle::Island);
    view->cardHolder_ = RevealView::create(view->card_);
    view->addSubview(view->cardHolder_);

    view->artwork_ = std::make_shared<ImageView>();
    view->artwork_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    view->artwork_->setClipsToBounds(true);
    view->artwork_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    view->artworkHolder_ = RevealView::create(view->artwork_);
    view->waveform_ = WaveformView::create();
    view->waveformHolder_ = RevealView::create(view->waveform_);
    for (const auto &holder : {view->artworkHolder_, view->waveformHolder_}) {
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
    artworkHolder_->setRevealed(mode != Mode::Hidden);
    waveformHolder_->setRevealed(mode == Mode::Pill);
}

void MediaView::morph() {
    if (mode_ != Mode::Hidden) {
        setAnimatableData({mode_ == Mode::Card ? 1.0 : 0.0});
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
    for (const auto &holder : {cardHolder_, artworkHolder_, waveformHolder_}) {
        holder->setFrame(bounds());
    }
    // The card grows and shrinks with the island, from its top edge.
    const double scale = size.width / cardWidth;
    const double height = cardHeight();
    card_->setBounds({0, 0, cardWidth, height});
    card_->setTransform(lightmorph::Transform3D::scale(scale, scale));
    card_->setCenter({size.width / 2, height * scale / 2});

    const double progress = animatableData().front();
    const Place artwork = between(pillArtwork, cardArtwork, progress);
    artwork_->setFrame({artwork.x, artwork.y, artwork.side, artwork.side});
    artwork_->layer()->setCornerRadius(artwork.cornerRadius);
    const Place waveform = between(pillWaveform, cardWaveform, progress);
    const double waveformScale = waveform.side / WaveformView::size.width;
    waveform_->setBounds({0, 0, WaveformView::size.width, WaveformView::size.height});
    waveform_->setTransform(lightmorph::Transform3D::scale(waveformScale, waveformScale));
    waveform_->setCenter({size.width - waveform.x + waveform.side / 2, waveform.y + waveform.side / 2});
}

} // namespace dewmorph
