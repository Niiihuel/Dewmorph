//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Authorization/AuthorizationView.h"
#include "Appearance/Accent.h"
#include "Language/Language.h"
#include "Morphglass/Interactions/KeyframeAnimator/KeyframeAnimator.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/FaceScanView/FaceScanView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ProgressView/ProgressView.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Notifications/NotificationCard.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr const char *screenGroup = "Authorization";
// Of the dialogs of a Mac, as the kit has them.
constexpr double width = 260;
constexpr double cornerRadius = 26;
constexpr double textInset = 22;
constexpr double margin = 12;
constexpr double buttonHeight = 28;
constexpr double buttonGap = 6;
constexpr double textSize = 13;
constexpr double top = 20;
constexpr double iconSide = 40;
constexpr double iconGap = 10;
constexpr double textGap = 6;
constexpr double fieldHeight = 28;
constexpr double fieldInset = 12;
constexpr double fieldGap = 14;
constexpr double ratingGap = 6;
constexpr double ratingHeight = 4;
constexpr double tallestText = 160;
// Of its size at first, and in how long it has all of it.
constexpr double smallScale = 0.9;
constexpr double growth = 0.23;
constexpr double fade = 0.15;
constexpr double shakeReach = 8;
constexpr double shakeStep = 0.07;

class Field final : public TextField {
    public:
    using TextField::setContentInsets;
};

std::shared_ptr<Label> makeText(const std::string &text, FontWeight weight, Color color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(textSize, weight));
    label->setTextColor(color);
    label->setTextAlignment(TextAlignment::Center);
    label->setNumberOfLines(0);
    label->setText(text);
    return label;
}

} // namespace

std::shared_ptr<AuthorizationView> AuthorizationView::create(
    const std::shared_ptr<const Image> &picture,
    const std::shared_ptr<View> &root,
    const AuthorizationRequest &request,
    Handlers handlers
) {
    std::shared_ptr<AuthorizationView> view(new AuthorizationView());
    auto *self = view.get();
    view->handlers_ = std::move(handlers);
    if (picture) {
        view->source_ = makeBackdrop(screenGroup, picture);
        root->insertSubview(view->source_, 0);
    }
    view->panel_ = makeGlass(picture ? std::optional<std::string>(screenGroup) : std::nullopt);
    view->panel_->setContinuousCornerRadius(cornerRadius);
    view->addSubview(view->panel_);
    const auto &content = view->panel_->contentView();

    const auto icon = std::make_shared<ImageView>(
        Image::systemNamed(request.symbol, ImageSymbolConfiguration::withPointSize(iconSide * 0.8))
    );
    icon->setTintColor(Color::label());
    icon->setContentGravity(lightmorph::ContentGravity::Center);
    view->icon_ = icon;
    if (request.looksForFace) {
        view->scan_ = FaceScanView::create();
        view->scan_->setTintColor(Color::label());
        view->scan_->setState(FaceScanState::Scanning);
        view->icon_ = view->scan_;
    }
    view->title_ = makeText(request.title, FontWeight::Bold, Color::label());
    view->message_ = makeText(request.message, FontWeight::Regular, Color::label());
    view->user_ = makeText(request.user, FontWeight::Medium, Color::secondaryLabel());
    for (const std::shared_ptr<View> &each :
         {view->icon_,
          std::static_pointer_cast<View>(view->title_),
          std::static_pointer_cast<View>(view->message_),
          std::static_pointer_cast<View>(view->user_)}) {
        content->addSubview(each);
    }

    view->different_ = request.different;
    view->takesEmpty_ = request.takesEmpty;
    const auto addField = [&](const std::string &prompt) {
        const auto field = std::make_shared<Field>();
        field->setContentInsets(fieldInset, fieldHeight);
        field->setSecureTextEntry(true);
        field->setBorderStyle(TextFieldBorderStyle::None);
        field->setFont(Font::systemFont(textSize));
        field->setPlaceholder(prompt);
        field->setBackgroundColor(Color::tertiarySystemFill());
        field->layer()->setCornerRadius(fieldHeight / 2);
        field->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        field->addAction([self](const auto &) { self->setChecking(false); }, ControlEvent::EditingChanged);
        content->addSubview(field);
        return field;
    };
    if (!request.prompt.empty()) {
        view->field_ = addField(request.prompt);
        if (!request.again.empty()) {
            view->again_ = addField(request.again);
            view->again_->addAction(
                [self](const auto &) { self->answer(); }, ControlEvent::EditingDidEndOnExit
            );
        }
        view->field_->addAction(
            [self](const auto &) {
                if (self->again_) {
                    self->again_->becomeFirstResponder();
                } else {
                    self->answer();
                }
            },
            ControlEvent::EditingDidEndOnExit
        );
        if (view->handlers_.rate) {
            view->rating_ = std::make_shared<ProgressView>();
            content->addSubview(view->rating_);
            view->field_->addAction(
                [self](const auto &) { self->showRating(); }, ControlEvent::EditingChanged
            );
        }
    }
    view->activity_ = std::make_shared<ActivityIndicatorView>();
    content->addSubview(view->activity_);

    view->cancel_ = makeCapsule(request.refuse, buttonHeight / 2, Color::tertiarySystemFill());
    view->cancel_->addAction([self](const auto &) { self->cancel(); }, ControlEvent::TouchUpInside);
    view->allow_ = makeCapsule(request.accept, buttonHeight / 2, accentColor());
    auto look = *view->allow_->configuration();
    look.foregroundColor = Color::white();
    view->allow_->setConfiguration(look);
    view->allow_->setEnabled(!view->field_ || view->takesEmpty_);
    view->cancel_->setHidden(request.refuse.empty());
    view->allow_->addAction([self](const auto &) { self->answer(); }, ControlEvent::TouchUpInside);
    content->addSubview(view->cancel_);
    content->addSubview(view->allow_);

    KeyframeTrack track;
    for (const double side : {-1.0, 1.0, -0.8, 0.8, -0.4, 0.0}) {
        track.cubic(side * shakeReach, shakeStep);
    }
    view->shake_ = KeyframeAnimator::create({track}, [](View &each, const std::vector<double> &values) {
        each.setTransform(lightmorph::Transform3D::translation(values[0], 0, 0));
    });
    view->panel_->addInteraction(view->shake_);
    view->setAlpha(0);
    return view;
}

