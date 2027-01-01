//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace morphglass {
class CollectionView;
class CollectionViewFlowLayout;
class CollectionViewCell;
class ScrollView;
} // namespace morphglass

namespace dewmorph {

// The pages of a document, or the pictures of a folder, small and one under another.
class ThumbnailsView final : public morphglass::View {
    public:
    // Of each one, and how high it is for that at most.
    static constexpr double side = 144;
    static constexpr double mostShare = 2;

    struct Handlers {
        std::function<void(size_t index, std::function<void(std::shared_ptr<const morphglass::Image>)> done)>
            draw;
        std::function<std::string(size_t index)> name;
        std::function<void(size_t index)> open;
    };

    static std::shared_ptr<ThumbnailsView> create(Handlers handlers);

    // Others.
    void setCount(size_t count, double share);

    void select(size_t index);

    std::shared_ptr<morphglass::ScrollView> scroll() const;

    std::shared_ptr<morphglass::View> cell(size_t index) const;

    protected:
    void layoutSubviews() override;

    private:
    class Cell;
    class Content;

    ThumbnailsView() = default;

    Handlers handlers_;
    size_t count_ = 0;
    size_t selected_ = 0;
    // Answers for those before may still come.
    size_t turn_ = 0;
    std::map<size_t, std::shared_ptr<const morphglass::Image>> pictures_;
    std::shared_ptr<morphglass::CollectionViewFlowLayout> layout_;
    std::shared_ptr<morphglass::CollectionView> list_;
    std::shared_ptr<Content> content_;
};

} // namespace dewmorph
