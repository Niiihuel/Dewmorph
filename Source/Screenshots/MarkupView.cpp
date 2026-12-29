//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/MarkupView.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Controllers/TextFormattingViewController/TextFormattingViewController.h"
#include "Morphglass/Controllers/ActivityViewController/ActivityViewController.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Canvas/Canvas.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include "Notifications/NotificationCard.h"
#include "Screenshots/ShapeRecognizer.h"
#include "Screenshots/SignaturePad.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <ranges>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Path;
using lightmorph::Point;
using lightmorph::Rect;
using lightmorph::Size;
using lightmorph::path::Vec2;
using Kind = Annotation::Kind;

// Measured on what macOS opens from the thumbnail of a screenshot, in points.
constexpr double barHeight = 44;
constexpr double closeCenter = 26;
constexpr double firstTool = 76;
constexpr double pitch = 48;
// More, for one with an arrow at its side.
constexpr double arrowRoom = 8;
constexpr double lineHeight = 22.6;
// How much lower each row is than the one before it.
constexpr double rowHeight = 40;
constexpr Size toolSize{36, 32};
constexpr double toolRadius = 9;
constexpr double symbolSize = 15;
constexpr double iconLine = 1.4;

constexpr double margin = 10;
// With all the tools in a row.
constexpr double usualWidth = 1040;
// Of the screen, at most, when it opens.
constexpr double most = 0.86;
constexpr Size choiceSize{40, 36};
constexpr double menuInset = 10;
constexpr double menuGap = 6;
constexpr double menuRadius = 20;

constexpr float dim = 0.56F;
constexpr float offAlpha = 0.2F;
constexpr float chosenAlpha = 0.1F;

constexpr std::array<double, 4> weights{2, 4, 7, 12};
constexpr double textSize = 24;
constexpr double highlightWidth = 5;

// The handles, measured on the same: a blue disc in a white one. In points of the screen, as the rest here.
constexpr double handleRadius = 5.5;
constexpr double handleBorder = 1;
constexpr double handleReach = 9;
constexpr double markReach = 5;
// A smaller line by hand is not chosen when it ends: the next one of a letter would take its handles.
constexpr double leastChosen = 40;
// Of a shape that comes to the middle, and at most this part of the picture.
constexpr double shapePart = 0.5;
constexpr const char *emptyText = "Text";

// What asks whether a line by hand was a shape, measured on the same: under its tool.
constexpr Size guessSize{31, 105};
constexpr double guessGap = 6;
constexpr double guessRadius = 11;
constexpr double guessCell = 27;
constexpr double guessClose = 16;
constexpr double guessOwn = 57;
constexpr double guessShape = 89;
constexpr double guessDrawing = 18;
constexpr double guideReach = 5;

// Around the picture, for what its sides would cut from a handle.
constexpr double bleed = 8;
constexpr float outsideAlpha = 0.5F;
constexpr double loupeZoom = 2;
constexpr double signatureWidth = 200;
constexpr Size signatureRow{230, 52};
constexpr Size signatureDrawing{150, 34};
constexpr double removeRoom = 30;
constexpr double createHeight = 28;

// What is shorter is a press that does nothing.
constexpr double shortest = 3;

struct Named {
    const char *name;
    Color color;
};

// The same in both appearances, since they go to the picture.
const std::array<Named, 8> &palette() {
    const auto fixed = [](const Color &color) { return Color(color.components()); };
    static const std::array<Named, 8> colors{
        {{"Red", fixed(Color::systemRed())},
         {"Orange", fixed(Color::systemOrange())},
         {"Yellow", fixed(Color::systemYellow())},
         {"Green", fixed(Color::systemGreen())},
         {"Blue", fixed(Color::systemBlue())},
         {"Purple", fixed(Color::systemPurple())},
         {"Black", Color::black()},
         {"White", Color::white()}}
    };
    return colors;
}

// Nothing for what has no line.
double sizeOf(Kind kind, size_t weight) {
    return kind == Kind::Text || kind == Kind::Signature || kind == Kind::Loupe ? 0
           : kind == Kind::Highlight ? weights[weight] * highlightWidth
                                     : weights[weight];
}

Point middleOf(const Rect &box) {
    return {box.origin.x + box.size.width / 2, box.origin.y + box.size.height / 2};
}

std::vector<Point> cornersOf(const Rect &box) {
    return {box.origin, {box.origin.x + box.size.width, box.origin.y + box.size.height}};
}

// Those that go from where a drag begins to where it ends.
bool isShape(std::optional<Kind> kind) {
    return kind >= Kind::Arrow && kind <= Kind::Loupe;
}

bool hasInside(Kind kind) {
    return kind == Kind::Rectangle || kind == Kind::Oval;
}

bool contains(const Rect &box, Point point) {
    return point.x >= box.origin.x && point.y >= box.origin.y && point.x <= box.origin.x + box.size.width &&
           point.y <= box.origin.y + box.size.height;
}

Color gray(float alpha = dim) {
    return Color::label().withAlphaComponent(alpha);
}

StrokeStyle lineOf(double width) {
    return {
        .lineWidth = width,
        .lineCap = lightmorph::path::LineCap::Round,
        .lineJoin = lightmorph::path::LineJoin::Round
    };
}

void drawSymbol(
    GraphicsContext &context,
    const char *name,
    const Color &color,
    Point center = {},
    double size = symbolSize,
    ImageSymbolWeight weight = ImageSymbolWeight::Medium
) {
    const auto image = Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size, weight));
    context.draw(image->withTintColor(color), center);
}

auto symbol(const char *name) {
    return [name](GraphicsContext &context, const Color &color) { drawSymbol(context, name, color); };
}

// With the arrow of what opens a menu.
auto withArrow(auto drawing) {
    return [drawing](GraphicsContext &context, const Color &color) {
        auto own = context;
        own.translateBy(-arrowRoom / 2, 0);
        drawing(own, color);
        drawSymbol(context, "chevron.down", color, {14, 0}, 8, ImageSymbolWeight::Bold);
    };
}

// As it is on the picture.
auto sample(Kind kind, std::vector<Point> points) {
    return [mark = Annotation{.kind = kind, .points = std::move(points), .size = iconLine}](
               GraphicsContext &context, const Color &color
           ) {
        auto own = mark;
        own.color = color;
        draw({&own, 1}, nullptr, context);
    };
}

// As large as the drawings of the bar.
auto miniature(const Annotation &mark) {
    const Rect box = boxOf(mark);
    const double scale = guessDrawing / std::max(box.size.width, box.size.height);
    auto points = mark.points;
    for (Point &point : points) {
        point = {
            (point.x - box.origin.x - box.size.width / 2) * scale,
            (point.y - box.origin.y - box.size.height / 2) * scale
        };
    }
    return sample(mark.kind, std::move(points));
}

// As the button of a window with changes that are not kept.
void drawUnsaved(GraphicsContext &context, const Color &color) {
    Path disc = Path::ellipse({-symbolSize / 2, -symbolSize / 2, symbolSize, symbolSize});
    disc.appendPath(Path::ellipse({-2.4, -2.4, 4.8, 4.8}));
    context.fill(disc, color, lightmorph::path::FillRule::EvenOdd);
}

void drawShapes(GraphicsContext &context, const Color &color) {
    const Path square = Path::roundedRectangle({-3, -3, 11.2, 11.2}, 2.4);
    auto behind = context;
    Path outside = Path::rectangle({-12, -12, 24, 24});
    outside.appendPath(square);
    behind.clip(outside, lightmorph::path::FillRule::EvenOdd);
    behind.stroke(Path::ellipse({-8.2, -8.2, 13, 13}), color, lineOf(iconLine));
    context.stroke(square, color, lineOf(iconLine));
}

