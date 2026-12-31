//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Bar/Overlay.h"
#include "Wallpaper/Wallpaper.h"
#include <chrono>
#include <functional>
#include <optional>

namespace morphglass {
class ContentUnavailableView;
class ImageView;
class Label;
class PanGestureRecognizer;
class TapGestureRecognizer;
class Timer;
} // namespace morphglass

namespace dewmorph {

class WallpaperView;

// Chooses the wallpaper: the desktop draws back into a card, with the others at its sides, and the one that
// is chosen grows until it is the desktop.
class WallpaperPicker final : public Overlay {
    public:
    struct Handlers {
        // It may be the next one.
        std::function<void(const std::filesystem::path &file)> prepare;
        // Of this many pixels at its longest side.
        std::function<void(const std::filesystem::path &file, double side, WallpaperActions::Loaded loaded)>
            load;
        // Behind this, which covers the screen until it is there.
        std::function<void(const std::filesystem::path &file)> show;
        std::function<void()> close;
        // The header, which the picture of the screen has too: there is a single one to be seen.
        std::function<void(bool isShown)> showHeader;
    };

    // `picture` is what the screen shows, or null.
    static std::shared_ptr<WallpaperPicker>
    create(const std::shared_ptr<const morphglass::Image> &picture, Handlers handlers);

    ~WallpaperPicker() override;

    // `current` is the one that the desktop has, if it is known.
    void setWallpapers(std::vector<Wallpaper> wallpapers, const std::filesystem::path &current);

    void enter(lightmorph::Size room) override;

    void leave(std::function<void()> completion) override;

    void cancel() override;

    // Null when there are none.
    const Wallpaper *selected() const;

    // Where a card is on the screen.
    lightmorph::Rect cardFrame(size_t index);

    bool canBecomeFirstResponder() const override {
        return true;
    }

    bool handleKeyEvent(const morphglass::KeyEvent &event) override;

    protected:
    bool advanceAnimations(double timestamp) override;

    private:
    // It has always the same size, and is drawn larger or smaller.
    struct Card {
        std::shared_ptr<morphglass::View> view;
        std::shared_ptr<WallpaperView> picture;
        // The light on its edge, as that of a pane of glass.
        std::shared_ptr<morphglass::View> edge;
        // Over the one that is not in the middle.
        std::shared_ptr<morphglass::View> shade;
        // Its picture has all that the screen can show of it.
        bool isWhole = false;
    };

    WallpaperPicker() = default;

    Card makeCard(const std::shared_ptr<WallpaperView> &picture);

    // The desktop draws back, if it did not yet.
    void begin();

    void select(size_t index);

    // The first one with a word that begins like this.
    void find(const std::string &letters);

    // Puts each card where it is with `position_` and `isOpen_`.
    void place();

    void placeCard(const Card &card, double distance);

    // The corners do not go with what is animated.
    void roundTo(double radius);

    void setRadius(double radius);

    // Once it stays selected for a moment.
    void settle();

    void loadAround();

    // Its colors, behind all of them.
    void paint();

    void choose();

    void follow(morphglass::PanGestureRecognizer &gesture, double way, double step);

    void scrolled(morphglass::PanGestureRecognizer &gesture);

    void dragged(morphglass::PanGestureRecognizer &gesture);

    void tapped(morphglass::TapGestureRecognizer &gesture);

    Handlers handlers_;
    std::vector<Wallpaper> wallpapers_;
    // One for each of them.
    std::vector<Card> cards_;
    size_t selected_ = 0;
    // The one of the desktop.
    std::optional<size_t> current_;
    // Which one is in the middle. Between two of them, neither is.
    double position_ = 0;
    double moveStart_ = 0;
    // Whether there are cards, and not one that is the whole screen.
    bool isOpen_ = false;
    double radius_ = 0;
    double radiusBefore_ = 0;
    double radiusGoal_ = 0;
    std::optional<double> roundingStart_;
    bool isFound_ = false;
    bool isChosen_ = false;
    std::string typed_;
    std::chrono::steady_clock::time_point typedAt_{};
    std::shared_ptr<morphglass::Timer> settling_;
    std::shared_ptr<morphglass::Timer> waiting_;
    std::shared_ptr<morphglass::ImageView> behind_;
    // What the screen showed as this came, over the card of the wallpaper in it. Without one, this only
    // fades.
    std::optional<Card> desktop_;
    std::shared_ptr<morphglass::Label> name_;
    // Why there are no cards.
    std::shared_ptr<morphglass::ContentUnavailableView> nothing_;
};

} // namespace dewmorph
