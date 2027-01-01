//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Windows/TitleBar.h"
#include "Language/Language.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

// Those of a Mac, with the buttons of the window before it.
constexpr double start = 81;
constexpr double iconSide = 18;
constexpr double nameStart = 21;
constexpr double signWidth = 14;
constexpr double margin = 8;

std::shared_ptr<ImageView> makeSign(const char *name, double size, ImageSymbolWeight weight) {
    auto sign = std::make_shared<ImageView>(
        Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size, weight))
    );
    sign->setContentGravity(lightmorph::ContentGravity::Center);
    sign->setTintColor(Color::secondaryLabel());
    sign->setUserInteractionEnabled(false);
    return sign;
}

} // namespace

std::shared_ptr<TitleBar> TitleBar::create() {
    std::shared_ptr<TitleBar> bar(new TitleBar);
    bar->setBackgroundColor(windowBar());
    bar->button_ = std::make_shared<Button>();
    bar->button_->setShowsMenuAsPrimaryAction(true);
    bar->addSubview(bar->button_);
    bar->icon_ = makeSign("doc.fill", 12, ImageSymbolWeight::Regular);
    bar->button_->addSubview(bar->icon_);
    bar->title_ = std::make_shared<Label>();
    bar->title_->setFont(Font::systemFont(13, FontWeight::Semibold));
    bar->title_->setTextColor(windowTitle());
    bar->title_->setLineBreakMode(LineBreakMode::TruncatingMiddle);
    bar->title_->setUserInteractionEnabled(false);
    bar->button_->addSubview(bar->title_);
    bar->sign_ = makeSign("chevron.down", 8, ImageSymbolWeight::Semibold);
    bar->button_->addSubview(bar->sign_);
    bar->line_ = std::make_shared<View>();
    bar->line_->setBackgroundColor(windowLine());
    bar->addSubview(bar->line_);
    return bar;
}

void TitleBar::setTitle(const std::string &title) {
    title_->setText(title);
    button_->setAccessibilityLabel(title);
    setNeedsLayout();
}

void TitleBar::setMenu(std::shared_ptr<Menu> menu) {
    button_->setMenu(std::move(menu));
}

void TitleBar::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double room = std::max(0.0, size.width - start - nameStart - signWidth - margin);
    const double text = std::min(room, std::ceil(title_->sizeThatFits({}).width));
    button_->setFrame({start, 0, nameStart + text + signWidth, size.height});
    icon_->setFrame({0, (size.height - iconSide) / 2, iconSide, iconSide});
    title_->setFrame({nameStart, 0, text, size.height});
    sign_->setFrame({nameStart + text, 1, signWidth, size.height});
    line_->setFrame({0, size.height - 0.5, size.width, 0.5});
}

} // namespace dewmorph