void drawText(GraphicsContext &context, const Color &color) {
    context.stroke(Path::roundedRectangle({-8.7, -6.5, 17.4, 13}, 2.5), color, lineOf(iconLine));
    context.draw(
        AttributedString(
            "A", {.font = Font::systemFont(9.5, FontWeight::Semibold), .foregroundColor = color}
        ),
        Point{}
    );
}

void drawCrop(GraphicsContext &context, const Color &color) {
    Path path;
    path.moveToPoint(Vec2(-4.5, -8));
    path.addLineToPoint(Vec2(-4.5, 4.5));
    path.addLineToPoint(Vec2(8, 4.5));
    path.moveToPoint(Vec2(-8, -4.5));
    path.addLineToPoint(Vec2(4.5, -4.5));
    path.addLineToPoint(Vec2(4.5, 8));
    context.stroke(path, color, lineOf(iconLine));
}

// A square, and an arrow that goes around its corner to the left.
void drawTurn(GraphicsContext &context, const Color &color) {
    context.stroke(Path::roundedRectangle({-7.5, -2.5, 11, 10}, 2), color, lineOf(iconLine));
    Path path;
    path.moveToPoint(Vec2(7.5, 2));
    path.addCurveToPoint(Vec2(0.5, -6.5), Vec2(7.5, -3), Vec2(5, -6.5));
    path.moveToPoint(Vec2(3, -9));
    path.addLineToPoint(Vec2(0.2, -6.5));
    path.addLineToPoint(Vec2(3, -4));
    context.stroke(path, color, lineOf(iconLine));
}

// A cross, a name and the line for it.
void drawSign(GraphicsContext &context, const Color &color) {
    Path path;
    path.moveToPoint(Vec2(-10, 1));
    path.addLineToPoint(Vec2(-7, 4));
    path.moveToPoint(Vec2(-7, 1));
    path.addLineToPoint(Vec2(-10, 4));
    path.moveToPoint(Vec2(-4.5, 3.5));
    path.addCurveToPoint(Vec2(0.5, -7.5), Vec2(1, 1), Vec2(3, -7));
    path.addCurveToPoint(Vec2(0, 4), Vec2(-3, -8), Vec2(-3.5, 3.5));
    path.addCurveToPoint(Vec2(4, -0.5), Vec2(2, 4), Vec2(2, -0.5));
    path.addCurveToPoint(Vec2(6, 3), Vec2(5.5, -0.5), Vec2(3.5, 3.5));
    path.addCurveToPoint(Vec2(10, 1.5), Vec2(7.5, 2.5), Vec2(8.5, 0.5));
    path.moveToPoint(Vec2(-10, 7.5));
    path.addLineToPoint(Vec2(10, 7.5));
    context.stroke(path, color, lineOf(iconLine * 0.85));
}

void drawLetters(GraphicsContext &context, const Color &color) {
    context.draw(
        AttributedString("Aa", {.font = Font::systemFont(15, FontWeight::Medium), .foregroundColor = color}),
        Point{}
    );
}

void drawWeights(GraphicsContext &context, const Color &color) {
    constexpr double width = 12.5;
    for (const auto &[top, height] : {std::pair(-6.0, 1.2), std::pair(-2.4, 2.4), std::pair(2.4, 3.8)}) {
        context.fill(Path::roundedRectangle({-width / 2, top, width, height}, 0.6), color);
    }
}

void drawHairline(GraphicsContext &context, const Path &path) {
    context.stroke(path, gray(0.3F), lineOf(0.8));
}

// Of the lines: a frame of their color.
void drawFrame(GraphicsContext &context, const Color &color) {
    context.stroke(Path::roundedRectangle({-5.6, -5.6, 11.2, 11.2}, 1.2), color, lineOf(4.4));
    drawHairline(context, Path::roundedRectangle({-7.8, -7.8, 15.6, 15.6}, 3.2));
    drawHairline(context, Path::roundedRectangle({-3.4, -3.4, 6.8, 6.8}, 0.6));
}

// Of what is in the shapes: a square of its color, or crossed when it has none.
void drawFill(GraphicsContext &context, const std::optional<Color> &color) {
    const Path square = Path::roundedRectangle({-7.8, -7.8, 15.6, 15.6}, 3.2);
    context.fill(square, color.value_or(Color::white()));
    if (!color) {
        Path line;
        line.moveToPoint(Vec2(-6.4, 6.4));
        line.addLineToPoint(Vec2(6.4, -6.4));
        context.stroke(line, Color::systemRed(), lineOf(1.6));
    }
    drawHairline(context, square);
}

// The same one with these, in the family that it has.
Font styled(const Font &font, bool isBold, bool isItalic) {
    const auto system = Font::systemFont(font.pointSize());
    const auto upright = font.familyName() == system.familyName()
                             ? system
                             : Font::ofFamily(font.familyName(), font.pointSize()).value_or(system);
    const auto result = upright.withWeight(isBold ? FontWeight::Bold : FontWeight::Medium);
    return isItalic ? result.withItalic() : result;
}

bool isBold(const Font &font) {
    return font.weight() >= FontWeight::Semibold;
}

// It knows whether Option was down when it was pressed.
class TurnButton final : public Button {
    public:
    bool isRight = false;

    void touchesBegan(const Touches &touches, const Event &event) override {
        isRight = (event.modifierFlags() & KeyModifierFlags::Alternate) != KeyModifierFlags::None;
        Button::touchesBegan(touches, event);
    }
};

} // namespace

class MarkupView::Formatter final : public TextFormattingViewControllerDelegate {
    public:
    explicit Formatter(MarkupView &view) : view_(view) {}

    void textFormattingViewControllerDidChange(
        TextFormattingViewController &, const TextFormattingChange &change
    ) override {
        using Change = TextFormattingChange::Kind;
        Font &font = view_.font_;
        switch (change.kind) {
            case Change::Bold:
                font = styled(font, std::get<bool>(change.value), font.isItalic());
                break;
            case Change::Italic:
                font = styled(font, isBold(font), std::get<bool>(change.value));
                break;
            case Change::Underline:
                view_.isUnderlined_ = std::get<bool>(change.value);
                break;
            case Change::Strikethrough:
                view_.isStruck_ = std::get<bool>(change.value);
                break;
            case Change::FontSize:
                font = font.withSize(std::get<double>(change.value));
                break;
            case Change::Font:
                font = std::get<Font>(change.value).withSize(font.pointSize());
                break;
            case Change::TextColor:
                view_.color_ = Color(std::get<Color>(change.value).components());
                break;
            default:
                return;
        }
        view_.restyle();
        view_.update();
    }

    private:
    MarkupView &view_;
};

std::shared_ptr<MarkupView> MarkupView::create(
    std::shared_ptr<const Image> picture, const std::shared_ptr<ViewController> &presenter, Handlers handlers
) {
    std::shared_ptr<MarkupView> view(new MarkupView());
    auto *self = view.get();
    view->original_ = picture;
    view->picture_ = std::move(picture);
    view->font_ = Font::systemFont(textSize, FontWeight::Medium);
    view->formatter_ = std::make_shared<Formatter>(*view);
    view->presenter_ = presenter;
    view->handlers_ = std::move(handlers);
    view->color_ = palette()[0].color;
    view->highlight_ = palette()[2].color;
    view->setBackgroundColor(Color::systemBackground());
    view->canvas_ = Canvas::create([self](GraphicsContext &context, Size) {
        const Rect part = self->part();
        const Size whole = self->picture_->size();
        context.scaleBy(self->zoom_, self->zoom_);
        context.translateBy(-part.origin.x, -part.origin.y);
        context.draw(self->picture_, Rect{0, 0, whole.width, whole.height});
        draw(self->shown(), self->picture_, context);
    });
    view->canvas_->setClipsToBounds(true);
    view->canvas_->setAccessibilityLabel("Screenshot");
    view->addSubview(view->canvas_);
    view->handles_ = Canvas::create([self](GraphicsContext &context, Size) { self->drawHandles(context); });
    view->handles_->setUserInteractionEnabled(false);
    view->addSubview(view->handles_);
    view->addTools();
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(view, &MarkupView::hover);
    view->addGestureRecognizer(hover);
    return view;
}

