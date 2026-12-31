//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Viewer/SheetsView.h"
#include "Appearance/Accent.h"
#include "Language/Language.h"
#include "Morphglass/Events/Event.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Interactions/DragInteraction/DragInteraction.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include <algorithm>
#include <cmath>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Point;
using lightmorph::Rect;
using lightmorph::Size;

constexpr double gap = 14;
constexpr double leastZoom = 0.1;
constexpr double mostZoom = 10;
// 96 points of the screen for the 72 of an inch of paper.
constexpr double paperUnit = 96.0 / 72;
// How far the pointer goes for it not to be a press.
constexpr double slack = 3;

bool touches(const Rect &one, const Rect &other) {
    return one.origin.x < other.origin.x + other.size.width &&
           other.origin.x < one.origin.x + one.size.width &&
           one.origin.y < other.origin.y + other.size.height &&
           other.origin.y < one.origin.y + one.size.height;
}

} // namespace

// A pointer selects the text of a page, and moves a picture.
class SheetsView::Scroll final : public ScrollView {
    public:
    explicit Scroll(SheetsView &sheets) : sheets_(sheets) {}

    void touchesBegan(const Touches &touches, const Event &event) override {
        const auto point =
            touches.empty() ? std::nullopt : touches.front()->locationInView(shared_from_this());
        if (sheets_.isPicture_ || !point || touch_ ||
            (event.buttonMask() & EventButtonMask::Secondary) != EventButtonMask::None) {
            return;
        }
        touch_ = touches.front();
        start_ = *point;
        hasMoved_ = false;
        from_ = sheets_.spotAt(*point);
        if (from_ && touch_->tapCount() > 1) {
            hasMoved_ = true;
            sheets_.handlers_.select(*from_, *from_, Document::Unit::Word);
        } else {
            sheets_.setSelection({});
        }
    }

    void touchesMoved(const Touches &touches, const Event &) override {
        const auto point = isOf(touches) ? touch_->locationInView(shared_from_this()) : std::nullopt;
        if (!point || !from_ || touch_->tapCount() > 1 ||
            (!hasMoved_ && std::hypot(point->x - start_.x, point->y - start_.y) < slack)) {
            return;
        }
        hasMoved_ = true;
        if (const auto to = sheets_.spotAt(*point)) {
            sheets_.handlers_.select(*from_, *to, Document::Unit::Glyph);
        }
    }

    void touchesEnded(const Touches &touches, const Event &) override {
        if (isOf(touches)) {
            touch_.reset();
            if (from_ && !hasMoved_) {
                sheets_.handlers_.press(*from_);
            }
        }
    }

    void touchesCancelled(const Touches &touches, const Event &) override {
        if (isOf(touches)) {
            touch_.reset();
        }
    }

    private:
    bool isOf(const Touches &touches) const {
        return touch_ && std::ranges::find(touches, touch_) != touches.end();
    }

    SheetsView &sheets_;
    std::shared_ptr<Touch> touch_;
    Point start_;
    std::optional<Spot> from_;
    bool hasMoved_ = false;
};

// For a press to be one of a pointer: the kit's window makes it a finger's, which scrolls, where nothing is
// dragged.
class SheetsView::Pointer final : public DragInteractionDelegate {
    public:
    std::vector<DragItem> itemsForBeginningDrag(DragInteraction &, Point) override {
        return {};
    }

    std::shared_ptr<DragInteraction> interaction;
};

std::shared_ptr<SheetsView> SheetsView::create(Handlers handlers) {
    std::shared_ptr<SheetsView> sheets(new SheetsView);
    sheets->handlers_ = std::move(handlers);
    sheets->scroller_ = std::make_shared<Scroll>(*sheets);
    sheets->scroll_ = sheets->scroller_;
    sheets->content_ = std::make_shared<View>();
    sheets->scroll_->addSubview(sheets->content_);
    sheets->scroll_->setDelegate(sheets);
    sheets->scroll_->topEdgeEffect().setStyle(ScrollEdgeEffectStyle::Soft);
    sheets->addSubview(sheets->scroll_);
    sheets->pointer_ = std::make_shared<Pointer>();
    sheets->pointer_->interaction = std::make_shared<DragInteraction>(sheets->pointer_);
    sheets->scroll_->addInteraction(sheets->pointer_->interaction);
    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->setNumberOfTapsRequired(2);
    tap->addTarget(sheets, &SheetsView::doubleTapped);
    sheets->scroll_->addGestureRecognizer(tap);
    return sheets;
}