AuthorizationView::~AuthorizationView() {
    if (source_) {
        source_->removeFromSuperview();
    }
}

void AuthorizationView::place() {
    double y = top;
    icon_->setFrame({(width - iconSide) / 2, y, iconSide, iconSide});
    y += iconSide + iconGap;
    for (const auto &label : {title_, message_, user_}) {
        if (label->text().empty()) {
            label->setFrame({});
            continue;
        }
        const double own = width - 2 * textInset;
        const double height =
            std::min(std::ceil(label->sizeThatFits({own, tallestText}).height), tallestText);
        label->setFrame({textInset, y, own, height});
        y += height + (label == message_ ? fieldGap : textGap);
    }
    if (field_) {
        field_->setFrame({margin, y, width - 2 * margin, fieldHeight});
        const double side = fieldHeight - fieldInset;
        activity_->setFrame({width - margin - fieldInset - side, y + (fieldHeight - side) / 2, side, side});
        y += fieldHeight;
        if (rating_) {
            const double inset = margin + fieldInset;
            rating_->setFrame({inset, y + ratingGap, width - 2 * inset, ratingHeight});
            y += ratingGap + ratingHeight;
        }
        if (again_) {
            again_->setFrame({margin, y + buttonGap, width - 2 * margin, fieldHeight});
            y += buttonGap + fieldHeight;
        }
        y += fieldGap;
    }
    // One over the other where they do not fit, as in a Mac.
    const double whole = width - 2 * margin;
    const double half = (whole - buttonGap) / 2;
    const bool isRow = !cancel_->isHidden() && cancel_->sizeThatFits({}).width <= half &&
                       allow_->sizeThatFits({}).width <= half;
    if (isRow) {
        cancel_->setFrame({margin, y, half, buttonHeight});
        allow_->setFrame({margin + half + buttonGap, y, half, buttonHeight});
    } else {
        allow_->setFrame({margin, y, whole, buttonHeight});
        if (!cancel_->isHidden()) {
            y += buttonHeight + buttonGap;
            cancel_->setFrame({margin, y, whole, buttonHeight});
        }
    }
    y += buttonHeight + margin;
    // A third of what is left over it, as a Mac.
    const auto room = bounds().size;
    panel_->setBounds({0, 0, width, y});
    panel_->setCenter({std::round(room.width / 2), std::round((room.height - y) / 3 + y / 2)});
}

