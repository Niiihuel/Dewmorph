//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Bar/BarController.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/WaveformView/WaveformView.h"
#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/ScrollInput.h"
#include "Tests/Support/TestMediaPlayer.h"
#include <iostream>

namespace {
using namespace dewmorph;
using morphglass::testing::near;
using morphglass::testing::require;
using Stage = IslandView::Stage;

struct Desktop {
    morphglass::testing::ComponentScene scene;
    std::vector<uint32_t> changedNodes;
    double changedVolume = -1;
    std::string asked;
    lightmorph::Rect input;
    std::shared_ptr<BarController> bar;
    AudioState audio{AudioStream{{40}, "Speakers", {}, 0.5, false}, {}};

    explicit Desktop(double width = 1512) : scene({width, BarController::panelHeight}) {
        bar = std::make_shared<BarController>(
            [this](const auto &nodes, double volume) {
                changedNodes = nodes;
                changedVolume = volume;
            },
            MediaActions{
                .setPlaying = [this](
                                  const auto &player, bool playing
                              ) { asked = player + (playing ? " play" : " pause"); },
                .skip = [this](
                            const auto &player, bool forward
                        ) { asked = player + (forward ? " next" : " previous"); },
                .seek = [this](
                            const auto &player, double time
                        ) { asked = player + " " + std::to_string(std::lround(time)); },
                .setVolume = {}
            },
            [this](lightmorph::Rect island) { input = island; }
        );
        scene.window->setRootViewController(bar);
        scene.advance();
    }

    IslandView &island() const {
        return *bar->island();
    }

    void show(double seconds = 0.8) {
        island().setAudio(audio);
        scene.advance(seconds);
    }

    void hover(lightmorph::Point point, bool exited = false) {
        scene.scene->dispatchHover({point, exited, 0, scene.time});
        scene.advance(0.8);
    }

    // For a bar, which looks at it between the two.
    void press(lightmorph::Point point) {
        morphglass::PointerEvent press;
        press.identifier = 1;
        press.kind = morphglass::PointerKind::Mouse;
        press.location = point;
        for (const auto phase : {morphglass::PointerPhase::Began, morphglass::PointerPhase::Ended}) {
            press.phase = phase;
            press.buttons = phase == morphglass::PointerPhase::Began ? 1 : 0;
            press.timestamp = scene.time;
            morphglass::testing::sendTouch(scene.scene, press);
            scene.advance();
        }
    }

    // A step of a mouse's.
    void wheel(lightmorph::Point point, lightmorph::Point distance) {
        for (const auto phase : {morphglass::InputPhase::Began, morphglass::InputPhase::Ended}) {
            const bool moves = phase == morphglass::InputPhase::Began;
            scene.scene->dispatchScroll(
                morphglass::testing::wheelScroll(
                    point, moves ? distance : lightmorph::Point{}, scene.time, phase
                )
            );
            scene.advance();
        }
        scene.advance(0.8);
    }

