//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Bar/Overlay.h"
#include "Wallpaper/Wallpaper.h"
#include <functional>
#include <optional>

namespace morphglass {
class BackdropSourceView;
class ContentUnavailableView;
class GradientView;
class ImageView;
class Label;
class PanGestureRecognizer;
class SegmentedControl;
class ShapeView;
class TapGestureRecognizer;
class Timer;
class VisualEffectView;
} // namespace morphglass

namespace dewmorph {

class WallpaperView;

// Chooses the wallpaper: a strip of glass at the foot of the screen with a narrow card for each one, of
// which the one that is selected is open. It stays while the desktop behind it changes, to try others.
class WallpaperStrip final : public Overlay {
    public:
    struct Handlers {
        // It may be the next one.
        std::function<void(const std::filesystem::path &file)> prepare;
        // With the place of its card on the screen.
        std::function<void(const std::filesystem::path &file, const lightmorph::Rect &card)> show;
        std::function<void()> close;
    };

    // `picture` is what the screen shows, for the glass, or null, and whether there is a window in it. It
    // goes behind all that `root` has.
    static std::shared_ptr<WallpaperStrip> create(
        const std::shared_ptr<const morphglass::Image> &picture,
        const std::shared_ptr<morphglass::View> &root,
        bool hasWindow,
        Handlers handlers
    );

    ~WallpaperStrip() override;

    // `current` is the one that the desktop has, if it is known.
    void setWallpapers(std::vector<Wallpaper> wallpapers, const std::filesystem::path &current);

    void enter(lightmorph::Size room) override;

    void leave(std::function<void()> completion) override;

    void cancel() override;

    // Of those that are shown, or null when there are none.
    const Wallpaper *selected() const;

    // Of the one that is selected, on the screen.
    lightmorph::Rect openCard();

    const std::shared_ptr<morphglass::VisualEffectView> &panel() const {
        return panel_;
    }

    // All of them, those that move and the others.
    const std::shared_ptr<morphglass::SegmentedControl> &kinds() const {
        return kinds_;
    }

    bool canBecomeFirstResponder() const override {
        return true;
    }

    bool handleKeyEvent(const morphglass::KeyEvent &event) override;

    private:
    struct Card {
        // Its place among the wallpapers.
        size_t wallpaper = 0;
        std::shared_ptr<morphglass::View> view;
        std::shared_ptr<WallpaperView> picture;
        // Over the picture of one that is not open.
        std::shared_ptr<morphglass::View> shade;
    };

    WallpaperStrip() = default;

    // Only those of the kind that is chosen.
    void fill(const std::filesystem::path &selected);

    void select(size_t place);

    // Puts each card where it is with `position_`.
    void place();

    // Around the card that is selected.
    void placeRing();

    // Once it stays selected for a moment.
    void settle();

    void choose();

    void scrolled(morphglass::PanGestureRecognizer &gesture);

    void tapped(morphglass::TapGestureRecognizer &gesture);

    Handlers handlers_;
    std::vector<Wallpaper> wallpapers_;
    std::vector<Card> cards_;
    size_t selected_ = 0;
    // Among the cards, which one is open. Between two of them, both are in part.
    double position_ = 0;
    double scrollStart_ = 0;
    std::shared_ptr<morphglass::Timer> settling_;
    // What the screen showed as this came, and the small picture of the wallpaper in it.
    std::shared_ptr<const morphglass::Image> screen_;
    bool hasWindow_ = false;
    std::shared_ptr<const morphglass::Image> before_;
    // What is behind the glass, or null without it, and what is there since another one was chosen.
    std::shared_ptr<morphglass::BackdropSourceView> source_;
    std::shared_ptr<morphglass::ImageView> behind_;
    std::shared_ptr<morphglass::VisualEffectView> panel_;
    std::shared_ptr<morphglass::Label> name_;
    std::shared_ptr<morphglass::SegmentedControl> kinds_;
    std::shared_ptr<morphglass::View> row_;
    // The row fades where it goes on.
    std::shared_ptr<morphglass::GradientView> fade_;
    std::shared_ptr<morphglass::ShapeView> ring_;
    std::shared_ptr<morphglass::View> badge_;
    // Why there are no cards.
    std::shared_ptr<morphglass::ContentUnavailableView> nothing_;
};

} // namespace dewmorph