std::shared_ptr<ViewController>
MarkupView::makeController(std::shared_ptr<const Image> picture, Handlers handlers) {
    const auto controller = std::make_shared<ViewController>();
    const auto view = create(std::move(picture), controller, std::move(handlers));
    controller->setView(view);
    const auto addKey = [&](KeyCommand key, void (MarkupView::*act)()) {
        key.handler = [weak = std::weak_ptr(view), act] {
            if (const auto view = weak.lock()) {
                (view.get()->*act)();
            }
        };
        controller->addKeyCommand(std::move(key));
    };
    addKey({.key = Key::Escape, .modifiers = 0}, &MarkupView::cancel);
    addKey({.key = Key::Return, .modifiers = 0}, &MarkupView::finish);
    addKey({.key = Key::Delete, .modifiers = 0}, &MarkupView::removeChosen);
    addKey({.key = Key::ForwardDelete, .modifiers = 0}, &MarkupView::removeChosen);
    addKey({.input = "z", .modifiers = KeyCommand::Primary}, &MarkupView::undo);
    addKey({.input = "z", .modifiers = KeyCommand::Primary | InputModifier::Shift}, &MarkupView::redo);
    return controller;
}

Size MarkupView::windowSize(Size picture, Size screen) {
    const Size room{screen.width * most, screen.height * most};
    const double zoom = std::min(
        {1.0, (room.width - 2 * margin) / picture.width, (room.height - barHeight - margin) / picture.height}
    );
    return {
        std::round(std::min(std::max(picture.width * zoom + 2 * margin, usualWidth), room.width)),
        std::round(std::max(picture.height * zoom + barHeight + margin, smallest.height))
    };
}

std::shared_ptr<Button> MarkupView::makeTool(const char *label, Rect frame, Drawing drawing, bool isBlue) {
    const auto button = std::make_shared<TurnButton>();
    ButtonConfiguration configuration;
    configuration.cornerRadius = toolRadius;
    button->setConfiguration(configuration);
    button->setAccessibilityLabel(label);
    button->setFrame(frame);
    const auto icon = Canvas::create([isBlue,
                                      drawing = std::move(drawing),
                                      weak = std::weak_ptr(button)](GraphicsContext &context, Size size) {
        if (const auto button = weak.lock()) {
            context.translateBy(size.width / 2, size.height / 2);
            drawing(
                context,
                !button->isEnabled()   ? gray(offAlpha)
                : button->isSelected() ? (isBlue ? Color::white() : Color::systemBlue())
                                       : gray()
            );
        }
    });
    icon->setUserInteractionEnabled(false);
    icon->setFrame(button->bounds());
    // It makes the background of the button now, and not over this one later.
    button->imageView();
    button->addSubview(icon);
    button->setConfigurationUpdateHandler(
        [isBlue, icon = std::weak_ptr(icon)](const std::shared_ptr<Button> &button) {
            auto configuration = *button->configuration();
            configuration.backgroundColor = isBlue && button->isSelected() ? Color::systemBlue()
                                            : button->isSelected() || button->isHighlighted()
                                                ? gray(chosenAlpha)
                                                : Color::clear();
            button->setConfiguration(configuration);
            if (const auto drawn = icon.lock()) {
                drawn->setNeedsDisplay();
            }
        }
    );
    return button;
}

std::shared_ptr<Button> MarkupView::add(const char *label, double middle, double width, Drawing drawing) {
    const auto button = makeTool(
        label,
        {middle - width / 2, (barHeight - toolSize.height) / 2, width, toolSize.height},
        std::move(drawing)
    );
    if (groups_.empty()) {
        addSubview(button);
    } else {
        const auto &group = groups_.back();
        const double start = group->frame().origin.x;
        button->setCenter({middle - start, barHeight / 2});
        group->addSubview(button);
        group->setFrame({start, 0, middle + width / 2 - start, barHeight});
    }
    tools_.push_back(button);
    return button;
}

void MarkupView::addKind(const char *label, Kind kind, double middle, Drawing drawing) {
    const auto button = add(label, middle, toolSize.width, std::move(drawing));
    button->addAction([this, kind](const auto &) { setKind(kind); }, ControlEvent::TouchUpInside);
    kinds_.emplace_back(kind, button);
}

