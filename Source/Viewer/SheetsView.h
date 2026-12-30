//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Viewer/Document.h"
#include <atomic>
#include <map>

namespace morphglass {
class ImageView;
class TapGestureRecognizer;
} // namespace morphglass

namespace dewmorph {

// The pages of a document one under another, or a picture, as large as one wants. Only what is seen is drawn.
class SheetsView final : public morphglass::View, public morphglass::ScrollViewDelegate {
    public:
    struct Handlers {
        // With as many pixels for each point, unless it is not wanted any more by then.
        std::function<void(
            size_t page,
            double scale,
            int turns,
            std::shared_ptr<std::atomic<bool>> isWanted,
            std::function<void(std::shared_ptr<const morphglass::Image>)> done
        )>
            draw;
        // The pointer went from one place to the other over the text.
        std::function<void(Spot from, Spot to, Document::Unit unit)> select;
        std::function<void(Spot spot)> press;
        // Another page is in the middle, or it is larger or smaller.
        std::function<void()> move;
    };

    static std::shared_ptr<SheetsView> create(Handlers handlers);

    // Another document, seen from its beginning and as large as it fits.
    void show(std::vector<lightmorph::Size> pages, bool isPicture);

    // Of a picture that moves.
    void setPicture(std::shared_ptr<const morphglass::Image> picture);

    // To the right, once more.
    void turn();

    int turns() const {
        return turns_;
    }

    // 1 is its own size: a pixel of the picture for each one of the screen, or a page as on paper.
    double zoom() const;

    void setZoom(double zoom, bool animated = true);

    // Whole for a picture, and as wide as the window for a page. It stays so while the window changes.
    void fit(bool animated = true);

    // The one in the middle.
    size_t page() const;

    void go(Spot spot, bool animated = true);

    // As far as is seen, or a part of it.
    void scroll(double screens);

    void setSelection(std::vector<Mark> marks);

    // What was found, and which one of them is the one of now.
    void setFound(std::vector<Mark> marks, size_t current);

    const std::shared_ptr<morphglass::ScrollView> &scroll() const {
        return scroll_;
    }

    // Null when it is not seen.
    std::shared_ptr<morphglass::ImageView> sheet(size_t page) const;

    std::shared_ptr<morphglass::View> viewForZooming(morphglass::ScrollView &) override;

    void scrollViewDidScroll(morphglass::ScrollView &) override;

    void scrollViewDidZoom(morphglass::ScrollView &) override;

    void scrollViewWillBeginZooming(
        morphglass::ScrollView &, const std::shared_ptr<morphglass::View> &
    ) override;

    void scrollViewDidEndZooming(
        morphglass::ScrollView &, const std::shared_ptr<morphglass::View> &, double scale
    ) override;

    protected:
    void layoutSubviews() override;

    private:
    class Scroll;
    class Pointer;

    struct Sheet {
        std::shared_ptr<morphglass::View> paper;
        std::shared_ptr<morphglass::ImageView> picture;
        std::shared_ptr<morphglass::View> marks;
        double asked = 0;
        std::shared_ptr<std::atomic<bool>> isWanted;
    };

    SheetsView() = default;

    // A picture is seen whole, or with its own pixels.
    void doubleTapped(morphglass::TapGestureRecognizer &gesture);

    // The size of its own of a point of a document, in points of the screen.
    double unit() const;

    double density() const;

    lightmorph::Size room() const;

    double fitting() const;

    void arrange();

    void center();

    // Draws what comes to be seen, and lets go of what is not.
    void update();

    void showMarks(size_t page);

    std::optional<Spot> spotAt(lightmorph::Point point) const;

    Handlers handlers_;
    std::vector<lightmorph::Size> pages_;
    std::vector<lightmorph::Rect> frames_;
    std::map<size_t, Sheet> sheets_;
    std::vector<Mark> selection_;
    std::vector<Mark> found_;
    size_t current_ = 0;
    bool isPicture_ = false;
    bool isFitted_ = true;
    bool isZooming_ = false;
    int turns_ = 0;
    size_t told_ = 0;
    lightmorph::Size laidOut_;
    double laidOutTop_ = 0;
    std::shared_ptr<Scroll> scroller_;
    std::shared_ptr<morphglass::ScrollView> scroll_;
    std::shared_ptr<morphglass::View> content_;
    std::shared_ptr<Pointer> pointer_;
};

} // namespace dewmorph
