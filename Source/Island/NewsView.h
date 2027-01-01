//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Island/RevealView.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Colors/Color.h"
#include <optional>
#include <string>

namespace morphglass {
class ImageView;
class Label;
} // namespace morphglass

namespace dewmorph {

class ActivityMark;

// Something that has just happened, with a picture: a device that is connected or that has little battery
// left, or a video that was kept.
struct News {
    // What it is of, for what is known later to take its place.
    std::string subject{};
    // Or the symbol, without one. With neither, the words begin at the edge.
    std::shared_ptr<const morphglass::Image> picture{};
    const char *symbol = nullptr;
    // Over the title, and smaller.
    std::string line{};
    std::string title{};
    std::optional<morphglass::Color> color{};
    // At the other end: a ring with its number, from 0 to 1, or another picture.
    std::optional<double> part{};
    std::shared_ptr<const morphglass::Image> result{};
};

// It fills the island, at the size that it has there, as a card.
class NewsView final : public morphglass::View {
    public:
    static constexpr lightmorph::Size size{326, 76};

    static std::shared_ptr<NewsView> create();

    void setNews(News news);

    const News &news() const {
        return news_;
    }

    void setRevealed(bool isRevealed);

    protected:
    void layoutSubviews() override;

    private:
    NewsView() = default;

    News news_;
    std::shared_ptr<RevealView> holder_;
    std::shared_ptr<morphglass::View> card_;
    std::shared_ptr<morphglass::ImageView> picture_;
    std::shared_ptr<morphglass::ImageView> result_;
    std::shared_ptr<morphglass::Label> line_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> number_;
    std::shared_ptr<ActivityMark> ring_;
};

} // namespace dewmorph
