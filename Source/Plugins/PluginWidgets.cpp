//
//  Created by niihuel on 2027/01/02.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Plugins/PluginWidgets.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include "Morphglass/Charts/Chart.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Gauge/Gauge.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/StackView/StackView.h"
#include "Plugins/PluginJson.h"
#include "Plugins/PluginView.h"
#include "Services/ServiceLoop.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace dewmorph {

using namespace morphglass;
using lightmorph::Rect;
using lightmorph::Size;

namespace {

// Of a Mac's.
constexpr double margin = 18;
// For a plugin that is wrong not to take the shell with it.
constexpr int deepest = 12;
constexpr int mostParts = 200;
constexpr size_t mostValues = 240;
constexpr double usualSpacing = 6;
constexpr double usualText = 13;
constexpr double usualSymbol = 17;
constexpr double usualRing = 56;
constexpr double largestSide = 704;
constexpr double iconSymbol = 20;
// With that of the panel, as the other rows of a menu.
constexpr double rowMargin = 7;
constexpr double imageScale = 3;
constexpr double pressedAlpha = 0.6;
constexpr double barHeight = 6;
// Of the track of a bar, and what is left empty around its marks.
constexpr float trackAlpha = 0.22F;
constexpr double markRoom = 4;
constexpr size_t mostMarks = 12;
constexpr char partEnd = '\x1f';
constexpr const char *pressWord = "press";

constexpr std::pair<const char *, int> weights[]{
    {"light", 0}, {"regular", 1}, {"medium", 2}, {"semibold", 3}, {"bold", 4}
};
constexpr FontWeight fontWeights[]{
    FontWeight::Light, FontWeight::Regular, FontWeight::Medium, FontWeight::Semibold, FontWeight::Bold
};
constexpr ImageSymbolWeight symbolWeights[]{
    ImageSymbolWeight::Light,
    ImageSymbolWeight::Regular,
    ImageSymbolWeight::Medium,
    ImageSymbolWeight::Semibold,
    ImageSymbolWeight::Bold
};

// Those of a header are for what is over the wallpaper.
Color colorOf(const Json &value, PluginTone fallback) {
    const PluginColor color = parseColor(value, fallback);
    if (!color.rgb && color.tone == PluginTone::Default) {
        return Color::label();
    }
    if (!color.rgb && color.tone == PluginTone::Muted) {
        return Color::secondaryLabel();
    }
    return pluginColor(color);
}

// A line of text for the pipe and for the plugin.
std::string oneLine(std::string text) {
    std::ranges::replace_if(text, [](unsigned char each) { return each < 0x20; }, ' ');
    return text;
}

// Something at a size that was asked for, or as large as it is. Nothing is a space.
class Sized final : public View {
    public:
    static std::shared_ptr<Sized>
    create(std::shared_ptr<View> child, std::optional<double> width, std::optional<double> height) {
        const auto view = std::make_shared<Sized>();
        view->child_ = std::move(child);
        view->width_ = width;
        view->height_ = height;
        if (view->child_) {
            view->addSubview(view->child_);
        }
        return view;
    }

    Size sizeThatFits(Size size) const override {
        const Size room{
            std::min(size.width, width_.value_or(size.width)), std::min(size.height, height_.value_or(size.height))
        };
        const Size own = child_ && !(width_ && height_) ? child_->sizeThatFits(room) : Size{};
        return {width_.value_or(own.width), height_.value_or(own.height)};
    }

    protected:
    void layoutSubviews() override {
        if (child_) {
            child_->setFrame(bounds());
        }
    }

    private:
    std::shared_ptr<View> child_;
    std::optional<double> width_;
    std::optional<double> height_;
};

// Each over the one before, in the middle.
class Layers final : public View {
    public:
    Size sizeThatFits(Size size) const override {
        Size most{};
        for (const auto &each : subviews()) {
            const Size own = each->sizeThatFits(size);
            most = {std::max(most.width, own.width), std::max(most.height, own.height)};
        }
        return most;
    }

