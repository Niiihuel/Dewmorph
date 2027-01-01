//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Island/NewsView.h"
#include "Island/ActivityView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr double inset = 22;
constexpr double pictureSide = 50;
constexpr double symbolSide = 30;
constexpr double ringSide = 38;
constexpr double resultSide = 48;
constexpr double gap = 14;
constexpr double lineSize = 13;
constexpr double titleSize = 16;
constexpr double numberSize = 12;

} // namespace

std::shared_ptr<NewsView> NewsView::create() {
    std::shared_ptr<NewsView> view(new NewsView());
    view->card_ = std::make_shared<View>();
    view->card_->setBounds({0, 0, size.width, size.height});
    const auto addPicture = [&] {
        const auto picture = std::make_shared<ImageView>();
        picture->setTintColor(Color::white());
        picture->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        view->card_->addSubview(picture);
        return picture;
    };
    const auto addLabel = [&](double size, FontWeight weight) {
        const auto label = std::make_shared<Label>();
        label->setFont(Font::systemFont(size, weight));
        label->setTextColor(Color::white());
        view->card_->addSubview(label);
        return label;
    };
    view->picture_ = addPicture();
    view->result_ = addPicture();
    view->result_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    view->result_->setClipsToBounds(true);
    view->result_->layer()->setCornerRadius(12);
    view->result_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    view->result_->setFrame(
        {size.width - inset + 6 - resultSide, (size.height - resultSide) / 2, resultSide, resultSide}
    );
    view->line_ = addLabel(lineSize, FontWeight::Medium);
    view->title_ = addLabel(titleSize, FontWeight::Semibold);
    view->number_ = addLabel(numberSize, FontWeight::Semibold);
    view->number_->setTextAlignment(TextAlignment::Center);
    view->number_->setFrame(
        {size.width - inset - ringSide, (size.height - ringSide) / 2, ringSide, ringSide}
    );
    view->holder_ = RevealView::create(view->card_);
    view->setUserInteractionEnabled(false);
    view->addSubview(view->holder_);
    return view;
}

void NewsView::setNews(News news) {
    news_ = std::move(news);
    const bool hasPicture = news_.picture || news_.symbol;
    const double side = news_.picture ? pictureSide : symbolSide;
    picture_->setHidden(!hasPicture);
    picture_->setImage(
        news_.picture  ? news_.picture
        : news_.symbol ? Image::systemNamed(news_.symbol)
                       : nullptr
    );
    picture_->setFrame({inset + (pictureSide - side) / 2, (size.height - side) / 2, side, side});
    result_->setHidden(!news_.result);
    result_->setImage(news_.result);
    line_->setText(news_.line);
    line_->setTextColor(news_.color.value_or(Color::white().withAlphaComponent(0.55F)));
    title_->setText(news_.title);
    if (ring_) {
        ring_->removeFromSuperview();
        ring_.reset();
    }
    number_->setHidden(!news_.part);
    if (news_.part) {
        ring_ =
            ActivityMark::create(ActivityKind::Install, ringSide, news_.color.value_or(Color::systemGreen()));
        ring_->setFrame(number_->frame());
        ring_->setPart(*news_.part);
        card_->addSubview(ring_);
        number_->setText(std::to_string(std::lround(*news_.part * 100)));
    }
    const double left = hasPicture ? inset + pictureSide + gap : inset + 4;
    const double right = news_.part || news_.result ? inset + resultSide + gap : inset;
    const double room = size.width - left - right;
    const double lineHeight = line_->sizeThatFits({room, 0}).height;
    const double titleHeight = title_->sizeThatFits({room, 0}).height;
    const double top = (size.height - lineHeight - titleHeight) / 2;
    line_->setFrame({left, top, room, lineHeight});
    title_->setFrame({left, top + lineHeight, room, titleHeight});
}

void NewsView::setRevealed(bool isRevealed) {
    holder_->setRevealed(isRevealed);
}

void NewsView::layoutSubviews() {
    View::layoutSubviews();
    holder_->setFrame(bounds());
    // It grows and shrinks with the island, from its top edge.
    const double scale = bounds().size.width / size.width;
    card_->setTransform(lightmorph::Transform3D::scale(scale, scale));
    card_->setBounds({0, 0, size.width, size.height});
    card_->setCenter({bounds().size.width / 2, size.height * scale / 2});
}

} // namespace dewmorph