void MarkupView::addTools() {
    const auto addGroup = [&](double x) {
        const auto group = std::make_shared<View>();
        group->setFrame({x, 0, 0, barHeight});
        addSubview(group);
        if (!groups_.empty()) {
            // Up to this one.
            const double start = groups_.back()->frame().origin.x;
            groups_.back()->setFrame({start, 0, x - start, barHeight});
        }
        groups_.push_back(group);
        const auto line = std::make_shared<View>();
        line->setBackgroundColor(Color::separator());
        line->setFrame({0, (barHeight - lineHeight) / 2, 1, lineHeight});
        group->addSubview(line);
    };
    // With the press, as the menus of the header.
    const auto addMenu = [&](const char *label, double middle, auto drawing, std::function<void()> open) {
        const auto button = add(label, middle, toolSize.width + 2 * arrowRoom, withArrow(std::move(drawing)));
        button->addAction([open = std::move(open)](const auto &) { open(); }, ControlEvent::TouchDown);
        return button;
    };
    add("Close",
        closeCenter,
        toolSize.width,
        [this](GraphicsContext &context, const Color &color) {
            (state_ == Markup{} ? Drawing(symbol("xmark.circle.fill"))
                                : Drawing(drawUnsaved))(context, color);
        })
        ->addAction(
            [close = handlers_.close](const auto &) {
                // It takes this away.
                const auto now = close;
                now();
            },
            ControlEvent::TouchUpInside
        );
    double middle = firstTool;
    addGroup(middle - toolSize.width / 2);
    addKind(
        "Sketch",
        Kind::Pen,
        middle,
        sample(
            Kind::Pen,
            {{-7.5, 2},
             {-4, -3},
             {2, -8.5},
             {-1, -1},
             {-5.5, 7.5},
             {1, 1},
             {6, -3.5},
             {2, 3},
             {1, 7},
             {4, 6},
             {7.5, 3}}
        )
    );
    middle += pitch + arrowRoom / 2;
    shapes_ = addMenu("Shapes", middle, drawShapes, [this] { openShapes(); });
    middle += pitch + arrowRoom / 2;
    add("Text", middle, toolSize.width, drawText)
        ->addAction([this](const auto &) { insertText(); }, ControlEvent::TouchUpInside);
    middle += pitch;
    addKind("Highlight", Kind::Highlight, middle, symbol("highlighter"));
    middle += pitch;
    middle += arrowRoom / 2;
    sign_ = addMenu("Sign", middle, drawSign, [this] { openSignatures(); });
    middle += pitch * 0.8;
    addGroup(middle);
    middle += pitch * 0.8;
    sizes_ = addMenu("Line Style", middle, drawWeights, [this] { openSizes(); });
    middle += pitch + arrowRoom;
    line_ = addMenu(
        "Border Color",
        middle,
        [this](GraphicsContext &context, const Color &) { drawFrame(context, color()); },
        [this] { openColors(false); }
    );
    middle += pitch + arrowRoom;
    inside_ = addMenu(
        "Fill Color",
        middle,
        [this](GraphicsContext &context, const Color &) { drawFill(context, fill_); },
        [this] { openColors(true); }
    );
    middle += pitch + arrowRoom;
    letters_ = addMenu("Text Style", middle, drawLetters, [this] { openLetters(); });
    middle += pitch * 0.8;
    addGroup(middle);
    middle += pitch * 0.6;
    const auto turner = add("Rotate Left", middle, toolSize.width, drawTurn);
    turner->addAction(
        [this](const std::shared_ptr<Control> &button) {
            turn(std::static_pointer_cast<TurnButton>(button)->isRight);
        },
        ControlEvent::TouchUpInside
    );
    middle += pitch;
    addKind("Crop", Kind::Crop, middle, drawCrop);
    middle += pitch * 0.6;
    addGroup(middle);
    middle += pitch * 0.6;
    undo_ = add("Undo", middle, toolSize.width, symbol("arrow.uturn.backward"));
    undo_->addAction([this](const auto &) { undo(); }, ControlEvent::TouchUpInside);

    const auto addAtRight = [&](const char *label, const char *name) {
        const auto button = makeTool(label, {0, 0, toolSize.width, toolSize.height}, symbol(name));
        addSubview(button);
        tools_.push_back(button);
        return button;
    };
    remove_ = addAtRight("Delete", "trash");
    remove_->addAction(
        [remove = handlers_.remove](const auto &) {
            const auto now = remove;
            now();
        },
        ControlEvent::TouchUpInside
    );
    share_ = addAtRight("Share", "square.and.arrow.up");
    share_->addAction([this](const auto &) { openSharing(); }, ControlEvent::TouchDown);
    cropNow_ = makeCapsule("Crop", toolRadius, Color::secondarySystemFill());
    cropNow_->setAccessibilityLabel("Crop to the Frame");
    cropNow_->addAction([this](const auto &) { cropNow(); }, ControlEvent::TouchUpInside);
    addSubview(cropNow_);
    revert_ = makeCapsule("Revert", toolRadius, Color::clear());
    revert_->addAction(
        [this](const auto &) {
            endText();
            selected_.reset();
            frame_.reset();
            kind_.reset();
            commit({});
            update();
        },
        ControlEvent::TouchUpInside
    );
    addSubview(revert_);
    finish_ = makeCapsule("Done", toolRadius, Color::systemBlue());
    auto look = *finish_->configuration();
    look.foregroundColor = Color::white();
    look.contentInsets = {0, 14, 0, 14};
    finish_->setConfiguration(look);
    finish_->addAction([this](const auto &) { finish(); }, ControlEvent::TouchUpInside);
    addSubview(finish_);
}

void MarkupView::openShapes() {
    std::vector<Choice> choices;
    const auto addShape = [&](const char *label, Kind kind, Drawing drawing) {
        choices.push_back({label, kind_ == kind, std::move(drawing), [this, kind] { setKind(kind); }});
    };
    addShape("Arrow", Kind::Arrow, sample(Kind::Arrow, {{-7, 7}, {7, -7}}));
    addShape("Line", Kind::Line, sample(Kind::Line, {{-7, 7}, {7, -7}}));
    addShape("Rectangle", Kind::Rectangle, sample(Kind::Rectangle, {{-8, -6}, {8, 6}}));
    addShape("Oval", Kind::Oval, sample(Kind::Oval, {{-8, -6}, {8, 6}}));
    addShape("Loupe", Kind::Loupe, symbol("magnifyingglass"));
    open(shapes_, choices.size(), choices);
}

void MarkupView::openSizes() {
    std::vector<Choice> choices;
    for (size_t index = 0; index < weights.size(); ++index) {
        static constexpr std::array<const char *, weights.size()> names{
            "Thin", "Medium", "Thick", "Thickest"
        };
        choices.push_back(
            {names[index],
             weight_ == index,
             [width = weights[index]](GraphicsContext &context, const Color &color) {
                 context.stroke(Path::ellipse({-0.01, -0.01, 0.02, 0.02}), color, lineOf(width + 2));
             },
             [this, index] { weight_ = index; }}
        );
    }
    open(sizes_, choices.size(), choices);
}

void MarkupView::openColors(bool isFill) {
    std::vector<Choice> choices;
    if (isFill) {
        choices.push_back(
            {"None",
             !fill_,
             [](GraphicsContext &context, const Color &) { drawFill(context, std::nullopt); },
             [this] { fill_.reset(); }}
        );
    }
    for (const auto &[name, tint] : palette()) {
        choices.push_back(
            {name,
             isFill ? fill_ == tint : color() == tint,
             [tint](GraphicsContext &context, const Color &) {
                 const Path disc = Path::ellipse({-9, -9, 18, 18});
                 context.fill(disc, tint);
                 drawHairline(context, disc);
             },
             [this, isFill, tint] { (isFill ? fill_.emplace() : color()) = tint; }}
        );
    }
    open(isFill ? inside_ : line_, isFill ? 3 : 4, choices);
}

void MarkupView::open(
    const std::shared_ptr<Button> &button, size_t columns, const std::vector<Choice> &choices
) {
    const auto menu = std::make_shared<ViewController>();
    const size_t rows = (choices.size() + columns - 1) / columns;
    menu->setPreferredContentSize(
        {2 * menuInset + choiceSize.width * static_cast<double>(columns),
         2 * menuInset + choiceSize.height * static_cast<double>(rows)}
    );
    menu->view()->setBackgroundColor(Color::clear());
    for (size_t index = 0; index < choices.size(); ++index) {
        const auto &choice = choices[index];
        const auto one = makeTool(
            choice.label,
            {menuInset + choiceSize.width * static_cast<double>(index % columns) + 1,
             menuInset + choiceSize.height * static_cast<double>(index / columns) + 1,
             choiceSize.width - 2,
             choiceSize.height - 2},
            choice.drawing
        );
        one->setSelected(choice.isChosen);
        one->addAction(
            [weak = weak_from_this(), choose = choice.choose](const auto &) {
                const auto self = std::static_pointer_cast<MarkupView>(weak.lock());
                if (const auto menu = self ? self->menu_.lock() : nullptr) {
                    self->menu_.reset();
                    menu->dismiss(true, {});
                    choose();
                    self->restyle();
                    self->update();
                }
            },
            ControlEvent::TouchUpInside
        );
        menu->view()->addSubview(one);
    }
    present(menu, button);
}

void MarkupView::present(const std::shared_ptr<ViewController> &menu, const std::shared_ptr<View> &button) {
    const auto presenter = presenter_.lock();
    if (!presenter || !menu_.expired()) {
        return;
    }
    menu->setModalPresentationStyle(PresentationStyle::Popover);
    const auto popover = menu->popoverPresentationController();
    const auto size = button->bounds().size;
    popover->setSourceView(button);
    popover->setSourceRect(Rect{0, -menuGap, size.width, size.height + 2 * menuGap});
    popover->setAdaptsToSheet(false);
    // Down from the bar.
    popover->setPermittedArrowDirections(PopoverArrowDirection::Up);
    popover->setCornerRadius(menuRadius);
    menu_ = menu;
    presenter->present(menu, true);
    handlers_.point(Pointer::Arrow);
}

void MarkupView::leaveMenu(std::function<void()> next) {
    if (const auto menu = menu_.lock()) {
        menu_.reset();
        menu->dismiss(true, [weak = weak_from_this(), next = std::move(next)](bool) {
            if (weak.lock()) {
                next();
            }
        });
    }
}

