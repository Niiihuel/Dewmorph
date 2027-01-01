//
//  Created by niihuel on 2027/1/1.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Windows/WindowButtons.h"
#include "Language/Language.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"

namespace dewmorph {
namespace {
using namespace morphglass;

// Of what takes a press, which is a little more than the light.
constexpr double side = 16;
constexpr double light = 14;
constexpr double step = 23;
constexpr double edgeWidth = 0.5;

struct Look {
    const char *name;
    const char *symbol;
    double symbolSize;
    // From the top of it to its foot, and what is around it.
    std::array<Color, 3> onLight;
    std::array<Color, 3> onDark;
    Color sign;
};

const Look &lookOf(WindowButtons::Kind kind) {
    static const std::array looks{
        Look{
            "Close",
            "xmark",
            7.5,
            {Color(1.0F, 0.435F, 0.392F), Color(0.945F, 0.525F, 0.49F), Color(0.78F, 0.1F, 0.08F, 0.55F)},
            {Color(0.976F, 0.34F, 0.29F), Color(0.94F, 0.41F, 0.375F), Color(1.0F, 0.68F, 0.65F, 0.6F)},
            Color(0.42F, 0.05F, 0.03F)
        },
        Look{
            "Minimize",
            "minus",
            8.5,
            {Color(0.984F, 0.729F, 0.161F), Color(0.996F, 0.83F, 0.27F), Color(0.72F, 0.4F, 0, 0.55F)},
            {Color(0.988F, 0.7F, 0), Color(0.996F, 0.8F, 0.16F), Color(1.0F, 0.95F, 0.4F, 0.6F)},
            Color(0.48F, 0.27F, 0)
        },
        Look{
            "Full Screen",
            "arrow.up.left.and.arrow.down.right",
            6.5,
            {Color(0.37F, 0.81F, 0.16F), Color(0.585F, 0.855F, 0.465F), Color(0.06F, 0.42F, 0.03F, 0.55F)},
            {Color(0.08F, 0.745F, 0.02F), Color(0.3F, 0.765F, 0.22F), Color(0.55F, 0.98F, 0.45F, 0.6F)},
            Color(0.03F, 0.33F, 0.01F)
        },
    };
    return looks[static_cast<size_t>(kind)];
}

Color either(const Color &onLight, const Color &onDark) {
    return Color::dynamic([onLight, onDark](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? onDark : onLight;
    });
}

} // namespace

class WindowButtons::Light final : public Control {
    public:
    void install(Kind kind, std::function<void()> action) {
        look_ = &lookOf(kind);
        setEnabled(action != nullptr);
        setAccessibilityLabel(tr(look_->name));
        edge_ = std::make_shared<View>();
        edge_->setUserInteractionEnabled(false);
        edge_->layer()->setCornerRadius(light / 2);
        addSubview(edge_);
        plate_ = GradientView::create(gradient(true));
        plate_->setUserInteractionEnabled(false);
        plate_->setClipsToBounds(true);
        plate_->layer()->setCornerRadius(light / 2 - edgeWidth);
        addSubview(plate_);
        sign_ = std::make_shared<ImageView>(Image::systemNamed(
            look_->symbol, ImageSymbolConfiguration::withPointSize(look_->symbolSize, ImageSymbolWeight::Bold)
        ));
        sign_->setContentGravity(lightmorph::ContentGravity::Center);
        sign_->setTintColor(look_->sign);
        addSubview(sign_);
        if (action) {
            addAction([action](const auto &) { action(); }, ControlEvent::TouchUpInside);
        }
    }

    void show(bool isColored, bool hasSign) {
        isColored_ = isColored && isEnabled();
        plate_->setGradient(gradient(isColored_));
        edge_->setBackgroundColor(
            isColored_ ? either(look_->onLight[2], look_->onDark[2])
                       : either(Color(0, 0, 0, 0.06F), Color(1, 1, 1, 0.08F))
        );
        sign_->setHidden(!hasSign || !isColored_);
    }

    protected:
    void layoutSubviews() override {
        Control::layoutSubviews();
        const double inset = (side - light) / 2;
        edge_->setFrame({inset, inset, light, light});
        plate_->setFrame(
            {inset + edgeWidth, inset + edgeWidth, light - 2 * edgeWidth, light - 2 * edgeWidth}
        );
        sign_->setFrame(edge_->frame());
    }

    void stateDidChange() override {
        Control::stateDidChange();
        if (plate_) {
            plate_->setAlpha(isHighlighted() ? 0.75 : 1);
        }
    }

    private:
    Gradient gradient(bool isColored) const {
        const Color gray = either(Color(0, 0, 0, 0.13F), Color(1, 1, 1, 0.2F));
        const auto part = [&](size_t index) {
            return isColored ? either(look_->onLight[index], look_->onDark[index]) : gray;
        };
        return Gradient::linear({{part(0), 0.1}, {part(1), 0.9}}, {0.5, 0}, {0.5, 1});
    }

    const Look *look_ = nullptr;
    bool isColored_ = true;
    std::shared_ptr<View> edge_;
    std::shared_ptr<GradientView> plate_;
    std::shared_ptr<ImageView> sign_;
};

std::shared_ptr<WindowButtons> WindowButtons::create(Handlers handlers, double margin) {
    std::shared_ptr<WindowButtons> buttons(new WindowButtons);
    const std::array actions{handlers.close, handlers.minimize, handlers.zoom};
    for (size_t index = 0; index < actions.size(); ++index) {
        const auto light = std::make_shared<Light>();
        light->install(static_cast<Kind>(index), actions[index]);
        light->setFrame({step * static_cast<double>(index), 0, side, side});
        buttons->addSubview(light);
        buttons->lights_[index] = light;
    }
    buttons->setFrame({margin, margin, 2 * step + side, side});
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(buttons, &WindowButtons::hovered);
    buttons->addGestureRecognizer(hover);
    buttons->update();
    return buttons;
}

std::shared_ptr<View> WindowButtons::button(Kind kind) const {
    return lights_[static_cast<size_t>(kind)];
}

void WindowButtons::setActive(bool isActive) {
    isActive_ = isActive;
    update();
}

void WindowButtons::hovered(HoverGestureRecognizer &gesture) {
    isHovered_ = gesture.state() != GestureState::Ended && gesture.state() != GestureState::Cancelled;
    update();
}

void WindowButtons::update() {
    for (const auto &light : lights_) {
        // The pointer brings the colors back to those of another window.
        light->show(isActive_ || isHovered_, isHovered_);
    }
}

} // namespace dewmorph