    protected:
    void layoutSubviews() override {
        const Size room = bounds().size;
        for (const auto &each : subviews()) {
            const Size own = each->sizeThatFits(room);
            // What grows takes all of it.
            const bool grows = each->contentHuggingPriority(Axis::Horizontal) < 2;
            const double width = grows ? room.width : std::min(own.width, room.width);
            const double height = grows ? room.height : std::min(own.height, room.height);
            each->setFrame({(room.width - width) / 2, (room.height - height) / 2, width, height});
        }
    }
};

// A thin one with marks on it, which has a little room at each side of them.
class MarkedBar final : public View {
    public:
    struct Mark {
        double value = 0;
        double width = 2;
        Color color;
    };

    static std::shared_ptr<MarkedBar> create(double value, const Color &color, std::vector<Mark> marks) {
        const auto view = std::make_shared<MarkedBar>();
        view->value_ = value;
        view->marks_ = std::move(marks);
        view->setClipsToBounds(true);
        std::ranges::sort(view->marks_, {}, &Mark::value);
        // Between each two marks there is a piece of the whole bar.
        for (size_t index = 0; index <= view->marks_.size(); ++index) {
            Piece piece{std::make_shared<View>(), std::make_shared<View>(), std::make_shared<View>()};
            piece.room->setClipsToBounds(true);
            piece.track->setBackgroundColor(Color::label().withAlphaComponent(trackAlpha));
            piece.fill->setBackgroundColor(color);
            piece.room->addSubview(piece.track);
            piece.room->addSubview(piece.fill);
            view->addSubview(piece.room);
            view->pieces_.push_back(std::move(piece));
        }
        for (const Mark &each : view->marks_) {
            const auto stripe = std::make_shared<View>();
            stripe->setBackgroundColor(each.color);
            view->addSubview(stripe);
            view->stripes_.push_back(stripe);
        }
        return view;
    }

    Size sizeThatFits(Size size) const override {
        return {size.width, barHeight};
    }

    protected:
    void layoutSubviews() override {
        const auto [width, height] = bounds().size;
        layer()->setCornerRadius(height / 2);
        double start = 0;
        for (size_t index = 0; index < pieces_.size(); ++index) {
            double end = width;
            double next = width;
            if (index < marks_.size()) {
                const Mark &mark = marks_[index];
                const double left = std::round(width * mark.value - mark.width / 2);
                stripes_[index]->setFrame({left, 0, mark.width, height});
                end = left - markRoom / 2;
                next = left + mark.width + markRoom / 2;
            }
            const Piece &piece = pieces_[index];
            piece.room->setFrame({start, 0, std::max(0.0, end - start), height});
            piece.track->setFrame({-start, 0, width, height});
            piece.fill->setFrame({-start, 0, width * value_, height});
            piece.fill->layer()->setCornerRadius(height / 2);
            start = next;
        }
    }

    private:
    struct Piece {
        std::shared_ptr<View> room;
        std::shared_ptr<View> track;
        std::shared_ptr<View> fill;
    };

    double value_ = 0;
    std::vector<Mark> marks_;
    std::vector<Piece> pieces_;
    std::vector<std::shared_ptr<View>> stripes_;
};

// Something with room around it, on a color, which may be pressed.
class Padded final : public Button {
    public:
    static std::shared_ptr<Padded> create(std::shared_ptr<View> child, double padding) {
        const auto view = std::make_shared<Padded>();
        view->child_ = std::move(child);
        view->child_->setUserInteractionEnabled(false);
        view->padding_ = padding;
        view->addSubview(view->child_);
        return view;
    }

    Size sizeThatFits(Size size) const override {
        const double both = 2 * padding_;
        const Size own = child_->sizeThatFits({size.width - both, size.height - both});
        return {own.width + both, own.height + both};
    }