void MarkupView::openSignatures() {
    const auto signatures = handlers_.signatures();
    const auto menu = std::make_shared<ViewController>();
    const auto count = static_cast<double>(signatures.size());
    const double width = signatureRow.width + 2 * menuInset;
    const double top = menuInset + signatureRow.height * count + (signatures.empty() ? 0 : menuGap);
    menu->setPreferredContentSize({width, top + createHeight + menuInset});
    menu->view()->setBackgroundColor(Color::clear());
    for (size_t index = 0; index < signatures.size(); ++index) {
        const auto &signature = signatures[index];
        const Rect row{
            menuInset,
            menuInset + signatureRow.height * static_cast<double>(index),
            signatureRow.width,
            signatureRow.height
        };
        const auto one = makeTool("Signature", row, [signature](GraphicsContext &context, const Color &) {
            const Size size = boxOf(signature).size;
            const double scale =
                std::min(signatureDrawing.width / size.width, signatureDrawing.height / size.height);
            const Annotation mark{
                .kind = Kind::Signature,
                .points =
                    {{-size.width * scale / 2, -size.height * scale / 2},
                     {size.width * scale / 2, size.height * scale / 2}},
                .color = Color::label(),
                .signature = std::make_shared<const Signature>(signature)
            };
            draw({&mark, 1}, nullptr, context);
        });
        one->addAction(
            [this, signature](const auto &) {
                leaveMenu([] {});
                insert(signature);
            },
            ControlEvent::TouchUpInside
        );
        menu->view()->addSubview(one);
        const auto cross = makeTool(
            "Delete the Signature",
            {row.origin.x + row.size.width - removeRoom,
             row.origin.y + (row.size.height - removeRoom) / 2,
             removeRoom,
             removeRoom},
            symbol("xmark.circle.fill")
        );
        cross->addAction(
            [this, index](const auto &) {
                auto left = handlers_.signatures();
                if (index < left.size()) {
                    left.erase(left.begin() + static_cast<ptrdiff_t>(index));
                    handlers_.keepSignatures(left);
                }
                leaveMenu([this] { openSignatures(); });
            },
            ControlEvent::TouchUpInside
        );
        menu->view()->addSubview(cross);
    }
    const auto create = makeCapsule("Create Signature", createHeight / 2, Color::secondarySystemFill());
    const double wide =
        std::ceil(create->sizeThatFits({signatureRow.width, createHeight}).width) + 2 * menuInset;
    create->setFrame({(width - wide) / 2, top, wide, createHeight});
    create->addAction(
        [this](const auto &) { leaveMenu([this] { openPad(); }); }, ControlEvent::TouchUpInside
    );
    menu->view()->addSubview(create);
    present(menu, sign_);
}

void MarkupView::openPad() {
    present(
        makeSignaturePad([this](std::optional<Signature> signature) {
            leaveMenu([] {});
            if (signature) {
                auto all = handlers_.signatures();
                all.push_back(*signature);
                handlers_.keepSignatures(all);
                insert(std::move(*signature));
            }
        }),
        sign_
    );
}

void MarkupView::openLetters() {
    using Component = TextFormattingComponent;
    // It is chosen then, and shows all that changes.
    endText();
    const auto menu = std::make_shared<TextFormattingViewController>(TextFormattingConfiguration{
        .groups = {
            {Component::FontPicker, Component::FontPointSize},
            {Component::FontAttributes, Component::TextColor}
        }
    });
    menu->setDelegate(formatter_);
    menu->setFormattingDescriptor(
        {.fonts = {font_}, .textColors = {color_}, .underline = isUnderlined_, .strikethrough = isStruck_}
    );
    present(menu, letters_);
}

void MarkupView::openSharing() {
    const auto activity = [this](const char *title, const char *image, Sharing sharing) {
        return Activity{
            .identifier = title,
            .title = title,
            .image = Image::systemNamed(image),
            .perform = [this, sharing](const auto &) {
                endText();
                handlers_.share(state_, sharing);
            }
        };
    };
    std::vector<Activity> activities{
        activity("Copy", "doc.on.doc", Sharing::Copy),
        activity("Open", "rectangle.portrait.and.arrow.right", Sharing::Open)
    };
    if (handlers_.canMail()) {
        activities.push_back(activity("Mail", "envelope", Sharing::Mail));
    }
    const auto sheet = std::make_shared<ActivityViewController>(
        std::vector<SharedItem>{{.text = "Screenshot", .image = picture_}}, std::move(activities)
    );
    // Those are for the text.
    sheet->setExcludedActivities({Activity::copyIdentifier, Activity::mailIdentifier});
    present(sheet, share_);
}

void MarkupView::commit(Markup next) {
    if (next != state_) {
        past_.push_back(std::exchange(state_, std::move(next)));
        future_.clear();
        turnPicture();
    }
}

void MarkupView::turnPicture() {
    if (std::exchange(shownTurns_, state_.turns) != state_.turns) {
        picture_ = turned(original_, state_.turns);
    }
}

void MarkupView::turn(bool isRight) {
    endText();
    const bool isCropping = frame_.has_value();
    selected_.reset();
    Markup next = state_;
    Size size = picture_->size();
    for (int each = 0; each < (isRight ? 3 : 1); ++each) {
        next = turnedLeft(std::move(next), size);
        std::swap(size.width, size.height);
    }
    commit(std::move(next));
    if (isCropping) {
        frame_ = Annotation{.kind = Kind::Crop, .points = cornersOf(part())};
    }
    update();
}

Rect MarkupView::part() const {
    const Size whole = picture_->size();
    return state_.crop.value_or(Rect{0, 0, whole.width, whole.height});
}

const Annotation *MarkupView::chosen() const {
    return frame_ ? &*frame_ : selected_ ? &state_.marks[*selected_] : nullptr;
}

void MarkupView::cropNow() {
    if (!frame_) {
        return;
    }
    Markup next = state_;
    next.crop = boxOf(*std::exchange(frame_, std::nullopt));
    kind_.reset();
    if (next.crop != part()) {
        commit(std::move(next));
    }
    update();
}

void MarkupView::setKind(Kind kind) {
    endText();
    kind_ = kind_ == kind ? std::nullopt : std::optional(kind);
    selected_.reset();
    frame_.reset();
    if (kind_ == Kind::Crop) {
        frame_ = Annotation{.kind = Kind::Crop, .points = cornersOf(part())};
    }
    update();
}

void MarkupView::insert(Signature signature) {
    endText();
    kind_.reset();
    frame_.reset();
    selected_.reset();
    const Rect seen = part();
    const Point middle = middleOf(seen);
    const Size size = boxOf(signature).size;
    const double scale = std::min(
        {signatureWidth / zoom_ / size.width,
         seen.size.width * shapePart / size.width,
         seen.size.height * shapePart / size.height}
    );
    drawn_ = Annotation{
        .kind = Kind::Signature,
        .points =
            {{middle.x - size.width * scale / 2, middle.y - size.height * scale / 2},
             {middle.x + size.width * scale / 2, middle.y + size.height * scale / 2}},
        // As with ink, until it is given another color.
        .color = Color::black(),
        .signature = std::make_shared<const Signature>(std::move(signature))
    };
    keep();
}

void MarkupView::insertText() {
    endText();
    kind_.reset();
    frame_.reset();
    const Rect seen = part();
    const Size box = boxOf({.kind = Kind::Text, .points = {{}}, .text = emptyText, .font = font_}).size;
    fieldTurns_ = 0;
    write(
        {seen.origin.x + std::max((seen.size.width - box.width) / 2, 0.0),
         seen.origin.y + std::max((seen.size.height - box.height) / 2, 0.0)},
        {}
    );
}

