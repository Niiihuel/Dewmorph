//
//  Created by niihuel on 2027/01/02.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Applications/ApplicationService.h"
#include "Bar/Overlay.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include <functional>
#include <optional>

namespace morphglass {
class Button;
class ContentUnavailableView;
class PageControl;
class PanGestureRecognizer;
class TapGestureRecognizer;
class VisualEffectView;
} // namespace morphglass

namespace dewmorph {

// All of the applications over the whole screen, in pages, as the Launchpad that macOS had up to 15. The one
// of macOS 27 is LauncherView.
class LaunchpadView final : public Overlay, public morphglass::ScrollViewDelegate {
    public:
    // What is over the screen, and how long it takes to come and to go.
    static constexpr auto veil = morphglass::BlurEffectStyle::SystemUltraThinMaterialDark;
    static constexpr double coming = 0.28;
    static constexpr double going = 0.2;

    struct Handlers {
        std::function<void(const std::string &id)> open;
        std::function<void()> close;
        // Once it comes, and as soon as it goes: the compositor gives it no place beside the Dock, which has
        // to have the same behind it.
        std::function<void(bool isThere)> veilDock;
        // What the Dock has of the place that this gets, where its windows may come closer than its own space.
        morphglass::EdgeInsets dock{};
    };

    // `picture` is what the screen shows, for the blur, or null. It goes behind all that `root` has.
    static std::shared_ptr<LaunchpadView> create(
        const std::shared_ptr<const morphglass::Image> &picture,
        const std::shared_ptr<morphglass::View> &root,
        Handlers handlers
    );

    ~LaunchpadView() override;

    void setApplications(std::vector<Application> applications);

    void enter(lightmorph::Size room) override;

    void leave(std::function<void()> completion) override;

    // It forgets what was typed, or closes.
    void cancel() override;

    // Those of all the pages, in their order.
    std::vector<std::string> shown() const;

    // The one that Return opens, or nothing.
    std::optional<std::string> selected() const;

    size_t page() const {
        return page_;
    }

    size_t pages() const;

    private:
    class Field;

    LaunchpadView() = default;

    void scrollViewDidScroll(morphglass::ScrollView &scroll) override;

    // Finds what the field asks for, and puts it in its pages.
    void update();

    void select(std::optional<size_t> place);

    void turn(size_t page);

    bool press(const morphglass::KeyEvent &event);

    void wheeled(morphglass::PanGestureRecognizer &gesture);

    void tapped(morphglass::TapGestureRecognizer &gesture);

    // All of it but what is behind, nearer than it is while it comes and goes.
    void setNear(bool isNear);

    Handlers handlers_;
    std::vector<Application> applications_;
    // One for each application.
    std::vector<std::shared_ptr<morphglass::Button>> tiles_;
    // Places in them.
    std::vector<size_t> shown_;
    std::optional<size_t> selected_;
    size_t columns_ = 1;
    size_t rows_ = 1;
    size_t page_ = 0;
    size_t wheelStart_ = 0;
    std::shared_ptr<morphglass::View> source_;
    std::shared_ptr<morphglass::VisualEffectView> veil_;
    std::shared_ptr<morphglass::View> content_;
    std::shared_ptr<Field> field_;
    std::shared_ptr<morphglass::ScrollView> scroll_;
    std::shared_ptr<morphglass::PageControl> dots_;
    std::shared_ptr<morphglass::ContentUnavailableView> nothing_;
};

} // namespace dewmorph
