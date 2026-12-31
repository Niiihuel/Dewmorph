//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/SignaturePad.h"
#include "Language/Language.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Canvas/Canvas.h"
#include "Morphglass/Views/Label/Label.h"
#include "Notifications/NotificationCard.h"
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Rect;
using lightmorph::Size;

// Measured on that of a Mac, in points.
constexpr Size padSize{360, 254};
constexpr double inset = 10;
constexpr double padRadius = 10;
constexpr double noteTop = 10;
constexpr double noteHeight = 18;
constexpr double buttonTop = 54;
constexpr double buttonHeight = 24;
constexpr double buttonGap = 8;

class Pad final : public View {
    public:
    static std::shared_ptr<Pad> create(std::function<void()> changed) {
        const auto pad = std::make_shared<Pad>();
        pad->changed_ = std::move(changed);
        pad->setBackgroundColor(Color::secondarySystemFill());
        pad->layer()->setCornerRadius(padRadius);
        pad->setClipsToBounds(true);
        pad->setAccessibilityLabel(tr("Signature"));
        pad->canvas_ = Canvas::create([self = pad.get()](GraphicsContext &context, Size size) {
            if (self->signature_.strokes.empty()) {
                context.draw(
                    AttributedString(
                        tr("Sign Here"),
                        {.font = Font::systemFont(13), .foregroundColor = Color::secondaryLabel()}
                    ),
                    lightmorph::Point{size.width / 2, size.height / 2}
                );
            }
            context.fill(outlineOf(self->signature_), Color::label());
        });
        pad->canvas_->setUserInteractionEnabled(false);
        pad->canvas_->setFrame({0, 0, padSize.width, padSize.height});
        pad->addSubview(pad->canvas_);
        return pad;
    }

    const Signature &signature() const {
        return signature_;
    }

    void clear() {
        signature_ = {};
        update();
    }

    void touchesBegan(const Touches &touches, const Event &) override {
        pen_ = {};
        signature_.strokes.emplace_back();
        add(*touches.front());
    }

    void touchesMoved(const Touches &touches, const Event &) override {
        if (!signature_.strokes.empty()) {
            add(*touches.front());
        }
    }

    private:
    void add(const Touch &touch) {
        const auto point = *touch.locationInView(weak_from_this().lock());
        auto &stroke = signature_.strokes.back();
        if (stroke.empty() || point.x != stroke.back().point.x || point.y != stroke.back().point.y) {
            stroke.push_back(pen_.move(point, touch.timestamp()));
            update();
        }
    }

    void update() {
        canvas_->setNeedsDisplay();
        changed_();
    }

    std::function<void()> changed_;
    std::shared_ptr<Canvas> canvas_;
    Signature signature_;
    Pen pen_;
};

} // namespace

std::shared_ptr<ViewController>
makeSignaturePad(std::function<void(std::optional<Signature> signature)> finished) {
    const auto controller = std::make_shared<ViewController>();
    const auto &view = controller->view();
    view->setBackgroundColor(Color::clear());
    const double width = padSize.width + 2 * inset;
    const double buttons = inset + padSize.height + buttonTop;
    controller->setPreferredContentSize({width, buttons + buttonHeight + inset});

    const auto addButton = [&](const char *title, std::function<void()> act) {
        const auto button = makeCapsule(title, buttonHeight / 2, Color::secondarySystemFill());
        button->addAction([act = std::move(act)](const auto &) { act(); }, ControlEvent::TouchUpInside);
        const double wide = std::ceil(button->sizeThatFits({width, buttonHeight}).width) + inset;
        button->setBounds({0, 0, wide, buttonHeight});
        view->addSubview(button);
        return button;
    };
    const auto tell = std::make_shared<std::function<void()>>();
    const auto pad = Pad::create([tell] { (*tell)(); });
    pad->setFrame({inset, inset, padSize.width, padSize.height});
    view->addSubview(pad);
    const auto clear = addButton(tr("Clear"), [weak = std::weak_ptr(pad)] { weak.lock()->clear(); });
    const auto done =
        addButton(tr("Done"), [weak = std::weak_ptr(pad), finished] { finished(weak.lock()->signature()); });
    const auto cancel = addButton(tr("Cancel"), [finished] { finished({}); });
    const auto place = [&](const std::shared_ptr<Button> &button, double left) {
        const Size size = button->bounds().size;
        button->setFrame({left, buttons, size.width, size.height});
        return size.width;
    };
    place(clear, inset);
    const double end = width - inset - place(done, 0);
    place(done, end);
    place(cancel, end - buttonGap - cancel->bounds().size.width);
    *tell = [clear = std::weak_ptr(clear), done = std::weak_ptr(done), pad = std::weak_ptr(pad)] {
        const auto own = pad.lock();
        for (const auto &button : {clear.lock(), done.lock()}) {
            if (own && button) {
                button->setEnabled(!own->signature().strokes.empty());
            }
        }
    };
    (*tell)();

    const auto note = std::make_shared<Label>();
    note->setText(tr("Sign your name with the pointer."));
    note->setFont(Font::systemFont(13));
    note->setTextColor(Color::secondaryLabel());
    note->setTextAlignment(TextAlignment::Center);
    note->setFrame({inset, inset + padSize.height + noteTop, padSize.width, noteHeight});
    view->addSubview(note);
    return controller;
}

} // namespace dewmorph