void MarkupView::update() {
    for (const auto &[kind, button] : kinds_) {
        button->setSelected(kind == kind_);
    }
    shapes_->setSelected(isShape(kind_));
    undo_->setEnabled(!past_.empty());
    revert_->setHidden(state_ == Markup{});
    cropNow_->setHidden(!frame_);
    cropNow_->setEnabled(frame_ && boxOf(*frame_) != part());
    for (const auto &tool : tools_) {
        tool->setNeedsUpdateConfiguration();
    }
    if (guess_) {
        const Annotation *mark = selected_ ? &state_.marks[*selected_] : nullptr;
        if (mark && (*mark == guess_->own || *mark == guess_->shape)) {
            guessOwn_->setSelected(*mark == guess_->own);
            guessShape_->setSelected(*mark == guess_->shape);
        } else {
            guess_.reset();
            guessPanel_->removeFromSuperview();
        }
    }
    layoutContent();
    if (field_) {
        field_->setTextColor(color_);
        field_->setTintColor(color_);
        field_->setFont(font_.withSize(font_.pointSize() * zoom_));
        const Rect seen = part();
        const double left = (fieldPoint_.x - seen.origin.x) * zoom_;
        field_->setFrame(
            {left,
             (fieldPoint_.y - seen.origin.y) * zoom_,
             canvas_->bounds().size.width - left,
             textHeight() * zoom_}
        );
    }
    canvas_->setNeedsDisplay();
    handles_->setNeedsDisplay();
}

void MarkupView::layoutSubviews() {
    View::layoutSubviews();
    update();
}

void MarkupView::layoutContent() {
    const Size size = bounds().size;
    double right = size.width - margin;
    // With all of them, for the tools not to change of row with each thing that is done.
    double least = right;
    for (const auto &button : {finish_, cropNow_, revert_, share_, remove_}) {
        const double width = button == remove_ || button == share_
                                 ? toolSize.width
                                 : std::ceil(button->sizeThatFits({200, toolSize.height}).width);
        button->setFrame({right - width, (barHeight - toolSize.height) / 2, width, toolSize.height});
        right -= button->isHidden() ? 0 : width + menuGap;
        least -= width + menuGap;
    }
    double start = firstTool - toolSize.width / 2;
    double row = 0;
    double length = start;
    for (const auto &group : groups_) {
        length += group->bounds().size.width;
    }
    if (length > least) {
        start = closeCenter - toolSize.width / 2;
        row = rowHeight;
    }
    double x = start;
    for (const auto &group : groups_) {
        const double width = group->bounds().size.width;
        if (x > start && x + width > size.width - margin) {
            x = start;
            row += rowHeight;
        }
        // The first one of a row has no line before it.
        const auto line = group->subviews()[0];
        line->setHidden(x == start);
        x -= line->isHidden() ? group->subviews()[1]->frame().origin.x : 0;
        group->setFrame({x, row, width, barHeight});
        x += width;
    }
    top_ = row + barHeight;
    if (guess_) {
        guessPanel_->setFrame(
            {start + (toolSize.width - guessSize.width) / 2,
             top_ + guessGap,
             guessSize.width,
             guessSize.height}
        );
    }

    const Size whole = part().size;
    const Size room{size.width - 2 * margin, size.height - top_ - margin};
    // The window may not have its size yet.
    zoom_ = std::max(std::min({1.0, room.width / whole.width, room.height / whole.height}), 0.01);
    const Size drawn{whole.width * zoom_, whole.height * zoom_};
    const Rect inside{
        (size.width - drawn.width) / 2, top_ + (room.height - drawn.height) / 2, drawn.width, drawn.height
    };
    canvas_->setFrame(inside);
    handles_->setFrame(
        {inside.origin.x - bleed,
         inside.origin.y - bleed,
         inside.size.width + 2 * bleed,
         inside.size.height + 2 * bleed}
    );
}

bool MarkupView::isGrip(Point point) {
    const Point corner = canvas_->frame().origin;
    return point.y < top_ && menu_.expired() &&
           !handleAt(placeOf({point.x - corner.x, point.y - corner.y})) &&
           !std::dynamic_pointer_cast<Control>(hitTest(point));
}

void MarkupView::cancel() {
    if (!isUserInteractionEnabled() || endText()) {
        return;
    }
    if (frame_) {
        setKind(Kind::Crop);
    } else if (selected_) {
        selected_.reset();
        update();
    } else if (isShape(kind_)) {
        setKind(*kind_);
    } else if (state_ == Markup{}) {
        const auto close = handlers_.close;
        close();
    }
}

void MarkupView::finish() {
    // It is leaving, and a key is pressed again.
    if (!isUserInteractionEnabled()) {
        return;
    }
    endText();
    // It is as it is seen.
    cropNow();
    setUserInteractionEnabled(false);
    const auto done = handlers_.done;
    done(state_);
}

void MarkupView::undo() {
    if (endText() || drawn_ || past_.empty()) {
        return;
    }
    selected_.reset();
    frame_.reset();
    future_.push_back(std::exchange(state_, past_.back()));
    past_.pop_back();
    turnPicture();
    update();
}

void MarkupView::redo() {
    if (endText() || drawn_ || future_.empty()) {
        return;
    }
    selected_.reset();
    frame_.reset();
    past_.push_back(std::exchange(state_, future_.back()));
    future_.pop_back();
    turnPicture();
    update();
}

void MarkupView::removeChosen() {
    if (selected_ && !drawn_) {
        place_ = selected_;
        keep();
    }
}

Point MarkupView::placeOf(Point point) const {
    const Rect seen = part();
    return {seen.origin.x + point.x / zoom_, seen.origin.y + point.y / zoom_};
}

Point MarkupView::pointOf(const Touches &touches) const {
    const Point point = placeOf(*touches.front()->locationInView(canvas_));
    const Rect seen = part();
    return {
        std::clamp(point.x, seen.origin.x, seen.origin.x + seen.size.width),
        std::clamp(point.y, seen.origin.y, seen.origin.y + seen.size.height)
    };
}

std::vector<Annotation> MarkupView::shown() const {
    auto shown = state_.marks;
    if (place_) {
        const auto old = shown.begin() + static_cast<ptrdiff_t>(*place_);
        if (drawn_) {
            *old = *drawn_;
        } else {
            shown.erase(old);
        }
    } else if (drawn_) {
        shown.push_back(*drawn_);
    }
    return shown;
}

bool MarkupView::isSmall(const Annotation &mark) const {
    const Size box = boxOf(mark).size;
    return std::max(box.width, box.height) * zoom_ < leastChosen;
}

void MarkupView::show(Guess guess) {
    if (guessPanel_) {
        guessPanel_->removeFromSuperview();
    }
    const auto panel = makeGlass(std::nullopt);
    panel->setContinuousCornerRadius(guessRadius);
    const auto addCell = [&](const char *label, double middle, Drawing drawing, std::function<void()> act) {
        const auto cell = makeTool(
            label,
            {(guessSize.width - guessCell) / 2, middle - guessCell / 2, guessCell, guessCell},
            std::move(drawing),
            true
        );
        cell->addAction([act = std::move(act)](const auto &) { act(); }, ControlEvent::TouchUpInside);
        panel->contentView()->addSubview(cell);
        return cell;
    };
    const auto choose = [this](Annotation Guess::*mark) {
        return [this, mark] {
            place_ = selected_;
            drawn_ = (*guess_).*mark;
            keep();
        };
    };
    addCell("Keep the Shape", guessClose, symbol("xmark.circle.fill"), [this] {
        guess_.reset();
        guessPanel_->removeFromSuperview();
    });
    guessOwn_ = addCell("My Drawing", guessOwn, miniature(guess.own), choose(&Guess::own));
    guessShape_ = addCell("Shape", guessShape, miniature(guess.shape), choose(&Guess::shape));
    guess_ = std::move(guess);
    guessPanel_ = panel;
    addSubview(panel);
    update();
}

