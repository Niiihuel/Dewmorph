//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Windows/PageStack.h"
#include "Morphglass/Application/Window.h"
#include "Windows/WindowFrame.h"

namespace dewmorph {
namespace {
using namespace morphglass;

// It fills it.
class PageController final : public ViewController {
    public:
    PageController(std::shared_ptr<View> content, std::shared_ptr<const double> head)
        : content_(std::move(content)), headHeight_(std::move(head)) {}

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        head_->setBackgroundColor(windowBar());
        view()->addSubview(head_);
        view()->addSubview(content_);
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        head_->setFrame({0, 0, view()->bounds().size.width, *headHeight_});
        // It may be somewhere else by now.
        if (content_->superview() == view()) {
            content_->setFrame(view()->bounds());
        }
    }

    private:
    const std::shared_ptr<View> content_;
    const std::shared_ptr<const double> headHeight_;
    const std::shared_ptr<View> head_ = std::make_shared<View>();
};

} // namespace

PageStack::PageStack(ViewController &owner, View &room) : state_(std::make_shared<State>()) {
    state_->pages = std::make_shared<NavigationController>();
    state_->pages->setNavigationBarHidden(true);
    owner.addChild(state_->pages);
    const auto &view = state_->pages->view();
    view->setBackgroundColor(Color::clear());
    // The one that leaves does not go over what is beside them.
    view->setClipsToBounds(true);
    view->setFrame(room.bounds());
    room.addSubview(view);
    state_->pages->didMoveToParent(std::static_pointer_cast<ViewController>(owner.shared_from_this()));
}

void PageStack::place(const lightmorph::Rect &frame) {
    state_->pages->view()->setFrame(frame);
}

void PageStack::setHead(double height) {
    if (std::exchange(*state_->head, height) != height) {
        if (const auto page = state_->pages->topViewController()) {
            page->view()->setNeedsLayout();
        }
    }
}

void PageStack::setHidden(bool isHidden) {
    state_->pages->view()->setHidden(isHidden);
}

void PageStack::show(const std::shared_ptr<View> &page, PageWay way) {
    show(std::make_shared<PageController>(page, state_->head), way);
}

void PageStack::show(const std::shared_ptr<ViewController> &page, PageWay way) {
    // Nothing of the other is seen through it.
    page->view()->setBackgroundColor(windowContent());
    show(state_, {page, way});
}

void PageStack::show(const std::shared_ptr<State> &state, Wanted wanted) {
    auto &pages = *state->pages;
    if (pages.isTransitioning()) {
        state->wanted = std::move(wanted);
        return;
    }
    const auto now = pages.topViewController();
    if (now == wanted.page) {
        return;
    }
    const auto window = pages.view()->window();
    const auto focused = window ? window->focusSystem().focusedView() : nullptr;
    const bool hadKeyboard = focused && focused->isDescendantOfView(pages.view());
    const bool isBack = wanted.way == PageWay::Back && now;
    if (isBack) {
        // The kit goes back to one that is under it.
        state->pages->setViewControllers({wanted.page, now});
    }
    state->pages->setViewControllers(
        {wanted.page}, wanted.way != PageWay::AtOnce, [weak = std::weak_ptr(state)](bool) {
            if (const auto state = weak.lock(); state && state->wanted) {
                show(state, *std::exchange(state->wanted, {}));
            }
        }
    );
    if (hadKeyboard && state->takeKeyboard) {
        state->takeKeyboard();
    }
}

} // namespace dewmorph