    protected:
    void layoutSubviews() override {
        const auto [width, height] = bounds().size;
        child_->setFrame({padding_, padding_, width - 2 * padding_, height - 2 * padding_});
    }

    private:
    std::shared_ptr<View> child_;
    double padding_ = 0;
};

void setGrows(View &view) {
    view.setContentHuggingPriority(1, Axis::Horizontal);
    view.setContentHuggingPriority(1, Axis::Vertical);
}

class Maker {
    public:
    Maker(
        const PluginManifest &manifest,
        const PluginPressHandler &press,
        std::vector<std::shared_ptr<Button>> &buttons
    )
        : manifest_(manifest), press_(press), buttons_(buttons) {}

    std::shared_ptr<View> make(const Json &part, int depth = 0) {
        if (depth > deepest || ++count_ > mostParts) {
            return nullptr;
        }
        const std::string kind = text(member(part, "kind"));
        std::shared_ptr<View> view = kind == "column" || kind == "row" ? makeStack(part, kind == "row", depth)
                                     : kind == "layers"                ? makeLayers(part, depth)
                                     : kind == "text"                  ? makeText(part)
                                     : kind == "symbol"                ? makeSymbol(part)
                                     : kind == "image"                 ? makeImage(part)
                                     : kind == "ring"                  ? makeRing(part)
                                     : kind == "bar"                   ? makeBar(part)
                                     : kind == "chart"                 ? makeChart(part)
                                     : kind == "divider"               ? makeDivider()
                                     : kind == "button"                ? makeButton(part)
                                     : kind == "spacer"                ? std::make_shared<Sized>()
                                                                       : nullptr;
        if (!view) {
            return nullptr;
        }
        const auto width = side(part, "width", kind == "ring" ? std::optional(usualRing) : std::nullopt);
        const auto height =
            side(part, "height", kind == "ring" ? width : kind == "divider" ? std::optional(1.0) : std::nullopt);
        if (width || height) {
            view = Sized::create(view, width, height);
        }
        const std::string press = oneLine(text(member(part, "press")));
        const Json ground = depth > 0 ? member(part, "background") : Json();
        if (!press.empty() || ground || member(part, "padding")) {
            const auto padded = Padded::create(view, number(part, "padding", 0, 0, 100));
            if (ground) {
                padded->setBackgroundColor(colorOf(ground, PluginTone::Default));
            }
            padded->layer()->setCornerRadius(number(part, "radius", 0, 0, largestSide));
            padded->setUserInteractionEnabled(!press.empty());
            if (!press.empty()) {
                const PluginPress asked{manifest_.id, press, oneLine(text(member(part, "pressValue"))), ""};
                const auto dim = [weak = std::weak_ptr<View>(padded)](double alpha) {
                    return [weak, alpha](const auto &) {
                        if (const auto self = weak.lock()) {
                            self->setAlpha(alpha);
                        }
                    };
                };
                padded->addAction(dim(pressedAlpha), ControlEvent::TouchDown);
                padded->addAction(
                    dim(1), ControlEvent::TouchUpInside | ControlEvent::TouchUpOutside | ControlEvent::TouchCancel
                );
                padded->addAction([act = press_, asked](const auto &) { act(asked); }, ControlEvent::TouchUpInside);
                buttons_.push_back(padded);
            }
            view = padded;
        }
        const bool isLoose = kind == "spacer" || kind == "chart";
        if (boolean(member(part, "grow")).value_or(isLoose && !width && !height)) {
            setGrows(*view);
        }
        if (const std::string label = text(member(part, "accessibility")); !label.empty()) {
            view->setIsAccessibilityElement(true);
            view->setAccessibilityLabel(label);
        }
        return view;
    }

    private:
    static std::optional<double> side(const Json &part, const char *name, std::optional<double> usual) {
        const auto value = floating(member(part, name));
        return value && std::isfinite(*value) ? std::optional(std::clamp(*value, 0.0, largestSide)) : usual;
    }