void SheetsView::doubleTapped(TapGestureRecognizer &gesture) {
    if (gesture.state() != GestureState::Ended || !isPicture_) {
        return;
    }
    if (isFitted_ && fitting() < 1) {
        setZoom(1);
    } else {
        fit();
    }
}

double SheetsView::density() const {
    return std::max(1.0, traitCollection().displayScale);
}

double SheetsView::unit() const {
    return isPicture_ ? 1 / density() : paperUnit;
}

Size SheetsView::room() const {
    const auto size = scroll_->bounds().size;
    const auto safe = scroll_->safeAreaInsets();
    const double around = isPicture_ ? 0 : 2 * gap;
    return {
        std::max(1.0, size.width - safe.left - safe.right - around),
        std::max(1.0, size.height - safe.top - safe.bottom)
    };
}

double SheetsView::fitting() const {
    Size most{1, 1};
    for (const Rect &frame : frames_) {
        most = {std::max(most.width, frame.size.width), std::max(most.height, frame.size.height)};
    }
    const double wide = room().width / most.width;
    return std::clamp(isPicture_ ? std::min({1.0, wide, room().height / most.height}) : wide, 0.01, mostZoom);
}

void SheetsView::show(std::vector<Size> pages, bool isPicture) {
    pages_ = std::move(pages);
    isPicture_ = isPicture;
    turns_ = 0;
    selection_.clear();
    found_.clear();
    pointer_->interaction->setEnabled(!isPicture);
    isFitted_ = true;
    arrange();
    scroll_->setContentOffset({0, -scroll_->adjustedContentInset().top_}, false);
    update();
}

void SheetsView::arrange() {
    for (auto &[page, sheet] : sheets_) {
        *sheet.isWanted = false;
        sheet.paper->removeFromSuperview();
    }
    sheets_.clear();
    frames_.clear();
    double width = 0;
    for (const Size &page : pages_) {
        width = std::max(width, turned(page, turns_).width * unit());
    }
    double top = 0;
    for (const Size &page : pages_) {
        const Size size = turned(page, turns_);
        const Size shown{size.width * unit(), size.height * unit()};
        top += frames_.empty() ? 0 : gap;
        frames_.push_back({(width - shown.width) / 2, top, shown.width, shown.height});
        top += shown.height;
    }
    // As it was first, for its size to be of that.
    scroll_->setMinimumZoomScale(std::min(1.0, leastZoom));
    scroll_->setMaximumZoomScale(mostZoom);
    scroll_->setZoomScale(1);
    content_->setFrame({0, 0, width, top});
    scroll_->setContentSize({width, top});
    fit(false);
}

double SheetsView::zoom() const {
    return scroll_->zoomScale();
}

void SheetsView::setZoom(double zoom, bool animated) {
    isFitted_ = false;
    scroll_->setZoomScale(zoom, animated);
    update();
}

void SheetsView::fit(bool animated) {
    const double fitted = fitting();
    scroll_->setMinimumZoomScale(std::min(fitted, leastZoom));
    scroll_->setZoomScale(fitted, animated);
    isFitted_ = true;
    center();
    update();
}

void SheetsView::turn() {
    const size_t now = page();
    turns_ = (turns_ + 1) % 4;
    arrange();
    go({now, {}}, false);
}

void SheetsView::center() {
    const auto size = scroll_->bounds().size;
    const auto safe = scroll_->safeAreaInsets();
    const auto content = scroll_->contentSize();
    const double x =
        std::max(isPicture_ ? 0.0 : gap, (size.width - safe.left - safe.right - content.width) / 2);
    const double y =
        std::max(isPicture_ ? 0.0 : gap / 2, (size.height - safe.top - safe.bottom - content.height) / 2);
    scroll_->setContentInset({y, x, y, x});
}

size_t SheetsView::page() const {
    const auto offset = scroll_->contentOffset();
    const double middle = (offset.y + scroll_->bounds().size.height / 2) / zoom();
    const auto after =
        std::ranges::find_if(frames_, [&](const Rect &frame) { return frame.origin.y > middle; }) -
        frames_.begin();
    return static_cast<size_t>(std::max<std::ptrdiff_t>(0, after - 1));
}

