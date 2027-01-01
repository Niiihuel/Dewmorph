//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Interactions/FindInteraction/FindInteraction.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>

namespace morphglass {
class Control;
class ImageView;
class Label;
class TextField;
class TextView;
} // namespace morphglass

namespace dewmorph {

// What looks for a text and replaces it, under the title of the window as in the TextEdit of a Mac.
class FindBar final : public morphglass::View {
    public:
    static std::shared_ptr<FindBar>
    create(const std::shared_ptr<morphglass::TextView> &text, std::function<void()> changeHeight);

    // None while it is away.
    double height() const;

    bool isOpen() const {
        return isOpen_;
    }

    bool isReplacing() const {
        return isReplacing_;
    }

    void open(bool replaces);

    void close();

    void next(bool backwards);

    void replace(bool all);

    // The text is not the one that was searched.
    void textDidChange();

    const std::shared_ptr<morphglass::TextField> &field() const {
        return fields_[0];
    }

    const std::shared_ptr<morphglass::TextField> &replacement() const {
        return fields_[1];
    }

    protected:
    void layoutSubviews() override;

    private:
    class Field;

    FindBar() = default;

    std::shared_ptr<morphglass::Control>
    addButton(const char *title, const char *symbol, std::function<void()> act);

    void search();

    void update();

    std::shared_ptr<morphglass::TextView> text_;
    std::shared_ptr<morphglass::FindSession> session_;
    std::function<void()> changeHeight_;
    bool isOpen_ = false;
    bool isReplacing_ = false;
    std::array<std::shared_ptr<morphglass::TextField>, 2> fields_;
    std::shared_ptr<morphglass::Label> count_;
    std::shared_ptr<morphglass::Control> previous_;
    std::shared_ptr<morphglass::Control> next_;
    std::shared_ptr<morphglass::View> between_;
    std::shared_ptr<morphglass::Control> done_;
    std::shared_ptr<morphglass::Control> choice_;
    std::shared_ptr<morphglass::ImageView> mark_;
    std::shared_ptr<morphglass::Label> choiceName_;
    std::shared_ptr<morphglass::Control> replace_;
    std::shared_ptr<morphglass::Control> replaceAll_;
    std::shared_ptr<morphglass::View> line_;
};

} // namespace dewmorph
