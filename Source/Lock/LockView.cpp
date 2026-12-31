//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Lock/LockView.h"
#include "Language/Language.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Interactions/KeyframeAnimator/KeyframeAnimator.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/FaceScanView/FaceScanView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/MeshGradientView/MeshGradientView.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/Views/TimelineView/TimelineView.h"
#include "Status/Clock.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

// All of this is measured on pictures of the one in macOS 26, in points: from the top of the screen, and from
// its foot for the user.
constexpr double dateCenter = 102.5;
constexpr double dateSize = 27;
constexpr double dateAlpha = 0.8;
constexpr double timeCenter = 180;
constexpr double timeSize = 133;
constexpr double timeHeight = 160;
constexpr double timeWhite = 0.39;
constexpr double timeBlur = 12;
constexpr double faceCenter = 141;
constexpr double faceSide = 48;
constexpr double nameCenter = 93;
constexpr double nameSize = 15;
constexpr double fieldCenter = 62;
constexpr double hintSize = 12;
constexpr double hintAlpha = 0.85;
constexpr lightmorph::Size fieldSize{180, 30};
constexpr double fieldText = 13;
constexpr double fieldInset = 12;
constexpr double messageCenter = 32;
constexpr double statusCenter = 14;
constexpr double statusMargin = 21;
constexpr double statusGap = 18;
constexpr double chargeGap = 5;
constexpr double wifiSize = 15;
constexpr double textHeight = 40;
constexpr double fade = 0.2;
// The Mac's could not be measured: these two are by eye.
constexpr double passage = 0.5;
constexpr double awayScale = 1.08;
constexpr double dusk = 1;
constexpr double dawn = 0.4;
// The island ends over the date.
constexpr double islandTop = 4;
constexpr lightmorph::Size islandRest{60, 30};
constexpr double islandSide = 78;
constexpr double islandCorner = 26;
constexpr double scanSide = 46;
// As a phone, which then wants the password.
constexpr int mostRefusals = 5;
constexpr double shakeReach = 10;
constexpr double shakeStep = 0.07;

std::shared_ptr<Label> makeText(double size, FontWeight weight, bool hasShadow = true) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(Color::white());
    label->setTextAlignment(TextAlignment::Center);
    if (hasShadow) {
        label->layer()->setShadowOpacity(0.3F);
        label->layer()->setShadowRadius(4);
        label->layer()->setShadowOffset({0, 1});
    }
    return label;
}

// Dark, since most of it is lit for as long as the screen is locked.
std::shared_ptr<View> makeColors() {
    const auto color = [](int red, int green, int blue) {
        return Color(red / 255.0F, green / 255.0F, blue / 255.0F);
    };
    return MeshGradientView::create(
        3,
        3,
        {{0, 0}, {0.5, 0}, {1, 0}, {0, 0.45}, {0.6, 0.4}, {1, 0.55}, {0, 1}, {0.45, 1}, {1, 1}},
        {color(10, 20, 52),
         color(18, 40, 92),
         color(30, 34, 96),
         color(16, 62, 120),
         color(44, 88, 160),
         color(66, 52, 130),
         color(8, 24, 60),
         color(20, 32, 84),
         color(26, 14, 54)}
    );
}

} // namespace

class LockView::Field final : public TextField {
    public:
    using TextField::setContentInsets;
    using TextField::setPlaceholderColor;

    std::function<void(const KeyEvent &event)> press;

    bool handleKeyEvent(const KeyEvent &event) override {
        if (event.pressed) {
            press(event);
        }
        return TextField::handleKeyEvent(event);
    }
};

std::shared_ptr<LockView> LockView::create(const Look &look, Handler entered) {
    std::shared_ptr<LockView> view(new LockView());
    view->entered_ = std::move(entered);
    view->build(look);
    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(view, &LockView::tapped);
    view->addGestureRecognizer(tap);
    return view;
}

