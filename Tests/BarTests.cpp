//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Bar/BarController.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Tests/Support/ComponentScene.h"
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
    lightmorph::Rect input;
    std::shared_ptr<BarController> bar;
    AudioState audio{AudioStream{{40}, "Speakers", {}, 0.5, false}, {}};

    explicit Desktop(double width = 1512) : scene({width, BarController::panelHeight}) {
        bar = std::make_shared<BarController>(
            [this](const auto &nodes, double volume) {
                changedNodes = nodes;
                changedVolume = volume;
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
    desktop.requireIsland(Stage::Volume, 228, 84, "after a change");
    require(near(desktop.island().output()->slider()->value(), 0.55), "It does not show the volume");
    require(near(desktop.island().output()->alpha(), 1), "The volume does not appear");
    // Another change keeps it open.
    desktop.scene.advance(0.5);
    desktop.audio.output->muted = true;
    desktop.show(1);
    desktop.requireIsland(Stage::Volume, 228, 84, "after it is muted");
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
    desktop.requireIsland(Stage::Volume, 228, 84, "with applications");
    desktop.hover({756, 40});
    desktop.requireIsland(Stage::Applications, 228, 168, "under the pointer");
    desktop.scene.advance(3);
    desktop.requireIsland(Stage::Applications, 228, 168, "while the pointer stays");

    const auto browser = desktop.island().applications().front();
    require(
        near(desktop.island().applications().back()->slider()->value(), 1),
        "A volume over the top is not full"
    );
    // The middle of the browser's bar.
    const auto middle = desktop.scene.centerOf(browser->slider());
    morphglass::PointerEvent press;
    press.identifier = 1;
    press.kind = morphglass::PointerKind::Mouse;
    press.location = middle;
    for (const auto phase : {morphglass::PointerPhase::Began, morphglass::PointerPhase::Ended}) {
        press.phase = phase;
        press.buttons = phase == morphglass::PointerPhase::Began ? 1 : 0;
        press.timestamp = desktop.scene.time;
        morphglass::testing::sendTouch(desktop.scene.scene, press);
        desktop.scene.advance();
    }
    require(
        desktop.changedNodes == std::vector<uint32_t>{61, 62} && near(desktop.changedVolume, 0.5, 0.01),
        "The browser's volume does not follow the pointer: " + std::to_string(desktop.changedVolume)
    );

    desktop.audio.applications.erase(desktop.audio.applications.begin());
    desktop.show();
    desktop.requireIsland(Stage::Applications, 228, 126, "after an application goes away");
    require(
        near(desktop.scene.centerOf(desktop.island().applications().front()).y, 88), "Its row stays behind"
    );
    desktop.audio.applications = std::vector<AudioStream>(9);
    for (uint32_t index = 0; index < 9; ++index) {
        desktop.audio.applications[index].nodes = {100 + index};
    }
    desktop.show();
    desktop.requireIsland(Stage::Applications, 228, 294, "with many applications");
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
            near(bar.x - frame.origin.x, 91 * scale, 0.1) && near(bar.y - frame.origin.y, 42 * scale, 0.1),
            "The volume is out of its place in step " + std::to_string(step)
        );
    }
    desktop.requireIsland(Stage::Rest, 124, 30, "after it opened and closed");
}

} // namespace

int main() {
    try {
        rest();
        volume();
        applications();
        movement();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