    static double number(const Json &part, const char *name, double usual, double least, double most) {
        const double value = floating(member(part, name)).value_or(usual);
        return std::isfinite(value) ? std::clamp(value, least, most) : usual;
    }

    static int weightOf(const Json &part, int usual) {
        const std::string name = text(member(part, "weight"));
        const auto found = std::ranges::find(weights, name, [](const auto &each) { return std::string(each.first); });
        return found == std::end(weights) ? usual : found->second;
    }

    std::shared_ptr<View> makeStack(const Json &part, bool isRow, int depth) {
        const auto stack = std::make_shared<StackView>();
        stack->setAxis(isRow ? Axis::Horizontal : Axis::Vertical);
        stack->setSpacing(number(part, "spacing", usualSpacing, 0, 100));
        const std::string align = text(member(part, "align"));
        stack->setAlignment(
            align == "leading"    ? StackViewAlignment::Leading
            : align == "trailing" ? StackViewAlignment::Trailing
            : align == "fill"     ? StackViewAlignment::Fill
            : align == "baseline" && isRow ? StackViewAlignment::FirstBaseline
            : align == "center" || isRow   ? StackViewAlignment::Center
                                           : StackViewAlignment::Fill
        );
        const std::string distribution = text(member(part, "distribution"));
        stack->setDistribution(
            distribution == "equal"    ? StackViewDistribution::FillEqually
            : distribution == "spread" ? StackViewDistribution::EqualSpacing
                                       : StackViewDistribution::Fill
        );
        bool isLoose = !distribution.empty() && distribution != "fill";
        std::shared_ptr<View> last;
        forEachObject(member(part, "children"), [&](const Json &each) {
            if (const auto child = make(each, depth + 1)) {
                isLoose |= child->contentHuggingPriority(stack->axis()) < 2;
                stack->addArrangedSubview(child);
                last = child;
            }
        });
        // What is left is at its end, and not in one of them.
        if (!isLoose && last) {
            const auto rest = std::make_shared<Sized>();
            setGrows(*rest);
            stack->addArrangedSubview(rest);
            stack->setCustomSpacing(0, last);
        }
        return stack;
    }

    std::shared_ptr<View> makeLayers(const Json &part, int depth) {
        const auto layers = std::make_shared<Layers>();
        forEachObject(member(part, "children"), [&](const Json &each) {
            if (const auto child = make(each, depth + 1)) {
                layers->addSubview(child);
            }
        });
        return layers;
    }

    static std::shared_ptr<View> makeText(const Json &part) {
        const auto label = std::make_shared<Label>();
        label->setText(text(member(part, "value")));
        label->setFont(
            Font::systemFont(number(part, "size", usualText, 6, 120), fontWeights[size_t(weightOf(part, 1))])
        );
        label->setTextColor(colorOf(member(part, "tone"), PluginTone::Default));
        const std::string align = text(member(part, "align"));
        label->setTextAlignment(
            align == "center"     ? TextAlignment::Center
            : align == "trailing" ? TextAlignment::Right
                                  : TextAlignment::Left
        );
        const int lines = static_cast<int>(number(part, "lines", 1, 0, 20));
        label->setNumberOfLines(lines);
        label->setAdjustsFontSizeToFitWidth(lines == 1);
        label->setMinimumScaleFactor(lines == 1 ? 0.6 : 0);
        return label;
    }

    static std::shared_ptr<ImageView> symbolView(const std::string &name, double size, int weight, Color color) {
        const auto image = Image::systemNamed(
            name, ImageSymbolConfiguration::withPointSize(size, symbolWeights[size_t(weight)])
        );
        if (!image) {
            return nullptr;
        }
        const auto view = std::make_shared<ImageView>(image);
        view->setTintColor(std::move(color));
        view->setContentGravity(lightmorph::ContentGravity::Center);
        return view;
    }