void LockView::build(const Look &look) {
    desktop_ = std::make_shared<ImageView>();
    desktop_->setBackgroundColor(Color::black());
    addSubview(desktop_);
    scenery_ = std::make_shared<View>();
    addSubview(scenery_);
    dark_ = std::make_shared<View>();
    dark_->setBackgroundColor(Color::black());
    dark_->setUserInteractionEnabled(false);
    dark_->setAlpha(0);
    addSubview(dark_);
    setAway(true);
    if (look.wallpaper) {
        picture_ = WallpaperView::create(look.wallpaper, look.player);
        wallpaper_ = picture_;
    } else {
        wallpaper_ = makeColors();
    }
    scenery_->addSubview(wallpaper_);

    const auto face = std::make_shared<View>();
    face->setUserInteractionEnabled(false);
    date_ = makeText(dateSize, FontWeight::Semibold);
    date_->setAlpha(dateAlpha);
    face->addSubview(date_);
    time_ = makeText(timeSize, FontWeight::Semibold, false);
    glass_ = std::make_shared<VisualEffectView>(BlurEffect::effectWithBlurRadius(timeBlur));
    glass_->contentView()->setBackgroundColor(Color::withWhite(1, timeWhite));
    glass_->setMask(time_);
    face->addSubview(glass_);
    clock_ = TimelineView::create(
        TimelineSchedule::everyMinute(), face, [this, dates = regionalDates()](TimelineView::Date) {
            const auto now = currentCalendarDate();
            date_->setText(dateText(now, dates));
            time_->setText(faceText(now, dates));
        }
    );
    clock_->setUserInteractionEnabled(false);
    scenery_->addSubview(clock_);

    face_ = std::make_shared<ImageView>(
        look.face
            ? look.face
            : Image::systemNamed("person.crop.circle.fill", ImageSymbolConfiguration::withPointSize(faceSide))
    );
    face_->setTintColor(Color::white());
    face_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    face_->setClipsToBounds(true);
    face_->layer()->setCornerRadius(faceSide / 2);
    scenery_->addSubview(face_);
    name_ = makeText(nameSize, FontWeight::Semibold);
    name_->setText(look.name);
    scenery_->addSubview(name_);
    hint_ = makeText(hintSize, FontWeight::Semibold);
    hint_->setText(tr("Enter Password"));
    hint_->setAlpha(hintAlpha);
    scenery_->addSubview(hint_);
    message_ = makeText(hintSize, FontWeight::Medium);
    scenery_->addSubview(message_);

    panel_ = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    panel_->setContinuousCornerRadius(fieldSize.height / 2);
    panel_->setAlpha(0);
    scenery_->addSubview(panel_);
    const auto field = std::make_shared<Field>();
    field->setSecureTextEntry(true);
    field->setBorderStyle(TextFieldBorderStyle::None);
    field->setFont(Font::systemFont(fieldText));
    field->setTextColor(Color::white());
    field->setTintColor(Color::white());
    field->setPlaceholder(tr("Enter Password"));
    field->setPlaceholderColor(Color::withWhite(1, 0.6F));
    field->setContentInsets(fieldInset, fieldInset);
    field->press = [this](const KeyEvent &event) { press(event); };
    field->addAction([this](const auto &) { enter(); }, ControlEvent::EditingDidEndOnExit);
    // Also what an input method writes, without a key.
    field->addAction([this](const auto &) { setAsking(true); }, ControlEvent::EditingChanged);
    field_ = field;
    panel_->contentView()->addSubview(field_);
    activity_ = std::make_shared<ActivityIndicatorView>();
    activity_->setColor(Color::white());
    KeyframeTrack track;
    for (const double side : {-1.0, 1.0, -0.8, 0.8, -0.4, 0.0}) {
        track.cubic(side * shakeReach, shakeStep);
    }
    shake_ = KeyframeAnimator::create({track}, [](View &view, const std::vector<double> &values) {
        view.setTransform(lightmorph::Transform3D::translation(values[0], 0, 0));
    });
    panel_->addInteraction(shake_);

    charge_ = makeText(fieldText, FontWeight::Medium);
    battery_ = BatteryIcon::create();
    wifi_ = WiFiIcon::create(wifiSize);
    for (const std::shared_ptr<View> &icon :
         {std::static_pointer_cast<View>(charge_),
          std::static_pointer_cast<View>(battery_),
          std::static_pointer_cast<View>(wifi_)}) {
        icon->setTintColor(Color::white());
        icon->setHidden(true);
        scenery_->addSubview(icon);
    }
}