void AuthorizationView::answer() {
    if (!field_) {
        handlers_.answer({});
        return;
    }
    const std::string password = field_->text();
    if ((password.empty() && !takesEmpty_) || !field_->isEnabled()) {
        return;
    }
    if (again_ && again_->text() != password) {
        retry(again_, different_);
        return;
    }
    setChecking(true);
    handlers_.answer(password);
}

void AuthorizationView::setChecking(bool isChecking) {
    field_->setEnabled(!isChecking);
    allow_->setEnabled(!isChecking && (takesEmpty_ || !field_->text().empty()));
    isChecking ? activity_->startAnimating() : activity_->stopAnimating();
}

void AuthorizationView::showRating() {
    const int rating = handlers_.rate(field_->text());
    rating_->setProgressTintColor(rating < 0 ? Color::systemRed() : accentColor());
    rating_->setProgress(static_cast<float>(std::abs(rating)) / 100, true);
}

void AuthorizationView::showFace(bool isKnown) {
    if (!scan_ || scan_->state() != FaceScanState::Scanning) {
        return;
    }
    isMarking_ = isKnown;
    if (isKnown) {
        scan_->setTintColor(Color::systemGreen());
        setChecking(false);
        field_->setEnabled(false);
        allow_->setEnabled(false);
    }
    scan_->setState(
        isKnown ? FaceScanState::Recognized : FaceScanState::Failed, true, [this, isKnown](bool isFinished) {
            if (isFinished && isKnown) {
                isMarking_ = false;
                if (const auto then = std::exchange(then_, nullptr)) {
                    then();
                }
            }
        }
    );
}

void AuthorizationView::whenShown(std::function<void()> then) {
    if (isMarking_) {
        then_ = std::move(then);
    } else {
        then();
    }
}

void AuthorizationView::refuse(const std::string &message) {
    retry(field_, message);
}

void AuthorizationView::retry(const std::shared_ptr<TextField> &field, const std::string &message) {
    if (field) {
        field->setText("");
        setChecking(false);
        field->becomeFirstResponder();
    }
    const bool isStill = traitCollection().accessibilityReduceMotion;
    if (!message.empty() || isStill) {
        user_->setText(message.empty() ? tr("Wrong Password") : message);
        place();
    }
    if (!isStill) {
        shake_->trigger();
    }
}

void AuthorizationView::enter(lightmorph::Size room) {
    setFrame({0, 0, room.width, room.height});
    View::performWithoutAnimation([this] { place(); });
    if (isIn_) {
        return;
    }
    isIn_ = true;
    if (field_) {
        field_->becomeFirstResponder();
    }
    View::animate(fade, [this] { setAlpha(1); });
    if (!traitCollection().accessibilityReduceMotion) {
        panel_->setTransform(lightmorph::Transform3D::scale(smallScale, smallScale, 1));
        animateCards(*this, [this] { panel_->setTransform(lightmorph::Transform3D::identity); }, {}, growth);
    }
}

void AuthorizationView::leave(std::function<void()> completion) {
    isIn_ = false;
    setUserInteractionEnabled(false);
    for (const auto &field : {field_, again_}) {
        if (field) {
            field->resignFirstResponder();
        }
    }
    View::animate(
        fade, [this] { setAlpha(0); }, [completion = std::move(completion)](bool) { completion(); }
    );
}

void AuthorizationView::cancel() {
    const auto cancel = handlers_.cancel;
    cancel();
}

} // namespace dewmorph
