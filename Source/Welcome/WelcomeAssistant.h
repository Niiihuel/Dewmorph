//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Appearance/AppearanceService.h"
#include "Applications/PackageService.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Settings/Keyboard.h"
#include "Settings/ScreenSize.h"
#include "Wallpaper/Wallpaper.h"
#include <map>
#include <set>

namespace morphglass {
class Button;
class ImageView;
class Label;
class VisualEffectView;
class WelcomeController;
} // namespace morphglass

namespace dewmorph {

class ChoiceGrid;
class WallpaperView;

struct WelcomeState {
    // What the shell speaks: "es".
    std::string language = "en";
    // None where it cannot be changed from here.
    std::optional<Keyboard> keyboard{};
    std::vector<LayoutName> layoutNames{};
    std::string keyboardProblem{};
    Appearance appearance{};
    // Dark at night and light by day.
    bool isAutomatic = false;
    // The one on the desktop, for all of the screen.
    std::shared_ptr<const morphglass::Image> picture{};
    std::vector<Wallpaper> wallpapers{};
    // None where its size cannot be changed from here.
    std::optional<Screen> screen{};
    std::string screenProblem{};
    // Applications to install, and what those that are chosen would do, once it is known.
    std::vector<Package> suggested{};
    std::optional<PackageChange> change{};
    // The keys of each word of the shell.
    std::map<std::string, std::string> shortcuts{};
};

struct WelcomeActions {
    // What is made after this speaks it.
    std::function<void(const std::string &code)> setLanguage{};
    // The one that the session begins with.
    std::function<void(const KeyboardLayout &layout)> setLayout{};
    std::function<void(const std::function<void(Appearance &)> &edit)> changeAppearance{};
    std::function<void(bool isAutomatic)> setAutomatic{};
    std::function<void(double scale)> setScale{};
    // What installing these would do, which `change` of the state gets.
    std::function<void(const std::vector<std::string> &packages)> measure{};
    // It is over, and these are to be installed.
    std::function<void(const std::vector<std::string> &packages)> finish{};
};

// Those that are offered, by what they are for.
const std::vector<Suggestion> &suggestedApplications();

// The assistant of a new Mac: the greeting of the kit over the wallpaper, and then one thing to choose at a
// time, each in all of the screen and seen at once. The desktop comes when it is over. All of it can be left
// for later, and is in the settings too.
class WelcomeAssistant final : public morphglass::ViewController {
    public:
    enum class Step : uint8_t { Language, Keyboard, Appearance, Wallpaper, Size, Applications, Shortcuts };

    static std::shared_ptr<WelcomeAssistant> create(WelcomeActions actions);

    void change(const std::function<void(WelcomeState &state)> &edit);

    const WelcomeState &state() const {
        return state_;
    }

    // None during the greeting.
    std::optional<Step> step() const {
        return step_;
    }

    // Those that there is something to choose in.
    std::vector<Step> steps() const;

    void goOn();

    void goBack();

    // Leaves the rest as it is.
    void leaveForLater();

    // With their packages.
    const std::set<std::string> &chosen() const {
        return chosen_;
    }

    bool canBecomeFirstResponder() const override {
        return true;
    }

    bool handleKeyEvent(const morphglass::KeyEvent &event) override;

    protected:
    void viewDidLoad() override;

    void viewDidAppear(bool animated) override;

    void viewDidLayoutSubviews() override;

    private:
    explicit WelcomeAssistant(WelcomeActions actions);

    void show(Step step, bool isForward);

    std::shared_ptr<morphglass::View> makePage(Step step);

    std::shared_ptr<morphglass::View> makeContent(Step step);

    void update();

    // Of what there is to choose in `cells_`.
    std::shared_ptr<morphglass::View> makeCells(size_t columns);

    void updateLanguages();

    void updateKeyboards();

    void updateApplications();

    void select(const std::function<bool(const std::string &identifier)> &isChosen);

    void toggle(const std::string &package);

    // With those that were chosen.
    void finish(bool installs);

    const WelcomeActions actions_;
    WelcomeState state_;
    std::optional<Step> step_;
    std::set<std::string> chosen_;
    bool isLeaving_ = false;
    // Until it has been read.
    std::shared_ptr<morphglass::WelcomeController> greeting_;
    std::shared_ptr<WallpaperView> background_;
    // Over the wallpaper, for the rest to be read.
    std::shared_ptr<morphglass::VisualEffectView> veil_;
    std::shared_ptr<morphglass::View> front_;
    std::shared_ptr<morphglass::View> page_;
    std::shared_ptr<morphglass::Button> back_;
    std::shared_ptr<morphglass::Button> later_;
    std::shared_ptr<morphglass::Button> next_;
    // Of the page that is shown.
    std::shared_ptr<morphglass::ImageView> symbol_;
    std::shared_ptr<ChoiceGrid> choices_;
    std::shared_ptr<ChoiceGrid> accents_;
    std::shared_ptr<morphglass::View> cells_;
    std::shared_ptr<morphglass::Label> note_;
    std::vector<std::filesystem::path> shownWallpapers_;
    std::vector<double> scales_;
};

} // namespace dewmorph