void MarkupView::align() {
    const Rect box = boxOf(*drawn_);
    const Rect seen = part();
    std::vector<Rect> others;
    for (size_t index = 0; index < state_.marks.size(); ++index) {
        if (index != place_) {
            others.push_back(boxOf(state_.marks[index]));
        }
    }

    // How far it goes in an axis, and the box that it goes to: without one, the middle of the picture.
    struct Match {
        double shift;
        double at;
        std::optional<Rect> other;
    };

    const auto match = [&](double Point::*start, double Size::*length) {
        std::optional<Match> best;
        const auto compare = [&](double at, double part, const std::optional<Rect> &other) {
            const double shift = at - box.origin.*start - box.size.*length * part;
            if (std::abs(shift) <= guideReach / zoom_ && (!best || std::abs(shift) < std::abs(best->shift))) {
                best = {shift, at, other};
            }
        };
        compare(seen.origin.*start + seen.size.*length / 2, 0.5, {});
        for (const Rect &other : others) {
            for (const double theirs : {0.0, 0.5, 1.0}) {
                for (const double ours : {0.0, 0.5, 1.0}) {
                    compare(other.origin.*start + other.size.*length * theirs, ours, other);
                }
            }
        }
        return best;
    };
    const auto across = match(&Point::x, &Size::width);
    const auto down = match(&Point::y, &Size::height);
    drawn_ = moved(*drawn_, {across ? across->shift : 0, down ? down->shift : 0});
    const Rect now = boxOf(*drawn_);
    guides_.clear();
    if (across) {
        const Rect other = across->other.value_or(seen);
        guides_.push_back(
            {{across->at, std::min(now.origin.y, other.origin.y)},
             {across->at, std::max(now.origin.y + now.size.height, other.origin.y + other.size.height)}}
        );
    }
    if (down) {
        const Rect other = down->other.value_or(seen);
        guides_.push_back(
            {{std::min(now.origin.x, other.origin.x), down->at},
             {std::max(now.origin.x + now.size.width, other.origin.x + other.size.width), down->at}}
        );
    }
}

void MarkupView::keep() {
    guides_.clear();
    auto next = shown();
    const auto place = std::exchange(place_, std::nullopt);
    const bool isThere = std::exchange(drawn_, std::nullopt).has_value();
    commit({.marks = std::move(next), .crop = state_.crop, .turns = state_.turns});
    selected_ = isThere ? std::optional(place.value_or(state_.marks.size() - 1)) : std::nullopt;
    if (selected_ && isByHand() && isSmall(state_.marks[*selected_])) {
        selected_.reset();
    }
    update();
}

void MarkupView::select(std::optional<size_t> index) {
    selected_ = index;
    if (!index || state_.marks[*index].kind == Kind::Loupe) {
        return;
    }
    const Annotation &mark = state_.marks[*index];
    color() = mark.color;
    if (hasInside(mark.kind)) {
        fill_ = mark.fill;
    }
    if (mark.font) {
        font_ = *mark.font;
        isUnderlined_ = mark.isUnderlined;
        isStruck_ = mark.isStruck;
    }
    for (size_t weight = 0; weight < weights.size(); ++weight) {
        if (mark.size > 0 && sizeOf(mark.kind, weight) == mark.size) {
            weight_ = weight;
        }
    }
}

void MarkupView::restyle() {
    if (!selected_ || state_.marks[*selected_].kind == Kind::Loupe) {
        return;
    }
    place_ = selected_;
    drawn_ = state_.marks[*selected_];
    drawn_->color = color();
    drawn_->fill = hasInside(drawn_->kind) ? fill_ : std::nullopt;
    drawn_->size = sizeOf(drawn_->kind, weight_);
    if (drawn_->font) {
        drawn_->font = font_;
        drawn_->isUnderlined = isUnderlined_;
        drawn_->isStruck = isStruck_;
    }
    keep();
}

std::optional<size_t> MarkupView::markAt(Point point) const {
    std::optional<size_t> around;
    for (size_t index = state_.marks.size(); index-- > 0;) {
        const Annotation &mark = state_.marks[index];
        if (isOn(mark, point, markReach / zoom_)) {
            return index;
        }
        if (!around && contains(boxOf(mark), point)) {
            around = index;
        }
    }
    return around;
}

std::optional<size_t> MarkupView::handleAt(Point point) const {
    std::optional<size_t> nearest;
    double least = handleReach / zoom_;
    const Annotation *mark = chosen();
    const auto handles = mark ? handlesOf(*mark) : std::vector<Point>{};
    for (size_t index = 0; index < handles.size(); ++index) {
        const double distance = std::hypot(handles[index].x - point.x, handles[index].y - point.y);
        if (distance <= least) {
            least = distance;
            nearest = index;
        }
    }
    return nearest;
}

void MarkupView::drawHandles(GraphicsContext &context) const {
    const Rect seen = part();
    context.translateBy(bleed, bleed);
    const auto shownAt = [&](Point point) {
        return Point{(point.x - seen.origin.x) * zoom_, (point.y - seen.origin.y) * zoom_};
    };
    const auto shownBox = [&](const Rect &box) {
        const Point origin = shownAt(box.origin);
        return Rect{origin.x, origin.y, box.size.width * zoom_, box.size.height * zoom_};
    };
    for (const auto &[start, end] : guides_) {
        Path line;
        line.moveToPoint(Vec2(shownAt(start).x, shownAt(start).y));
        line.addLineToPoint(Vec2(shownAt(end).x, shownAt(end).y));
        context.stroke(line, Color::systemYellow(), lineOf(1));
    }
    const Annotation *mark = drawn_ && selected_ ? &*drawn_ : chosen();
    if (!mark) {
        return;
    }
    const Rect box = shownBox(boxOf(*mark));
    if (mark->kind == Kind::Crop) {
        Path outside = Path::rectangle(shownBox(seen));
        outside.appendPath(Path::rectangle(box));
        context.fill(
            outside, Color::black().withAlphaComponent(outsideAlpha), lightmorph::path::FillRule::EvenOdd
        );
        context.stroke(Path::rectangle(box), Color::white(), lineOf(handleBorder));
    } else if (mark->kind == Kind::Text) {
        context.stroke(
            Path::rectangle(
                {box.origin.x - markReach, box.origin.y, box.size.width + 2 * markReach, box.size.height}
            ),
            Color::systemBlue(),
            lineOf(handleBorder)
        );
    }
    const auto handles = handlesOf(*mark);
    for (size_t index = 0; index < handles.size(); ++index) {
        const Point at = shownAt(handles[index]);
        const auto disc = [&](double radius) {
            return Path::ellipse({at.x - radius, at.y - radius, 2 * radius, 2 * radius});
        };
        context.fill(disc(handleRadius), Color::white());
        context.fill(
            disc(handleRadius - handleBorder),
            mark->kind == Kind::Loupe && index == 1 ? Color::systemGreen() : Color::systemBlue()
        );
    }
}

double MarkupView::textHeight() const {
    return boxOf({.kind = Kind::Text, .points = {{}}, .text = "A", .font = font_}).size.height;
}