void SheetsView::go(Spot spot, bool animated) {
    if (spot.page >= frames_.size()) {
        return;
    }
    const Rect &frame = frames_[spot.page];
    const double down = turned(spot.point, pages_[spot.page], turns_).y * unit();
    const auto inset = scroll_->adjustedContentInset();
    const double most =
        std::max(-inset.top_, scroll_->contentSize().height + inset.bottom_ - scroll_->bounds().size.height);
    const double top = std::clamp((frame.origin.y + down) * zoom() - inset.top_, -inset.top_, most);
    scroll_->setContentOffset({scroll_->contentOffset().x, top}, animated);
    update();
}

void SheetsView::scroll(double screens) {
    const auto inset = scroll_->adjustedContentInset();
    const double most =
        std::max(-inset.top_, scroll_->contentSize().height + inset.bottom_ - scroll_->bounds().size.height);
    const auto offset = scroll_->contentOffset();
    scroll_->setContentOffset(
        {offset.x, std::clamp(offset.y + screens * room().height, -inset.top_, most)}, true
    );
}

std::shared_ptr<ImageView> SheetsView::sheet(size_t page) const {
    const auto found = sheets_.find(page);
    return found == sheets_.end() ? nullptr : found->second.picture;
}

void SheetsView::setPicture(std::shared_ptr<const Image> picture) {
    if (const auto shown = sheet(0)) {
        shown->setImage(std::move(picture));
    }
}

void SheetsView::update() {
    const auto size = scroll_->bounds().size;
    if (size.width <= 0 || size.height <= 0) {
        return;
    }
    const auto offset = scroll_->contentOffset();
    // Also what comes next, for it to be there by then.
    const double beyond = size.height / 2;
    const Rect seen{
        0, (offset.y - beyond) / zoom(), content_->bounds().size.width, (size.height + 2 * beyond) / zoom()
    };
    std::erase_if(sheets_, [&](auto &one) {
        if (touches(frames_[one.first], seen)) {
            return false;
        }
        *one.second.isWanted = false;
        one.second.paper->removeFromSuperview();
        return true;
    });
    // How many pixels there are for each point of the document.
    const double scale = unit() * zoom() * density();
    const auto first = std::ranges::find_if(frames_, [&](const Rect &frame) {
        return frame.origin.y + frame.size.height > seen.origin.y;
    });
    for (auto each = first; each != frames_.end() && each->origin.y < seen.origin.y + seen.size.height;
         ++each) {
        const auto page = static_cast<size_t>(each - frames_.begin());
        Sheet &sheet = sheets_[page];
        if (!sheet.paper) {
            sheet.isWanted = std::make_shared<std::atomic<bool>>(true);
            sheet.paper = std::make_shared<View>();
            sheet.paper->setFrame(*each);
            sheet.picture = std::make_shared<ImageView>();
            sheet.picture->setContentGravity(lightmorph::ContentGravity::Resize);
            sheet.picture->setFrame(sheet.paper->bounds());
            sheet.marks = std::make_shared<View>();
            sheet.marks->setFrame(sheet.paper->bounds());
            if (!isPicture_) {
                sheet.paper->setBackgroundColor(Color::white());
                sheet.paper->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
                sheet.paper->layer()->setShadowOpacity(0.18F);
                sheet.paper->layer()->setShadowRadius(4);
                sheet.paper->layer()->setShadowOffset({0, 1});
                sheet.paper->setAccessibilityLabel(tr("Page ") + std::to_string(page + 1));
            }
            sheet.paper->addSubview(sheet.picture);
            sheet.paper->addSubview(sheet.marks);
            View::performWithoutAnimation([&] { content_->addSubview(sheet.paper); });
            showMarks(page);
        }
        const bool isDrawn = sheet.asked > 0 && (isPicture_ || std::abs(sheet.asked / scale - 1) < 0.01);
        if (isZooming_ || isDrawn) {
            continue;
        }
        *std::exchange(sheet.isWanted, std::make_shared<std::atomic<bool>>(true)) = false;
        sheet.asked = scale;
        handlers_.draw(
            page,
            scale,
            turns_,
            sheet.isWanted,
            [weak = std::weak_ptr(sheet.picture),
             isWanted = sheet.isWanted](std::shared_ptr<const Image> image) {
                if (const auto picture = weak.lock(); picture && *isWanted && image) {
                    picture->setImage(std::move(image));
                }
            }
        );
    }
    if (const size_t now = page(); now != told_) {
        told_ = now;
        handlers_.move();
    }
}