    static std::shared_ptr<View> makeSymbol(const Json &part) {
        return symbolView(
            text(member(part, "name")),
            number(part, "size", usualSymbol, 6, 120),
            weightOf(part, 2),
            colorOf(member(part, "tone"), PluginTone::Default)
        );
    }

    std::shared_ptr<View> makeImage(const Json &part) const {
        const auto tint = [&](const std::shared_ptr<ImageView> &view) {
            if (const Json tone = member(part, "tone")) {
                view->setImage(view->image()->withRenderingMode(ImageRenderingMode::AlwaysTemplate));
                view->setTintColor(colorOf(tone, PluginTone::Default));
            }
            return view;
        };
        if (const std::string vector = text(member(part, "svg")); !vector.empty()) {
            const auto pixels = [&](const char *name) {
                return int(std::ceil(number(part, name, usualSymbol, 1, largestSide) * imageScale));
            };
            const auto image = vectorImage(vector, pixels("width"), pixels("height"));
            if (!image) {
                return nullptr;
            }
            const auto view = std::make_shared<ImageView>(image);
            view->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
            return tint(view);
        }
        const std::filesystem::path file = manifest_.directory / text(member(part, "file"));
        if (!isInsideDirectory(file, manifest_.directory)) {
            return nullptr;
        }
        // shortcut: read and made small where it is drawn, and again with each update; keep it by its date on
        // a thread when a plugin has large ones.
        const double larger = std::max(number(part, "width", 0, 0, largestSide), number(part, "height", 0, 0, largestSide));
        const bool isVector = file.extension() == ".svg" && larger > 0;
        const auto image =
            shrunk(loadImage(file, int(std::ceil(isVector ? larger * imageScale : 2 * largestSide))), largestSide);
        if (!image) {
            return nullptr;
        }
        const auto view = std::make_shared<ImageView>(image);
        view->setContentGravity(
            text(member(part, "fit")) == "fill" ? lightmorph::ContentGravity::ResizeAspectFill
                                                : lightmorph::ContentGravity::ResizeAspect
        );
        view->setClipsToBounds(true);
        view->layer()->setCornerRadius(number(part, "radius", 0, 0, largestSide));
        return tint(view);
    }

    static std::shared_ptr<View> makeRing(const Json &part) {
        const auto ring = std::make_shared<Gauge>();
        ring->setGaugeStyle(GaugeStyle::AccessoryCircularCapacity);
        ring->setValue(number(part, "value", 0, 0, 1));
        ring->setTintColors({colorOf(member(part, "tone"), PluginTone::Accent)});
        ring->setCurrentValueText(text(member(part, "text")));
        const auto symbol = symbolView(
            text(member(part, "symbol")), number(part, "size", usualSymbol, 6, 120), 2, Color::label()
        );
        if (!symbol) {
            return ring;
        }
        const auto layers = std::make_shared<Layers>();
        setGrows(*ring);
        layers->addSubview(ring);
        layers->addSubview(symbol);
        return layers;
    }

    static std::shared_ptr<View> makeBar(const Json &part) {
        if (const Json all = member(part, "marks")) {
            std::vector<MarkedBar::Mark> marks;
            forEachObject(all, [&](const Json &each) {
                if (marks.size() < mostMarks) {
                    marks.push_back(
                        {number(each, "value", 0, 0, 1),
                         number(each, "width", 2, 1, 6),
                         colorOf(member(each, "tone"), PluginTone::Default)}
                    );
                }
            });
            return MarkedBar::create(
                number(part, "value", 0, 0, 1), colorOf(member(part, "tone"), PluginTone::Accent), std::move(marks)
            );
        }
        const auto bar = std::make_shared<Gauge>();
        bar->setGaugeStyle(GaugeStyle::AccessoryLinearCapacity);
        bar->setValue(number(part, "value", 0, 0, 1));
        bar->setTintColors({colorOf(member(part, "tone"), PluginTone::Accent)});
        return bar;
    }