    void requireIsland(Stage stage, double width, double height, const std::string &when) const {
        const auto frame = island().frame();
        require(
            island().stage() == stage && near(frame.size.width, width, 0.5) &&
                near(frame.size.height, height, 0.5),
            "The island is not as it should be " + when + ": " + std::to_string(frame.size.width) + " x " +
                std::to_string(frame.size.height)
        );
        require(
            near(frame.origin.x * 2 + frame.size.width, bar->view()->bounds().size.width, 0.5) &&
                near(frame.origin.y, 4, 0.5),
            "The island is out of its place " + when
        );
        require(
            near(input.size.width, width) && near(input.size.height, height), "The pointer is missed " + when
        );
    }
};

void rest() {
    for (const double width : {800.0, 1265.0, 1512.0, 2560.0, 3840.0}) {
        const Desktop desktop(width);
        desktop.requireIsland(Stage::Rest, 124, 30, "at rest");
    }
}

// It opens when the volume changes, not when it is learned, and closes on its own.
void volume() {
    Desktop desktop;
    desktop.show();
    desktop.requireIsland(Stage::Rest, 124, 30, "before a change");
    desktop.audio.output->volume = 0.55;
    desktop.show();
    desktop.requireIsland(Stage::Volume, 228, 44, "after a change");
    require(near(desktop.island().output()->slider()->value(), 0.55), "It does not show the volume");
    require(near(desktop.island().output()->alpha(), 1), "The volume does not appear");
    // Another change keeps it open.
    desktop.scene.advance(0.5);
    desktop.audio.output->muted = true;
    desktop.show(1);
    desktop.requireIsland(Stage::Volume, 228, 44, "after it is muted");
    require(desktop.island().output()->slider()->value() == 0, "It does not show that it is muted");
    desktop.scene.advance(2);
    desktop.requireIsland(Stage::Rest, 124, 30, "after a while");
    require(near(desktop.island().output()->alpha(), 0), "The volume does not go away");

    // Another output, and none.
    desktop.audio.output = AudioStream{{50}, "Headphones", {}, 0.2, false};
    desktop.show();
    desktop.requireIsland(Stage::Rest, 124, 30, "after the output changes");
    desktop.audio.output->volume = 0.3;
    desktop.show();
    desktop.audio.output.reset();
    desktop.show(1);
    desktop.requireIsland(Stage::Rest, 124, 30, "without an output");
}

// Under the pointer it stays, and shows a row for each application.
void applications() {
    Desktop desktop;
    desktop.audio.applications = {{{61, 62}, "Browser", {}, 0.4, false}, {{70}, "Music", {}, 1.2, false}};
    desktop.show();
    desktop.audio.output->volume = 0.6;
    desktop.show();
    desktop.requireIsland(Stage::Volume, 228, 44, "with applications");
    desktop.hover({756, 30});
    desktop.requireIsland(Stage::Applications, 228, 112, "under the pointer");
    desktop.scene.advance(3);
    desktop.requireIsland(Stage::Applications, 228, 112, "while the pointer stays");

    const auto browser = desktop.island().applications().front();
    require(
        near(desktop.island().applications().back()->slider()->value(), 1),
        "A volume over the top is not full"
    );
    // The middle of the browser's bar.
    const auto middle = desktop.scene.centerOf(browser->slider());
    desktop.press(middle);
    require(
        desktop.changedNodes == std::vector<uint32_t>{61, 62} && near(desktop.changedVolume, 0.5, 0.01),
        "The browser's volume does not follow the pointer: " + std::to_string(desktop.changedVolume)
    );

    desktop.audio.applications.erase(desktop.audio.applications.begin());
    desktop.show();
    desktop.requireIsland(Stage::Applications, 228, 78, "after an application goes away");
    require(
        near(desktop.scene.centerOf(desktop.island().applications().front()).y, 60), "Its row stays behind"
    );
    desktop.audio.applications = std::vector<AudioStream>(9);
    for (uint32_t index = 0; index < 9; ++index) {
        desktop.audio.applications[index].nodes = {100 + index};
    }
    desktop.show();
    desktop.requireIsland(Stage::Applications, 228, 214, "with many applications");
    desktop.hover({}, true);
    desktop.scene.advance(2);
    desktop.requireIsland(Stage::Rest, 124, 30, "once the pointer leaves");
    desktop.scene.tap({756, 19});
    desktop.scene.advance(0.8);
    require(desktop.island().stage() == Stage::Applications, "It does not open when it is pressed");
    desktop.scene.advance(2);
    desktop.requireIsland(Stage::Rest, 124, 30, "after it was pressed");
}

// While it opens and closes, what it shows keeps its place in it.
void movement() {
    Desktop desktop;
    desktop.show();
    desktop.audio.output->volume = 0.6;
    desktop.show(0);
    for (int step = 0; step < 180; ++step) {
        desktop.scene.advance();
        const auto frame = desktop.island().frame();
        const auto bar = desktop.scene.centerOf(desktop.island().output()->slider());
        const double scale = frame.size.width / 228;
        require(
            near(bar.x - frame.origin.x, 95 * scale, 0.1) && near(bar.y - frame.origin.y, 22 * scale, 0.1),
            "The volume is out of its place in step " + std::to_string(step)
        );
    }
    desktop.requireIsland(Stage::Rest, 124, 30, "after it opened and closed");
}

MediaItem song(std::string player, bool playing = true) {
    MediaItem item;
    item.title = "Song of " + player;
    item.artist = "Artist";
    item.player = std::move(player);
    item.playing = playing;
    item.recent = playing;
    item.duration = 200;
    item.position = 50;
    item.canSeek = item.canGoNext = true;
    return item;
}

// The song that plays is in the pill, and the card opens when that is pressed.
void media() {
    Desktop desktop;
    desktop.show();
    IslandView &island = desktop.island();
    const auto play = [&](std::vector<MediaItem> items) {
        island.setMedia(items);
        desktop.scene.advance(0.8);
    };
    play({song("music", false)});
    desktop.requireIsland(Stage::Rest, 124, 30, "with a song that was paused long ago");
    play({song("music")});
    desktop.requireIsland(Stage::Media, 168, 30, "while something plays");
    // Only what is seen is there, that of the pill or that of the card.
    const auto waveforms = [&] { return morphglass::testing::all<morphglass::WaveformView>(island.media()); };
    require(waveforms().size() == 1, "The card is there while it is closed");
    const auto waveform = waveforms().front();
    require(waveform->isPlaying(), "The waveform is still");
    require(
        near(desktop.scene.centerOf(waveform).x, 756 + 84 - 16.5, 0.1), "The waveform is out of the pill"
    );

    // The volume shows over it, and goes.
    desktop.audio.output->volume = 0.7;
    desktop.show();
    desktop.requireIsland(Stage::Volume, 228, 44, "when the volume changes over a song");
    desktop.scene.advance(1.5);
    desktop.requireIsland(Stage::Media, 168, 30, "after the volume over a song");

    desktop.hover({756, 19});
    desktop.requireIsland(Stage::Media, 168, 30, "with the pointer over a song");
    desktop.scene.tap({756, 19});
    desktop.scene.advance(0.8);
    desktop.requireIsland(Stage::Card, 326, 183, "when a song is pressed");
    const auto place = [&](double x, double y) { return lightmorph::Point{756 - 163 + x, 4 + y}; };
    desktop.scene.tap(place(163, 142));
    require(
        desktop.asked == "music pause" && waveforms().size() == 1 && !waveforms().front()->isPlaying(),
        "It does not pause: " + desktop.asked
    );
    desktop.scene.tap(place(163 + 61.6, 142));
    require(desktop.asked == "music next", "It does not go to the next song: " + desktop.asked);
    desktop.press(
        desktop.scene.centerOf(morphglass::testing::all<morphglass::Slider>(island.media()).front())
    );
    require(desktop.asked == "music 100", "It does not move in the song: " + desktop.asked);

    // In the card the volume has a row.
    desktop.audio.output->volume = 0.5;
    desktop.show();
    desktop.requireIsland(Stage::Card, 326, 215.2, "when the volume changes in the card");
    desktop.press(place(38.4 + (326 - 38.4 - 48) / 4, 183));
    require(
        desktop.changedNodes == std::vector<uint32_t>{40} && near(desktop.changedVolume, 0.25, 0.01),
        "The card does not change the volume: " + std::to_string(desktop.changedVolume)
    );
    desktop.scene.advance(3);
    require(island.stage() == Stage::Card, "It closes under the pointer");
    desktop.hover({}, true);
    desktop.scene.advance(2);
    desktop.requireIsland(Stage::Media, 168, 30, "once the pointer leaves the card");
    play({});
    desktop.requireIsland(Stage::Rest, 124, 30, "when the player is gone");
}

// The wheel goes from player to player, and to the volumes when it is open.
void turns() {
    Desktop desktop;
    desktop.show();
    IslandView &island = desktop.island();
    const auto play = [&](std::vector<MediaItem> items) {
        island.setMedia(items);
        desktop.scene.advance(0.8);
    };
    const lightmorph::Point point{756, 20};
    const auto requireSong = [&](Stage stage, const std::string &player, const std::string &when) {
        require(
            island.stage() == stage && island.media()->item().player == player, "Another is shown " + when
        );
        for (const auto &view : morphglass::testing::all<MediaView>(desktop.bar->view())) {
            const bool isHidden = view->mode() == MediaView::Mode::Hidden;
            require(isHidden == (view != island.media()), "Two songs are shown " + when);
        }
    };
    play({song("music")});
    desktop.wheel(point, {0, -16});
    requireSong(Stage::Media, "music", "with one player");
    play({song("video"), song("music")});
    requireSong(Stage::Media, "video", "after it starts");
    desktop.wheel(point, {0, -16});
    requireSong(Stage::Media, "music", "after the wheel");
    play({song("video"), song("music")});
    requireSong(Stage::Media, "music", "after the players say something");
    desktop.wheel(point, {-16, 0});
    requireSong(Stage::Media, "video", "after the wheel goes around");

    desktop.hover(point);
    desktop.scene.tap(point);
    desktop.scene.advance(0.8);
    requireSong(Stage::Card, "video", "when it opens");
    desktop.wheel(point, {0, -16});
    requireSong(Stage::Card, "music", "after the wheel in the card");
    desktop.wheel(point, {0, -16});
    require(island.stage() == Stage::Applications, "The volumes are not after the players");
    desktop.wheel(point, {0, -16});
    requireSong(Stage::Card, "video", "after the volumes");
    desktop.wheel(point, {0, 16});
    require(island.stage() == Stage::Applications, "The wheel does not go back");
    desktop.wheel(point, {0, 16});
    requireSong(Stage::Card, "music", "before the volumes");
    play({song("video")});
    requireSong(Stage::Card, "video", "when the one that was open is gone");
}

} // namespace

int main() {
    try {
        rest();
        volume();
        applications();
        movement();
        media();
        turns();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
