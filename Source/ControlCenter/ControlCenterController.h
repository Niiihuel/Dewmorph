//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "Media/ItemPlayer.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Status/StatusMenus.h"

namespace morphglass {
class ControlTile;
class NowPlayingView;
} // namespace morphglass

namespace dewmorph {

// The controls of the computer in one panel, each in its place of a Mac's Control Center. What the computer
// does not have is not there.
class ControlCenterController final : public morphglass::ViewController {
    public:
    // Around its tiles, whose corners it follows.
    static constexpr double cornerRadius = 40;

    // The others open what each tile is about. The tiles are of glass, or cards where there is nothing behind
    // the panel for it to show.
    ControlCenterController(
        const StatusActions &actions,
        std::function<void()> openWiFi,
        std::function<void()> openBluetooth,
        const std::function<void()> &openSound,
        std::function<void()> openFocus,
        bool isGlass
    );

    void setNetwork(const NetworkState &state);

    void setBluetooth(const BluetoothState &state);

    void setBrightness(std::optional<double> level);

    // The volume of the computer.
    void setOutput(const std::optional<AudioStream> &output);

    // What plays, or played last.
    void setMedia(const std::optional<MediaItem> &item);

    void setDoNotDisturb(const Quiet &quiet);

    void setDark(std::optional<bool> isDark);

    void setNightShift(std::optional<bool> isOn);

    protected:
    void viewDidLoad() override;

    private:
    class SliderTile;

    void layoutTiles();

    const std::shared_ptr<const MediaActions> mediaActions_;
    std::shared_ptr<ItemPlayer> player_;
    std::vector<uint32_t> outputNodes_;
    std::shared_ptr<morphglass::ControlTile> wifi_;
    std::shared_ptr<morphglass::ControlTile> bluetooth_;
    std::shared_ptr<morphglass::ControlTile> focus_;
    std::shared_ptr<morphglass::ControlTile> dark_;
    std::shared_ptr<morphglass::ControlTile> night_;
    std::shared_ptr<morphglass::View> media_;
    std::shared_ptr<morphglass::NowPlayingView> nowPlaying_;
    std::shared_ptr<SliderTile> display_;
    std::shared_ptr<SliderTile> sound_;
};

} // namespace dewmorph