    static std::shared_ptr<View> makeChart(const Json &part) {
        std::vector<double> values;
        forEachMember(member(part, "values"), [&](const Json &each) {
            const auto value = floating(each);
            if (value && std::isfinite(*value) && values.size() < mostValues) {
                values.push_back(*value);
            }
        });
        const std::string style = text(member(part, "style"));
        const Color color = colorOf(member(part, "tone"), PluginTone::Accent);
        std::vector<ChartMark> marks;
        const auto add = [&](ChartMarkKind kind, const ShapeView::Paint &paint) {
            for (size_t index = 0; index < values.size(); ++index) {
                ChartMark mark{.kind = kind, .x = {"", index}, .y = {"", values[index]}};
                mark.foregroundStyle = paint;
                mark.interpolation = InterpolationMethod::monotone();
                if (kind == ChartMarkKind::Line) {
                    mark.lineStyle = StrokeStyle{.lineWidth = 2};
                    mark.series = {"", 1};
                } else if (kind == ChartMarkKind::Bar) {
                    mark.x = {"", std::to_string(index)};
                    mark.cornerRadius = 2;
                }
                marks.push_back(std::move(mark));
            }
        };
        if (style == "bars") {
            add(ChartMarkKind::Bar, color);
        } else {
            if (style == "area") {
                add(ChartMarkKind::Area,
                    Gradient::linear({{color.withAlphaComponent(0.4F), 0}, {color.withAlphaComponent(0.05F), 1}}));
            }
            add(ChartMarkKind::Line, color);
        }
        const auto chart = Chart::create(std::move(marks));
        chart->setXAxis(std::vector<AxisMarks>{});
        chart->setYAxis(std::vector<AxisMarks>{});
        chart->setLegend({.isHidden = true});
        const auto least = floating(member(part, "min"));
        const auto most = floating(member(part, "max"));
        if (least && most && *least < *most) {
            chart->setYScale({.domain = {*least, *most}});
        }
        return chart;
    }

    static std::shared_ptr<View> makeDivider() {
        const auto line = std::make_shared<View>();
        line->setBackgroundColor(Color::separator());
        return line;
    }

    std::shared_ptr<View> makeButton(const Json &part) {
        PluginPress press{
            .plugin = manifest_.id,
            .action = oneLine(text(member(part, "id"))),
            .value = oneLine(text(member(part, "value"))),
            .shellAction = oneLine(text(member(part, "shellAction")))
        };
        ButtonConfiguration look;
        look.style = boolean(member(part, "prominent")).value_or(false) ? ButtonConfiguration::Style::Filled
                                                                         : ButtonConfiguration::Style::Tinted;
        look.setButtonSize(ButtonConfiguration::Size::Small);
        look.cornerRadius = ButtonConfiguration::capsule;
        look.title = text(member(part, "title"));
        if (const std::string icon = text(member(part, "icon")); !icon.empty()) {
            look.image = Image::systemNamed(icon, ImageSymbolConfiguration::withPointSize(usualText));
        }
        const auto button = std::make_shared<Button>(ButtonType::System);
        button->setConfiguration(look);
        if (const Json tone = member(part, "tone")) {
            button->setTintColor(colorOf(tone, PluginTone::Accent));
        }
        button->addAction([act = press_, press](const auto &) { act(press); }, ControlEvent::TouchUpInside);
        // In one where not all of it fits, the rest gives way.
        button->setContentCompressionResistancePriority(900, Axis::Horizontal);
        button->setContentCompressionResistancePriority(900, Axis::Vertical);
        buttons_.push_back(button);
        return button;
    }

    const PluginManifest &manifest_;
    const PluginPressHandler &press_;
    std::vector<std::shared_ptr<Button>> &buttons_;
    int count_ = 0;
};

const char *nameOf(WidgetFamily family) {
    return family == WidgetFamily::Small    ? "small"
           : family == WidgetFamily::Medium ? "medium"
           : family == WidgetFamily::Large  ? "large"
                                            : "extraLarge";
}

} // namespace