void LockView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double foot = size.height;
    const auto place = [&](const std::shared_ptr<View> &view, double center, double height) {
        view->setFrame({0, center - height / 2, size.width, height});
    };
    desktop_->setFrame(bounds());
    dark_->setFrame(bounds());
    if (island_) {
        island_->setCenter({size.width / 2, island_->center().y});
    }
    // It may be drawing back.
    scenery_->setBounds(bounds());
    scenery_->setCenter({size.width / 2, size.height / 2});
    wallpaper_->setFrame(bounds());
    clock_->setFrame(bounds());
    place(date_, dateCenter, textHeight);
    place(glass_, timeCenter, timeHeight);
    time_->setFrame(glass_->bounds());
    face_->setFrame({(size.width - faceSide) / 2, foot - faceCenter - faceSide / 2, faceSide, faceSide});
    place(name_, foot - nameCenter, textHeight);
    place(hint_, foot - fieldCenter, textHeight);
    place(message_, foot - messageCenter, textHeight);
    // It may be moving to the sides.
    panel_->setBounds({0, 0, fieldSize.width, fieldSize.height});
    panel_->setCenter({size.width / 2, foot - fieldCenter});
    field_->setFrame({0, 0, fieldSize.width, fieldSize.height});

    double right = size.width - statusMargin;
    const auto put = [&](const std::shared_ptr<View> &icon, double gap) {
        if (!icon->isHidden()) {
            const auto own = icon->sizeThatFits(size);
            const double width = std::ceil(own.width);
            icon->setFrame({right - width, statusCenter - own.height / 2, width, own.height});
            right -= width + gap;
        }
    };
    put(wifi_, statusGap);
    put(battery_, chargeGap);
    put(charge_, 0);
}

void LockView::didMoveToWindow() {
    View::didMoveToWindow();
    if (window()) {
        field_->becomeFirstResponder();
    }
}

void LockView::setDesktop(const std::shared_ptr<const Image> &desktop) {
    desktop_->setImage(desktop);
}

void LockView::setAway(bool isAway) {
    const double scale = isAway && !traitCollection().accessibilityReduceMotion ? awayScale : 1;
    scenery_->setAlpha(isAway ? 0 : 1);
    scenery_->setTransform(lightmorph::Transform3D::scale(scale, scale, 1));
}

void LockView::setFaceHandler(std::function<void(bool)> look) {
    look_ = std::move(look);
    island_ = std::make_shared<View>();
    island_->setBackgroundColor(Color::black());
    island_->setUserInteractionEnabled(false);
    island_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    scan_ = FaceScanView::create();
    scan_->setTintColor(Color::white());
    island_->addSubview(scan_);
    // Under what makes it dark.
    insertSubview(island_, 2);
    setIslandOpen(false);
}

void LockView::setIslandOpen(bool isOpen) {
    const auto size = isOpen ? lightmorph::Size{islandSide, islandSide} : islandRest;
    const auto change = [&] {
        island_->setBounds({0, 0, size.width, size.height});
        island_->setCenter({bounds().size.width / 2, islandTop + size.height / 2});
        island_->layer()->setCornerRadius(isOpen ? islandCorner : size.height / 2);
        island_->setAlpha(isOpen ? 1 : 0);
        scan_->setBounds({0, 0, scanSide, scanSide});
        scan_->setCenter({size.width / 2, size.height / 2});
        const double scale = isOpen ? 1 : size.height / islandSide;
        scan_->setTransform(lightmorph::Transform3D::scale(scale, scale, 1));
    };
    if (traitCollection().accessibilityReduceMotion) {
        change();
        return;
    }
    const AnimationOptions options(AnimationCurve::EaseInOut, 1, false, false, false, true);
    View::animateSpring(0.45, 0.2, 0, 0, options, change);
}

void LockView::lookForFace(bool asked) {
    if (!look_ || !hasArrived_ || isLooking_ || (hasLooked_ && !asked) || refusals_ >= mostRefusals) {
        return;
    }
    isLooking_ = hasLooked_ = true;
    scan_->setState(FaceScanState::Scanning);
    setIslandOpen(true);
    look_(true);
}