void SheetsView::showMarks(size_t page) {
    const auto found = sheets_.find(page);
    if (found == sheets_.end()) {
        return;
    }
    const auto &marks = found->second.marks;
    while (!marks->subviews().empty()) {
        marks->subviews().back()->removeFromSuperview();
    }
    const auto add = [&](const Mark &mark, const Color &color, double radius) {
        if (mark.page != page) {
            return;
        }
        for (const Rect &place : mark.places) {
            const Rect shown = turned(place, pages_[page], turns_);
            const auto view = std::make_shared<View>();
            view->setBackgroundColor(color);
            view->layer()->setCornerRadius(radius);
            view->setFrame(
                {shown.origin.x * unit(),
                 shown.origin.y * unit(),
                 shown.size.width * unit(),
                 shown.size.height * unit()}
            );
            marks->addSubview(view);
        }
    };
    for (size_t index = 0; index < found_.size(); ++index) {
        add(found_[index], Color::systemYellow().withAlphaComponent(index == current_ ? 0.6 : 0.25), 2);
    }
    for (const Mark &mark : selection_) {
        add(mark, accentColor().withAlphaComponent(0.3), 0);
    }
}

void SheetsView::setSelection(std::vector<Mark> marks) {
    if (marks.empty() && selection_.empty()) {
        return;
    }
    selection_ = std::move(marks);
    for (const auto &[page, sheet] : sheets_) {
        showMarks(page);
    }
}

void SheetsView::setFound(std::vector<Mark> marks, size_t current) {
    found_ = std::move(marks);
    current_ = current;
    for (const auto &[page, sheet] : sheets_) {
        showMarks(page);
    }
}

std::optional<Spot> SheetsView::spotAt(Point point) const {
    if (frames_.empty()) {
        return std::nullopt;
    }
    const auto inside = scroll_->convertPointToView(point, content_);
    if (!inside) {
        return std::nullopt;
    }
    // Between two pages it is of the one above.
    const auto after =
        std::ranges::find_if(frames_, [&](const Rect &frame) { return frame.origin.y > inside->y; });
    const auto page = static_cast<size_t>(std::max<std::ptrdiff_t>(0, after - frames_.begin() - 1));
    const Rect &frame = frames_[page];
    const Size shown = turned(pages_[page], turns_);
    const Point place{
        std::clamp((inside->x - frame.origin.x) / unit(), 0.0, shown.width),
        std::clamp((inside->y - frame.origin.y) / unit(), 0.0, shown.height)
    };
    return Spot{page, turned(place, shown, (4 - turns_) % 4)};
}

std::shared_ptr<View> SheetsView::viewForZooming(ScrollView &) {
    return content_;
}

void SheetsView::scrollViewDidScroll(ScrollView &) {
    update();
}

void SheetsView::scrollViewDidZoom(ScrollView &) {
    center();
}

void SheetsView::scrollViewWillBeginZooming(ScrollView &, const std::shared_ptr<View> &) {
    isZooming_ = true;
    isFitted_ = false;
}

void SheetsView::scrollViewDidEndZooming(ScrollView &, const std::shared_ptr<View> &, double) {
    isZooming_ = false;
    update();
    handlers_.move();
}

void SheetsView::layoutSubviews() {
    View::layoutSubviews();
    scroll_->setFrame(bounds());
    const auto size = bounds().size;
    const double top = scroll_->safeAreaInsets().top;
    if (size == laidOut_ && top == laidOutTop_) {
        return;
    }
    laidOut_ = size;
    laidOutTop_ = top;
    if (isFitted_) {
        const bool isAtTop = scroll_->contentOffset().y <= 0;
        fit(false);
        if (isAtTop) {
            scroll_->setContentOffset(
                {scroll_->contentOffset().x, -scroll_->adjustedContentInset().top_}, false
            );
        }
    } else {
        center();
        update();
    }
}

} // namespace dewmorph
