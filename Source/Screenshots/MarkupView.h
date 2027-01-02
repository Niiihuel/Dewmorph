//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Screenshots/Annotations.h"
#include "Screenshots/MarkupTools.h"
#include "Windows/PointerImage.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class Button;
class Canvas;
class HoverGestureRecognizer;
class TextField;
class ViewController;
} // namespace morphglass

namespace dewmorph {

// A screenshot to draw on, as what a Mac opens from the thumbnail of one, which fills a window: the picture
// under a bar with the tools, which take more rows where there is no room for them in one. A line by hand,
// a highlighter, arrows and shapes, a loupe, texts, signatures, turns and a crop. A shape goes from where a
// drag begins to where it ends, a text comes in the middle, and all that is drawn can be chosen, moved, made
// larger and changed.
class MarkupView final : public morphglass::View {
    public:
    struct Handlers {
        std::function<void(Pointer pointer)> point;
        // Each of these three closes the window.
        std::function<void(Markup markup)> done;
        std::function<void()> remove;
        std::function<void()> close;
        // Whether something is drawn, each time that it is looked at.
        std::function<void(bool isEdited)> change;
        std::function<void(Markup markup, Sharing sharing)> share;
        // Whether something here sends mail.
        std::function<bool()> canMail;
        std::function<std::vector<Signature>()> signatures;
        std::function<void(const std::vector<Signature> &signatures)> keepSignatures;
        // What the bar begins with, and each time that it has something else.
        std::function<MarkupTools()> tools;
        std::function<void(const MarkupTools &tools)> keepTools;
    };

    // Of the buttons of the window, in the middle of the bar.
    static constexpr double buttonsMargin = 14;

    // The least that the window can have.
    static constexpr lightmorph::Size smallest{440, 400};

    // The controller of a window, with one of these as its view and the keys for it.
    static std::shared_ptr<morphglass::ViewController>
    makeController(std::shared_ptr<const morphglass::Image> picture, Handlers handlers);

    // Of a window for a picture, on a screen of this size.
    static lightmorph::Size windowSize(lightmorph::Size picture, lightmorph::Size screen);

    // Whether the window is moved from there: from its bar, where there is no button.
    bool isGrip(lightmorph::Point point);

    // Ends the text that is written, lets go of what is chosen or, when nothing is drawn, leaves: what is
    // drawn is not lost with a key.
    void cancel();

    void finish();

    void undo();

    void redo();

    // What is chosen goes away.
    void removeChosen();

    const Markup &markup() const {
        return state_;
    }

    const std::vector<Annotation> &marks() const {
        return state_.marks;
    }

    const std::shared_ptr<morphglass::Canvas> &canvas() const {
        return canvas_;
    }

    void layoutSubviews() override;

    void touchesBegan(const morphglass::Touches &touches, const morphglass::Event &event) override;

    void touchesMoved(const morphglass::Touches &touches, const morphglass::Event &event) override;

    void touchesEnded(const morphglass::Touches &touches, const morphglass::Event &event) override;

    void touchesCancelled(const morphglass::Touches &touches, const morphglass::Event &event) override;

    private:
    // Draws around the origin, in the color of the tool.
    using Drawing = std::function<void(morphglass::GraphicsContext &context, const morphglass::Color &color)>;

    // Something to choose under a button of the bar.
    struct Choice {
        const char *label;
        bool isChosen;
        Drawing drawing;
        std::function<void()> choose;
    };

    // The panel for how letters look.
    class Formatter;

    MarkupView() = default;

    static std::shared_ptr<MarkupView> create(
        std::shared_ptr<const morphglass::Image> picture,
        const std::shared_ptr<morphglass::ViewController> &presenter,
        Handlers handlers
    );

    // A line by hand, and the shape that it was taken for.
    struct Guess {
        Annotation own;
        Annotation shape;
    };

    // One before each change.
    void commit(Markup next);

    // As the picture is turned now.
    void turnPicture();

    // With `isBlue`, the chosen one is a white drawing on blue.
    static std::shared_ptr<morphglass::Button>
    makeTool(const char *label, lightmorph::Rect frame, Drawing drawing, bool isBlue = false);

    // From under a button of the bar.
    void present(
        const std::shared_ptr<morphglass::ViewController> &menu,
        const std::shared_ptr<morphglass::View> &button
    );

    // It goes, and then this happens.
    void leaveMenu(std::function<void()> next);

    void openSignatures();

    void openPad();

    void openLetters();

    void openSharing();

    void insert(Signature signature);

    void turn(bool isRight);

    // What the frame has is all that there is.
    void cropNow();

    // What is seen of the picture.
    lightmorph::Rect part() const;

    // What has the handles: the frame of the crop, or the chosen mark.
    const Annotation *chosen() const;

    void addTools();

    // With its middle there.
    std::shared_ptr<morphglass::Button> add(const char *label, double middle, double width, Drawing drawing);

    void addKind(const char *label, Annotation::Kind kind, double middle, Drawing drawing);

    void openShapes();

    void openSizes();

    // Of the lines, or of what is inside of the shapes.
    void openColors(bool isFill);

    void open(
        const std::shared_ptr<morphglass::Button> &button, size_t columns, const std::vector<Choice> &choices
    );