std::string lineOf(const PluginPress &press) {
    return std::string(pressWord) + partEnd + press.plugin + partEnd + press.action + partEnd + press.value +
           partEnd + press.shellAction;
}

std::optional<PluginPress> pressOf(const std::string &line) {
    std::vector<std::string> parts(1);
    for (const char each : line) {
        if (each == partEnd) {
            parts.emplace_back();
        } else {
            parts.back() += each;
        }
    }
    if (parts.size() != 5 || parts[0] != pressWord) {
        return std::nullopt;
    }
    return PluginPress{parts[1], parts[2], parts[3], parts[4]};
}

std::shared_ptr<PluginWidgetView> PluginWidgetView::create(
    PluginManifest manifest, PluginWidget widget, WidgetFamily family, bool isFull, PluginPressHandler press
) {
    std::shared_ptr<PluginWidgetView> view(new PluginWidgetView());
    view->manifest_ = std::move(manifest);
    view->widget_ = std::move(widget);
    view->family_ = family;
    view->isFull_ = isFull;
    view->press_ = std::move(press);
    view->rebuild();
    return view;
}

std::shared_ptr<PluginWidgetView>
PluginWidgetView::createRow(const PluginManifest &manifest, PluginPressHandler press) {
    std::shared_ptr<PluginWidgetView> view(new PluginWidgetView());
    view->manifest_ = manifest;
    view->isFull_ = false;
    view->isRow_ = true;
    view->press_ = std::move(press);
    return view;
}

Size PluginWidgetView::sizeThatFits(Size size) const {
    return isRow_ && root_ ? Size{size.width, root_->sizeThatFits({size.width - 2 * rowMargin, size.height}).height}
                           : size;
}

void PluginWidgetView::setContent(const std::string &content) {
    if (content_ == content) {
        return;
    }
    content_ = content;
    // A press would be lost with its button.
    const auto pressed = std::ranges::find_if(buttons_, [](const auto &each) { return each->isTracking(); });
    if (pressed == buttons_.end()) {
        rebuild();
        return;
    }
    (*pressed)->addAction(
        [weak = weak_from_this()](const auto &) {
            // Not under what is telling this.
            performOnMainThread([weak] {
                if (const auto self = std::static_pointer_cast<PluginWidgetView>(weak.lock())) {
                    self->rebuild();
                }
            });
        },
        ControlEvent::TouchUpInside | ControlEvent::TouchUpOutside | ControlEvent::TouchCancel
    );
}

void PluginWidgetView::rebuild() {
    for (auto *view : {&background_, &root_}) {
        if (*view) {
            std::exchange(*view, nullptr)->removeFromSuperview();
        }
    }
    buttons_.clear();
    const Json all(content_.empty() ? nullptr : wp_spa_json_new_from_stringn(content_.data(), content_.size()));
    // One for each size, or the same for all.
    const Json one = member(all, nameOf(family_));
    const Json &content = one ? one : all;
    root_ = Maker(manifest_, press_, buttons_).make(content);
    if (!root_) {
        // Until it tells, and if what it tells is wrong.
        const auto symbol = Image::systemNamed(
            manifest_.symbol, ImageSymbolConfiguration::withPointSize(2 * usualSymbol, ImageSymbolWeight::Regular)
        );
        const auto view = std::make_shared<ImageView>(symbol);
        view->setTintColor(Color::tertiaryLabel());
        view->setContentGravity(lightmorph::ContentGravity::Center);
        root_ = view;
    }
    if (isFull_ && !widget_.hasGlass) {
        const Json background = member(content, "background");
        std::vector<Color> colors;
        forEachMember(background, [&](const Json &each) { colors.push_back(colorOf(each, PluginTone::Default)); });
        if (colors.size() >= 2) {
            background_ = GradientView::create(Gradient::linear({{colors[0], 0}, {colors[1], 1}}));
        } else if (!text(background).empty()) {
            background_ = std::make_shared<View>();
            background_->setBackgroundColor(colorOf(background, PluginTone::Default));
        }
        if (background_) {
            background_->setUserInteractionEnabled(false);
            addSubview(background_);
        }
    }
    addSubview(root_);
    setNeedsLayout();
}

