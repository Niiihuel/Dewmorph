//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/AudioService.h"
#include "ControlCenter/ControlGrid.h"
#include "ControlCenter/MediaTile.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Menus/ContextMenuInteraction/ContextMenuInteraction.h"
#include "Status/StatusMenus.h"

namespace morphglass {
class Button;
class ControlTile;
class Label;
class PanGestureRecognizer;
class VisualEffectView;
} // namespace morphglass

namespace dewmorph {

// The controls of the computer in one panel. They begin as in a Mac's Control Center, and "Edit Controls"
// lets them be moved, taken away and put back, as there. What the computer does not have is not there.
class ControlCenterController final : public morphglass::ViewController,
                                      public morphglass::ContextMenuInteractionDelegate {
    public:
    // What the editing of the controls does out of the panel.
    struct Editing {
        // Told of the places after each change that the user makes to them.
        std::function<void(const ControlPlaces &)> placed;
        // At "Edit Controls" and "Done", which wait for setEditing().
        std::function<void(bool isEditing)> edit;
        // Takes everything to where it was at first.
        std::function<void()> reset;
        // Whether the header has a control that is dragged to this point of the panel's view, which is then
        // seen there.
        std::function<bool(Control control, lightmorph::Point point)> dragToHeader;
        // The end of it, and whether it stays there if that is where it is.
        std::function<void(bool stays)> dropInHeader;
    };

    // The others open what each tile is about. The tiles are of glass, or cards where there is nothing behind
    // the panel for it to show: the screen cannot be seen there, nor its picture kept.
    ControlCenterController(
        const StatusActions &actions,
        std::function<void()> openWiFi,
        std::function<void()> openBluetooth,
        const std::function<void()> &openSound,
        std::function<void()> openFocus,
        bool isGlass,
        Editing editing
    );

    // Those that the user has given. The others are for the panel to choose.
    void setPlaces(const ControlPlaces &places);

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

    // Told over the tiles.
    void setCaptures(const std::vector<Capture> &captures);

    // The controls do nothing while they are edited, and have more room.
    void setEditing(bool isEditing);

    // Around its tiles, whose corners it follows.
    double cornerRadius() const;

    // Puts it where there is room, if it is not in the grid, when it comes to this point of the view.
    void put(Control control, lightmorph::Point point);

    // Its size and "Remove", at a press of the other button.
    std::shared_ptr<morphglass::ContextMenuConfiguration> configurationForMenuAtLocation(
        morphglass::ContextMenuInteraction &interaction, lightmorph::Point location
    ) override;

    // Escape is "Done" while they are edited, and closes the panel after that.
    std::vector<morphglass::KeyCommand> keyCommands() const override;

    protected:
    void viewDidLoad() override;

    void viewDidAppear(bool animated) override;

    private:
    class SliderTile;

    struct Tile {
        const char *name;
        std::shared_ptr<morphglass::View> view;
        // Those that it can have, in places of the grid, the smallest first.
        std::vector<int> widths;
        // Whether the computer has it.
        bool isPresent = true;
        // Takes it away, or puts it back.
        std::shared_ptr<morphglass::Button> badge{};
        // Around it while it is edited.
        std::shared_ptr<morphglass::View> ring{};
        // At its corner, to make it wider or narrower.
        std::shared_ptr<morphglass::View> grip{};
    };

    void setPresent(Control control, bool isPresent);

    // Of what the computer has.
    ControlPlaces presentPlaces() const;

    void layoutTiles();

    // What the editing puts over a tile, whose frame may be that of the pointer.
    void layoutMarks(Control control, lightmorph::Rect frame, bool isOther, bool isShown = true);

    void layoutSlots(double top);

    // The rings light up and go out for as long as the controls are edited.
    void pulse();

    void setResetting(bool isResetting);

    // Takes them as the user's own.
    void place(const ControlPlaces &places);

    void remove(Control control);

    void add(Control control);

    void resize(Control control, int width);

    std::optional<Control> controlAt(lightmorph::Point point) const;

    void drag(morphglass::PanGestureRecognizer &gesture);

    void follow(lightmorph::Point point);

    void stretch(double by);

    const Editing editing_;
    std::map<Control, Tile> tiles_;
    // Where they are until the user moves them.
    ControlPlaces firstPlaces_;
    ControlPlaces places_;
    // Those that are in the grid now.
    ControlPlaces arranged_;
    int rows_ = 0;
    bool isEditing_ = false;

    // The control under the pointer, while it is dragged.
    struct Drag {
        Control control;
        // From the middle of its tile to the pointer.
        lightmorph::Point grip;
        // The others, before.
        ControlPlaces places;
        // Where it is going to be, or nothing out of the grid.
        std::optional<ControlPlace> to;
        // Its tile stays where it was then.
        bool isInHeader = false;
        // By its grip, from this frame.
        std::optional<lightmorph::Rect> stretched{};
    };

    std::optional<Drag> drag_;
    std::shared_ptr<morphglass::PanGestureRecognizer> pan_;
    // The places of the grid that are free, and that of the one that is dragged.
    std::shared_ptr<morphglass::View> slots_;
    std::shared_ptr<morphglass::View> target_;
    std::shared_ptr<morphglass::View> rings_;
    // The badges and the grips, whose glass is taken at once.
    std::shared_ptr<morphglass::VisualEffectView> marks_;
    // Over the ones that are not in the grid.
    std::shared_ptr<morphglass::Label> othersTitle_;
    std::shared_ptr<morphglass::View> editCapsule_;
    std::shared_ptr<morphglass::Label> editTitle_;
    std::shared_ptr<morphglass::Button> edit_;
    std::shared_ptr<morphglass::View> resetCapsule_;
    std::shared_ptr<morphglass::Label> resetTitle_;
    // After a first press of "Reset", which a second one confirms.
    bool isResetting_ = false;
    std::vector<uint32_t> outputNodes_;
    std::shared_ptr<morphglass::ControlTile> wifi_;
    std::shared_ptr<morphglass::ControlTile> bluetooth_;
    std::shared_ptr<morphglass::ControlTile> focus_;
    std::shared_ptr<morphglass::ControlTile> dark_;
    std::shared_ptr<morphglass::ControlTile> night_;
    std::shared_ptr<morphglass::ControlTile> screenshot_;
    // One beside the other.
    std::shared_ptr<morphglass::View> captures_;
    std::shared_ptr<morphglass::View> media_;
    std::shared_ptr<MediaTile> nowPlaying_;
    std::shared_ptr<SliderTile> display_;
    std::shared_ptr<SliderTile> sound_;
};

} // namespace dewmorph