    // None with the one that there is.
    void setKind(Annotation::Kind kind);

    void insertText();

    // The bar and the picture, with what is chosen and drawn now.
    void update();

    void layoutContent();

    // What the bar changes: the text that is written, what is chosen, or what the tool draws.
    Annotation::Kind current() const {
        return field_      ? Annotation::Kind::Text
               : selected_ ? state_.marks[*selected_].kind
                           : kind_.value_or(Annotation::Kind::Pen);
    }

    morphglass::Color &color() {
        return current() == Annotation::Kind::Highlight ? look_.highlight : look_.color;
    }

    bool isByHand() const {
        return kind_ == Annotation::Kind::Pen || kind_ == Annotation::Kind::Highlight;
    }

    // On the picture, for one on what shows it. The second one is never out of it.
    lightmorph::Point placeOf(lightmorph::Point point) const;

    lightmorph::Point pointOf(const morphglass::Touches &touches) const;

    // All the marks, with the one that is being drawn.
    std::vector<Annotation> shown() const;

    // Smaller than what can be held by its handles.
    bool isSmall(const Annotation &mark) const;

    // To choose between both, as long as one of them is the chosen mark.
    void show(Guess guess);

    // What is being moved goes to the near sides and middles of the rest, with a line there.
    void align();

    // What is being drawn is one of them from now on, and the chosen one.
    void keep();

    // The bar shows what it has.
    void select(std::optional<size_t> index);

    // With what the bar has now.
    void restyle();

    // The last one that is there, or around.
    std::optional<size_t> markAt(lightmorph::Point point) const;

    // Of the chosen one.
    std::optional<size_t> handleAt(lightmorph::Point point) const;

    void drawHandles(morphglass::GraphicsContext &context) const;

    // Of a line of the text.
    double textHeight() const;

    void write(lightmorph::Point corner, const std::string &text);

    // Whether a text was being written.
    bool endText();

    void hover(morphglass::HoverGestureRecognizer &gesture);

    std::shared_ptr<const morphglass::Image> original_;
    // It, with the turns that it has.
    std::shared_ptr<const morphglass::Image> picture_;
    int shownTurns_ = 0;
    std::weak_ptr<morphglass::ViewController> presenter_;
    Handlers handlers_;
    // The tools at the left, each group after its line, and how high the rows of them are.
    std::vector<std::shared_ptr<morphglass::View>> groups_;
    double top_ = 0;
    std::shared_ptr<morphglass::Canvas> canvas_;
    // Over it, and out of its sides.
    std::shared_ptr<morphglass::Canvas> handles_;
    // Points of the screen for each one of the picture.
    double zoom_ = 1;
    std::vector<std::shared_ptr<morphglass::Button>> tools_;
    std::vector<std::pair<Annotation::Kind, std::shared_ptr<morphglass::Button>>> kinds_;
    // Those with a menu: the shapes, how thick lines are, their color and that of what is in them.
    std::shared_ptr<morphglass::Button> shapes_;
    std::shared_ptr<morphglass::Button> sizes_;
    std::shared_ptr<morphglass::Button> line_;
    std::shared_ptr<morphglass::Button> inside_;
    std::shared_ptr<morphglass::Button> sign_;
    std::shared_ptr<morphglass::Button> letters_;
    std::shared_ptr<morphglass::Button> undo_;
    // Those at the end of the bar, from the last one on.
    std::shared_ptr<morphglass::Button> finish_;
    std::shared_ptr<morphglass::Button> cropNow_;
    std::shared_ptr<morphglass::Button> revert_;
    std::shared_ptr<morphglass::Button> share_;
    std::shared_ptr<morphglass::Button> remove_;
    std::weak_ptr<morphglass::ViewController> menu_;

    // What a drag draws: by hand, a crop, or one shape. With none it moves what is there.
    std::optional<Annotation::Kind> kind_;
    MarkupTools look_;
    MarkupTools kept_;
    std::shared_ptr<Formatter> formatter_;

    Markup state_;
    std::vector<Markup> past_;
    std::vector<Markup> future_;
    // Of the crop, while its tool is on, and as it was when it was pressed.
    std::optional<Annotation> frame_;
    std::optional<Annotation> held_;
    // What is being drawn or moved, and which of the marks it stands for, if it does for any. Without the
    // first one, that is being written again.
    std::optional<Annotation> drawn_;
    std::optional<size_t> place_;
    std::optional<size_t> selected_;
    // What a drag holds: a handle of the chosen one or, without it, all of it. Where it began, whether it
    // moved, and whether it was chosen from before.
    std::optional<size_t> handle_;
    lightmorph::Point grip_{};
    bool isMoved_ = false;
    bool isAgain_ = false;
    // The two ends of each one.
    std::vector<std::pair<lightmorph::Point, lightmorph::Point>> guides_;
    std::optional<Guess> guess_;
    std::shared_ptr<morphglass::View> guessPanel_;
    std::shared_ptr<morphglass::Button> guessOwn_;
    std::shared_ptr<morphglass::Button> guessShape_;
    std::shared_ptr<morphglass::TextField> field_;
    lightmorph::Point fieldPoint_{};
    int fieldTurns_ = 0;
};

} // namespace dewmorph