void PluginWidgetView::layoutSubviews() {
    const auto size = bounds().size;
    if (background_) {
        background_->setFrame(bounds());
    }
    const double sides = isRow_ ? rowMargin : margin;
    const double top = isRow_ ? 0 : margin;
    if (root_) {
        root_->setFrame({sides, top, size.width - 2 * sides, size.height - 2 * top});
    }
}

std::shared_ptr<PluginWidgets> PluginWidgets::create(PluginPressHandler press) {
    return std::shared_ptr<PluginWidgets>(new PluginWidgets(std::move(press)));
}

std::string PluginWidgets::kindOf(const PluginManifest &plugin, const PluginWidget &widget) {
    return "plugin:" + plugin.id + "/" + widget.id;
}

bool PluginWidgets::setPlugins(std::vector<PluginManifest> plugins) {
    std::erase_if(plugins, [](const PluginManifest &each) { return each.widgets.empty(); });
    return std::exchange(plugins_, plugins) != plugins;
}

void PluginWidgets::setContent(const std::string &kind, const std::string &content) {
    contents_[kind] = content;
    std::erase_if(views_, [](const auto &each) { return each.second.expired(); });
    for (const auto &[shown, weak] : views_) {
        if (const auto view = weak.lock(); view && shown == kind) {
            view->setContent(content);
        }
    }
}

std::vector<Widget> PluginWidgets::widgets() const {
    std::vector<Widget> result;
    for (const PluginManifest &plugin : plugins_) {
        const auto symbol =
            Image::systemNamed(plugin.symbol, ImageSymbolConfiguration::withPointSize(iconSymbol));
        for (const PluginWidget &each : plugin.widgets) {
            Widget widget;
            widget.kind = kindOf(plugin, each);
            widget.application = tr(plugin.name);
            widget.applicationImage = symbol ? symbol->withTintColor(pluginToneColor(plugin.color)) : nullptr;
            widget.name = tr(each.name);
            widget.description = tr(each.description);
            widget.families = each.families;
            widget.hasGlass = each.hasGlass;
            // Its background goes to the edges.
            widget.hasMargins = false;
            widget.timeline = [weak = std::weak_ptr(std::const_pointer_cast<PluginWidgets>(shared_from_this())),
                               plugin,
                               each,
                               kind = widget.kind](const WidgetContext &, const auto &answer) {
                const auto make = [weak, plugin, each, kind](const WidgetContext &context) -> std::shared_ptr<View> {
                    const auto self = weak.lock();
                    if (!self) {
                        return nullptr;
                    }
                    const auto view = PluginWidgetView::create(
                        plugin,
                        each,
                        context.family,
                        context.renderingMode == WidgetRenderingMode::FullColor,
                        self->press_
                    );
                    if (const auto content = self->contents_.find(kind); content != self->contents_.end()) {
                        view->setContent(content->second);
                    }
                    self->views_.emplace_back(kind, view);
                    return view;
                };
                answer({.entries = {{std::chrono::system_clock::now(), make}}, .reloads = false});
            };
            result.push_back(std::move(widget));
        }
    }
    return result;
}

void PluginWidgets::press(const std::string &kind) const {
    for (const PluginManifest &plugin : plugins_) {
        for (const PluginWidget &each : plugin.widgets) {
            if (kindOf(plugin, each) == kind) {
                press_({plugin.id, "widget", each.id, each.shellAction});
                return;
            }
        }
    }
}

} // namespace dewmorph