void LockView::showFace(FaceAnswer answer, std::function<void()> then) {
    if (!isLooking_) {
        return;
    }
    const auto rest = [weak = std::weak_ptr(std::static_pointer_cast<LockView>(shared_from_this()))] {
        if (const auto self = weak.lock()) {
            self->isLooking_ = false;
            self->setIslandOpen(false);
        }
    };
    if (answer == FaceAnswer::Known) {
        scan_->setTintColor(Color::systemGreen());
        scan_->setState(FaceScanState::Recognized, true, [then = std::move(then)](bool isFinished) {
            if (isFinished) {
                then();
            }
        });
    } else if (answer == FaceAnswer::Unknown) {
        ++refusals_;
        scan_->setState(FaceScanState::Failed, true, [rest](bool isFinished) {
            if (isFinished) {
                rest();
            }
        });
    } else {
        rest();
    }
}

void LockView::arrive(std::function<void()> then) {
    if (picture_) {
        picture_->play();
    }
    View::animate(
        passage,
        [this] { setAway(false); },
        [this, then = std::move(then)](bool) {
            desktop_->setImage(nullptr);
            hasArrived_ = true;
            then();
        }
    );
}

void LockView::leave(std::function<void()> then) {
    desktop_->setHidden(true);
    if (island_) {
        setIslandOpen(false);
    }
    View::animate(passage, [this] { setAway(true); }, [then = std::move(then)](bool) { then(); });
}

void LockView::setDark(bool isDark, std::function<void()> then) {
    const AnimationOptions options(AnimationCurve::EaseInOut, 1, false, false, false, true);
    if (picture_ && !isDark) {
        picture_->play();
    }
    if (look_ && isDark) {
        hasLooked_ = false;
        if (std::exchange(isLooking_, false)) {
            look_(false);
            setIslandOpen(false);
        }
    } else {
        lookForFace(false);
    }
    View::animate(
        isDark ? dusk : dawn,
        0,
        options,
        [&] { dark_->setAlpha(isDark ? 1 : 0); },
        [this, isDark, then = std::move(then)](bool isFinished) {
            if (isFinished && isDark && picture_) {
                picture_->pause();
            }
            if (isFinished && then) {
                then();
            }
        }
    );
}

void LockView::setBattery(const BatteryState &state) {
    battery_->setHidden(!state.isPresent);
    battery_->setLevel(state.level, state.isPluggedIn, state.mode == "power-saver");
    charge_->setHidden(!state.isPresent);
    charge_->setText(std::to_string(std::lround(state.level * 100)) + "%");
    setNeedsLayout();
}

void LockView::setNetwork(const NetworkState &state) {
    const auto joined = std::ranges::find(state.networks, true, &WiFiNetwork::isJoined);
    wifi_->setHidden(!state.isPresent);
    wifi_->setOn(state.isOn);
    wifi_->setStrength(joined != state.networks.end() ? joined->strength : 0);
    setNeedsLayout();
}

void LockView::setAsking(bool isAsking) {
    if (isAsking_ == isAsking) {
        return;
    }
    isAsking_ = isAsking;
    View::animate(fade, [this] {
        panel_->setAlpha(isAsking_ ? 1 : 0);
        hint_->setAlpha(isAsking_ ? 0 : hintAlpha);
    });
}

void LockView::press(const KeyEvent &event) {
    message_->setText(event.modifiers & CapsLock ? tr("Caps Lock is on") : "");
    if (event.key == Key::Escape) {
        field_->setText("");
    }
    setAsking(event.key != Key::Escape);
    lookForFace(event.key == Key::Return && field_->text().empty());
}

void LockView::tapped(TapGestureRecognizer &gesture) {
    if (gesture.state() == GestureState::Ended && field_->isEnabled()) {
        field_->becomeFirstResponder();
        setAsking(true);
        lookForFace(true);
    }
}

void LockView::enter() {
    // shortcut: a user without a password cannot unlock it; let an empty one through if there is ever one.
    if (const std::string password = field_->text(); !password.empty()) {
        setChecking(true);
        entered_(password);
    }
}

void LockView::setChecking(bool isChecking) {
    field_->setEnabled(!isChecking);
    field_->setRightView(isChecking ? activity_ : nullptr);
    isChecking ? activity_->startAnimating() : activity_->stopAnimating();
}

void LockView::refuse(const std::string &message) {
    setChecking(false);
    field_->setText("");
    field_->becomeFirstResponder();
    const bool isStill = traitCollection().accessibilityReduceMotion;
    message_->setText(message.empty() && isStill ? tr("Wrong Password") : message);
    if (!isStill) {
        shake_->trigger();
    }
}

} // namespace dewmorph