void MarkupView::write(Point corner, const std::string &text) {
    selected_.reset();
    fieldPoint_ = corner;
    field_ = std::make_shared<TextField>();
    field_->setBorderStyle(TextFieldBorderStyle::None);
    field_->setText(text);
    field_->setPlaceholder(emptyText);
    field_->setAccessibilityLabel("Text on the Screenshot");
    field_->addAction([this](const auto &) { endText(); }, ControlEvent::EditingDidEndOnExit);
    canvas_->addSubview(field_);
    field_->becomeFirstResponder();
    update();
}

bool MarkupView::endText() {
    if (!field_) {
        return false;
    }
    const auto field = std::exchange(field_, nullptr);
    if (const auto text = field->text(); !text.empty()) {
        drawn_ = Annotation{
            .kind = Kind::Text,
            .points = {fieldPoint_},
            .color = color_,
            .text = std::string(text),
            .font = font_,
            .isUnderlined = isUnderlined_,
            .isStruck = isStruck_,
            .turns = fieldTurns_
        };
    }
    field->resignFirstResponder();
    field->removeFromSuperview();
    keep();
    return true;
}

void MarkupView::touchesBegan(const Touches &touches, const Event &) {
    // One beside the text ends it, and one that closes a menu does only that.
    if (endText() || touches.empty() || !menu_.expired()) {
        return;
    }
    // A handle at a side of the picture is out of it too.
    handle_ = handleAt(placeOf(*touches.front()->locationInView(canvas_)));
    if (!handle_ && touches.front()->view() != canvas_) {
        return;
    }
    grip_ = pointOf(touches);
    isMoved_ = false;
    isAgain_ = false;
    if (frame_) {
        held_ = frame_;
        return;
    }
    if (!handle_) {
        const auto found = kind_ ? std::nullopt : markAt(grip_);
        isAgain_ = found && found == selected_;
        select(found);
    }
    if (selected_) {
        place_ = selected_;
        drawn_ = state_.marks[*selected_];
    } else if (kind_) {
        drawn_ = Annotation{
            .kind = *kind_,
            .points = {grip_},
            .color = color(),
            .fill = hasInside(*kind_) ? fill_ : std::nullopt,
            .size = sizeOf(*kind_, weight_),
            .zoom = kind_ == Kind::Loupe ? loupeZoom : 1
        };
        if (isShape(kind_)) {
            drawn_->points.push_back(grip_);
        }
    }
    update();
}

void MarkupView::touchesMoved(const Touches &touches, const Event &event) {
    if (touches.empty()) {
        return;
    }
    const Point point = pointOf(touches);
    if (held_) {
        const Rect seen = part();
        const Rect box = boxOf(*held_);
        const Point by{point.x - grip_.x, point.y - grip_.y};
        if (handle_) {
            frame_ = stretched(*held_, *handle_, by);
        } else if (box != seen && contains(box, grip_)) {
            frame_ = moved(
                *held_,
                {std::clamp(
                     by.x,
                     seen.origin.x - box.origin.x,
                     seen.origin.x + seen.size.width - box.origin.x - box.size.width
                 ),
                 std::clamp(
                     by.y,
                     seen.origin.y - box.origin.y,
                     seen.origin.y + seen.size.height - box.origin.y - box.size.height
                 )}
            );
        } else {
            frame_->points = {grip_, point};
        }
        for (Point &corner : frame_->points) {
            corner = {
                std::clamp(corner.x, seen.origin.x, seen.origin.x + seen.size.width),
                std::clamp(corner.y, seen.origin.y, seen.origin.y + seen.size.height)
            };
        }
        update();
        return;
    }
    if (!drawn_) {
        return;
    }
    if (selected_) {
        const Point by{point.x - grip_.x, point.y - grip_.y};
        isMoved_ = isMoved_ || std::hypot(by.x, by.y) >= shortest;
        if (isMoved_) {
            const Annotation &mark = state_.marks[*selected_];
            const bool isCopy =
                !handle_ && (event.modifierFlags() & KeyModifierFlags::Alternate) != KeyModifierFlags::None;
            place_ = isCopy ? std::nullopt : selected_;
            drawn_ = handle_ ? stretched(mark, *handle_, by) : moved(mark, by);
            if (!handle_) {
                align();
            }
        }
    } else if (isShape(kind_)) {
        Point by{point.x - grip_.x, point.y - grip_.y};
        if (kind_ == Kind::Loupe) {
            // It is round.
            const double side = std::max(std::abs(by.x), std::abs(by.y));
            by = {std::copysign(side, by.x), std::copysign(side, by.y)};
        }
        drawn_->points[1] = {grip_.x + by.x, grip_.y + by.y};
    } else {
        drawn_->points.push_back(point);
    }
    canvas_->setNeedsDisplay();
    handles_->setNeedsDisplay();
}

void MarkupView::touchesEnded(const Touches &, const Event &) {
    if (held_) {
        const Size size = boxOf(*frame_).size;
        if (std::min(size.width, size.height) < shortest) {
            frame_ = held_;
        }
        held_.reset();
        update();
        return;
    }
    if (!drawn_) {
        return;
    }
    if (selected_ && !isMoved_) {
        const Annotation mark = *std::exchange(drawn_, std::nullopt);
        if (isAgain_ && mark.kind == Kind::Text) {
            fieldTurns_ = mark.turns;
            write(mark.points[0], mark.text);
        } else {
            place_.reset();
        }
        return;
    }
    if (!selected_ && isShape(kind_)) {
        const Size size = boxOf(*drawn_).size;
        if (std::max(size.width, size.height) < shortest) {
            // A press alone draws nothing.
            drawn_.reset();
            update();
            return;
        }
        // The next drag moves it.
        kind_.reset();
    }
    std::optional<Guess> guess;
    if (!selected_ && kind_ == Kind::Pen && !isSmall(*drawn_)) {
        if (auto shape = recognize(*drawn_)) {
            shape->fill = hasInside(shape->kind) ? fill_ : std::nullopt;
            guess = {*drawn_, *shape};
            drawn_ = std::move(shape);
        }
    }
    keep();
    if (guess) {
        show(std::move(*guess));
    }
}

void MarkupView::touchesCancelled(const Touches &, const Event &) {
    guides_.clear();
    if (held_) {
        frame_ = std::exchange(held_, std::nullopt);
    }
    drawn_.reset();
    place_.reset();
    canvas_->setNeedsDisplay();
    handles_->setNeedsDisplay();
}

void MarkupView::hover(HoverGestureRecognizer &gesture) {
    const auto point = gesture.locationInView(canvas_);
    const auto size = canvas_->bounds().size;
    if (!point || !menu_.expired()) {
        handlers_.point(Pointer::Arrow);
        return;
    }
    const Rect seen = part();
    const Point there = placeOf(*point);
    if (const auto handle = handleAt(there)) {
        const Kind kind = chosen()->kind;
        const Point side = handleSides[*handle];
        handlers_.point(
            kind == Kind::Arrow || kind == Kind::Line || kind == Kind::Loupe ? Pointer::Move
            : side.y == 0                                                    ? Pointer::LeftRight
            : side.x == 0                                                    ? Pointer::UpDown
            : side.x == side.y                                               ? Pointer::Falling
                                                                             : Pointer::Rising
        );
    } else if (point->x < 0 || point->y < 0 || point->x >= size.width || point->y >= size.height) {
        handlers_.point(Pointer::Arrow);
    } else if (frame_ && boxOf(*frame_) != seen && contains(boxOf(*frame_), there)) {
        handlers_.point(Pointer::Move);
    } else {
        handlers_.point(kind_ ? Pointer::Cross : markAt(there) ? Pointer::Move : Pointer::Arrow);
    }
}

} // namespace dewmorph
