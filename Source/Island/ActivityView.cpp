//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Island/ActivityView.h"
#include "Island/MediaView.h"
#include "Language/Language.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/WaveformView/WaveformView.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace dewmorph {
namespace {
using namespace morphglass;

// Where the pill of a song has its picture.
const lightmorph::Rect pillMark{8, 5.5, 19, 19};
constexpr double pillInset = 12;
constexpr double pillText = 13;

constexpr double roundSide = 52;
constexpr double inset = (ActivityView::cardSize.height - roundSide) / 2;
constexpr double textInset = 24;
constexpr double nameSize = 15;
constexpr double timeSize = 40;
constexpr double shortTimeSize = 24;
constexpr lightmorph::Size choice{64, 40};
constexpr double gap = 8;
// Of a disk: its symbol, and how much it holds.
constexpr double driveSymbol = 26;
constexpr double driveText = 13;
// Of the shelf.
constexpr double tileSide = 56;
constexpr double tileInset = (ActivityView::cardSize.height - tileSide) / 2;
constexpr double tileRadius = 12;
constexpr size_t tileColumns = 3;
constexpr double checkSide = 16;
constexpr double checkDuration = 1.2;
// Of a call: where the pill of a song has its waveform, and the order of its buttons.
constexpr double waveformSide = 17;
constexpr double waveformInset = 8;
constexpr double timeAfterMark = 4;

enum CallButton : size_t { Decline, Ignore, Accept, Mute, Unmute };

lightmorph::Rect rect(lightmorph::Point origin, lightmorph::Size size) {
    return {origin.x, origin.y, size.width, size.height};
}

Color colorOf(ActivityKind kind) {
    return kind == ActivityKind::Call        ? Color::systemGreen()
           : kind == ActivityKind::Timer     ? Color::systemOrange()
           : kind == ActivityKind::Recording ? Color::systemRed()
                                             : Color::white();
}

} // namespace

std::shared_ptr<ActivityMark>
ActivityMark::create(ActivityKind kind, double side, const std::optional<Color> &wanted) {
    const auto mark = std::make_shared<ActivityMark>();
    mark->setBounds({0, 0, side, side});
    mark->setUserInteractionEnabled(false);
    const auto color = wanted.value_or(colorOf(kind));
    if (kind == ActivityKind::Recording) {
        const auto dot = ShapeView::create(Shape::circle(), color);
        const double inner = side * 0.6;
        dot->setFrame({(side - inner) / 2, (side - inner) / 2, inner, inner});
        mark->addSubview(dot);
        return mark;
    }
    if (kind == ActivityKind::Drive || kind == ActivityKind::Call) {
        const auto symbol = std::make_shared<ImageView>(
            Image::systemNamed(kind == ActivityKind::Call ? "phone.fill" : "internaldrive")
        );
        symbol->setTintColor(color);
        symbol->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        symbol->setFrame(mark->bounds());
        mark->addSubview(symbol);
        return mark;
    }
    if (kind == ActivityKind::Shelf) {
        mark->picture_ = std::make_shared<ImageView>();
        mark->picture_->setTintColor(color);
        mark->picture_->setClipsToBounds(true);
        mark->picture_->layer()->setCornerRadius(side / 4);
        mark->picture_->setFrame(mark->bounds());
        mark->addSubview(mark->picture_);
        return mark;
    }
    const auto addLine = [&](const Color &paint) {
        const auto line = ShapeView::create(Shape::circle(), std::nullopt);
        line->setStroke(paint);
        StrokeStyle style;
        style.lineWidth = side * 0.15;
        style.lineCap = lightmorph::path::LineCap::Round;
        style.isInside = true;
        line->setStrokeStyle(style);
        line->setFrame(mark->bounds());
        mark->addSubview(line);
        return line;
    };
    addLine(color.withAlphaComponent(0.3));
    mark->arc_ = addLine(color);
    // From its top.
    mark->arc_->setTransform(lightmorph::Transform3D::rotation(-std::numbers::pi / 2, 0, 0, 1));
    return mark;
}

void ActivityMark::setItem(const ShelfItem &item) {
    picture_->setImage(item.picture ? item.picture : Image::systemNamed(item.symbol));
    picture_->setContentGravity(
        item.picture ? lightmorph::ContentGravity::ResizeAspectFill : lightmorph::ContentGravity::ResizeAspect
    );
}

void ActivityMark::setPart(double part) {
    if (arc_) {
        arc_->setTrim(0, part);
    }
}

std::string passingText(double seconds) {
    const auto all = static_cast<int>(seconds);
    const auto two = [](int number) { return (number < 10 ? ":0" : ":") + std::to_string(number); };
    return (all < 3600 ? std::to_string(all / 60) : std::to_string(all / 3600) + two(all / 60 % 60)) +
           two(all % 60);
}

std::shared_ptr<ActivityView> ActivityView::create(ActivityKind kind, Handlers handlers) {
    std::shared_ptr<ActivityView> view(new ActivityView());
    view->kind_ = kind;
    const auto makeLabel = [](double size, FontWeight weight, const Color &color) {
        const auto label = std::make_shared<Label>();
        label->setFont(Font::systemFont(size, weight));
        label->setTextColor(color);
        return label;
    };
    const auto color = colorOf(kind);
    const auto pill = std::make_shared<View>();
    pill->setFrame(rect({}, MediaView::pillSize));
    view->pillMark_ = ActivityMark::create(kind, pillMark.size.width);
    view->pillMark_->setFrame(pillMark);
    pill->addSubview(view->pillMark_);
    view->pillTime_ = makeLabel(pillText, FontWeight::Semibold, color);
    view->pillTime_->setTextAlignment(TextAlignment::Right);
    view->pillTime_->setFrame(
        {pillInset, 0, MediaView::pillSize.width - 2 * pillInset, MediaView::pillSize.height}
    );
    pill->addSubview(view->pillTime_);
    view->pillHolder_ = RevealView::create(pill);
    view->pillHolder_->setUserInteractionEnabled(false);
    view->addSubview(view->pillHolder_);

    view->card_ = std::make_shared<View>();
    view->card_->setBounds(rect({}, cardSize));
    view->name_ = makeLabel(nameSize, FontWeight::Medium, color);
    view->time_ = makeLabel(
        kind == ActivityKind::Timer       ? timeSize
        : kind == ActivityKind::Recording ? shortTimeSize
                                          : driveText,
        kind == ActivityKind::Timer ? FontWeight::Light : FontWeight::Medium,
        kind == ActivityKind::Drive || kind == ActivityKind::Install || kind == ActivityKind::Shelf ||
                kind == ActivityKind::Call
            ? color.withAlphaComponent(0.6F)
            : color
    );
    view->card_->addSubview(view->name_);
    view->card_->addSubview(view->time_);
    view->cardHolder_ = RevealView::create(view->card_);
    view->addSubview(view->cardHolder_);

    if (kind == ActivityKind::Install || kind == ActivityKind::Timer) {
        view->cardMark_ = ActivityMark::create(kind, driveSymbol);
        view->cardMark_->setFrame({textInset, (cardSize.height - driveSymbol) / 2, driveSymbol, driveSymbol});
        view->card_->addSubview(view->cardMark_);
    }
    view->shelf_ = handlers;
    const auto [start, pause, stop, open, drag, look, answer, mute, levels] = std::move(handlers);
    const lightmorph::Rect first{inset, inset, roundSide, roundSide};
    const lightmorph::Rect second{inset + roundSide + gap, inset, roundSide, roundSide};
    if (kind == ActivityKind::Call) {
        view->name_->setTextColor(Color::white());
        view->time_->setTextColor(Color::white().withAlphaComponent(0.55F));
        view->face_ = std::make_shared<ImageView>();
        view->face_->setTintColor(Color::white());
        view->face_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
        view->face_->setClipsToBounds(true);
        view->face_->layer()->setCornerRadius(roundSide / 2);
        view->face_->setFrame(first);
        view->card_->addSubview(view->face_);
        view->waveform_ = WaveformView::create();
        view->waveform_->setColor(color);
        view->waveform_->setPlaying(true);
        if (levels) {
            view->waveform_->setLevelSource(levels);
        }
        const double scale = waveformSide / WaveformView::size.width;
        view->waveform_->setBounds(rect({}, WaveformView::size));
        view->waveform_->setTransform(lightmorph::Transform3D::scale(scale, scale));
        view->waveform_->setCenter(
            {MediaView::pillSize.width - waveformInset - waveformSide / 2, MediaView::pillSize.height / 2}
        );
        pill->addSubview(view->waveform_);
        view->pillTime_->setTextAlignment(TextAlignment::Left);
        const double left = pillMark.origin.x + pillMark.size.width + timeAfterMark;
        view->pillTime_->setFrame({left, 0, MediaView::pillSize.width - left, MediaView::pillSize.height});

        const lightmorph::Rect last{cardSize.width - inset - roundSide, inset, roundSide, roundSide};
        const lightmorph::Rect before{last.origin.x - gap - roundSide, inset, roundSide, roundSide};
        const auto add = [&](const char *symbol,
                             const char *name,
                             lightmorph::Rect frame,
                             State state,
                             std::optional<Color> fill,
                             std::function<void()> action) {
            view->addButton(nullptr, symbol, name, false, frame, {state}, std::move(action));
            if (fill) {
                view->items_.back().button->setConfigurationUpdateHandler(
                    [fill](const std::shared_ptr<Button> &button) {
                        auto configuration = *button->configuration();
                        configuration.backgroundColor =
                            fill->withAlphaComponent(button->isHighlighted() ? 0.7F : 1);
                        button->setConfiguration(configuration);
                    }
                );
            }
        };
        // In the order of CallButton.
        const auto refuse = [answer] { answer(false); };
        add("phone.down.fill", tr("Decline"), before, State::Ringing, Color::systemRed(), refuse);
        add("xmark", tr("Ignore"), before, State::Ringing, {}, refuse);
        add("phone.fill", tr("Answer"), last, State::Ringing, color, [answer] { answer(true); });
        add("mic.fill", tr("Mute Microphone"), before, State::Running, {}, [mute] { mute(true); });
        add("mic.fill", tr("Unmute Microphone"), before, State::Running, Color::systemRed(), [mute] {
            mute(false);
        });
        add("arrow.up.left.and.arrow.down.right", tr("Show Call"), last, State::Running, {}, open);
    } else if (kind == ActivityKind::Timer) {
        double left = cardSize.width - inset - 3 * choice.width - 2 * gap;
        for (const auto &[title, name, minutes] :
             {std::tuple("5 min", tr("5 Minutes"), 5),
              std::tuple("15 min", tr("15 Minutes"), 15),
              std::tuple("25 min", tr("25 Minutes"), 25)}) {
            const auto frame = rect({left, (cardSize.height - choice.height) / 2}, choice);
            view->addButton(title, nullptr, name, true, frame, {State::Idle}, [start, minutes] {
                start(minutes * 60);
            });
            left += choice.width + gap;
        }
        view->addButton(nullptr, "pause.fill", tr("Pause Timer"), true, first, {State::Running}, pause);
        view->addButton(nullptr, "play.fill", tr("Resume Timer"), true, first, {State::Paused}, pause);
        view->addButton(nullptr, "arrow.clockwise", tr("Repeat Timer"), true, first, {State::Done}, [start] {
            start({});
        });
        const std::vector all{State::Running, State::Paused, State::Done};
        view->addButton(nullptr, "xmark", tr("Stop Timer"), false, second, all, stop);
    } else if (kind == ActivityKind::Drive) {
        const lightmorph::Rect last{cardSize.width - inset - roundSide, inset, roundSide, roundSide};
        const lightmorph::Rect before{last.origin.x - gap - roundSide, inset, roundSide, roundSide};
        view->addButton(nullptr, "folder.fill", tr("Open Disk"), true, before, {State::Running}, open);
        view->addButton(nullptr, "eject.fill", tr("Eject Disk"), true, last, {State::Running}, stop);
        const auto symbol = ActivityMark::create(kind, driveSymbol);
        symbol->setFrame({textInset, (cardSize.height - driveSymbol) / 2, driveSymbol, driveSymbol});
        view->card_->addSubview(symbol);
    } else if (kind == ActivityKind::Shelf) {
        const lightmorph::Rect last{cardSize.width - inset - roundSide, inset, roundSide, roundSide};
        view->addButton(nullptr, "xmark", tr("Empty the Shelf"), true, last, {State::Running}, stop);
        view->name_->setLineBreakMode(LineBreakMode::TruncatingMiddle);
        view->time_->setText(tr("Drag to insert"));
        view->check_ = std::make_shared<ImageView>(Image::systemNamed("checkmark.circle.fill"));
        view->check_->setTintColor(Color::systemGreen());
        view->check_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        view->check_->setFrame(
            {MediaView::pillSize.width - pillInset - checkSide,
             (MediaView::pillSize.height - checkSide) / 2,
             checkSide,
             checkSide}
        );
        view->check_->setAlpha(0);
        pill->addSubview(view->check_);
        const auto pan = std::make_shared<PanGestureRecognizer>();
        pan->addTarget(view, &ActivityView::drag);
        view->card_->addGestureRecognizer(pan);
    } else if (kind == ActivityKind::Recording) {
        const lightmorph::Rect last{cardSize.width - inset - roundSide, inset, roundSide, roundSide};
        view->addButton(nullptr, nullptr, tr("Stop Recording"), true, last, {State::Running}, stop);
        const auto square = std::make_shared<View>();
        square->setBackgroundColor(color);
        square->layer()->setCornerRadius(4);
        square->setUserInteractionEnabled(false);
        square->setFrame({(roundSide - 18) / 2, (roundSide - 18) / 2, 18, 18});
        view->items_.back().button->addSubview(square);
    }
    if (kind != ActivityKind::Shelf) {
        view->show(0);
    }
    view->setState(State::Idle);
    view->setMode(Mode::Hidden);
    view->setUserInteractionEnabled(false);
    return view;
}

void ActivityView::addButton(
    const char *title,
    const char *symbol,
    const char *name,
    bool isColored,
    lightmorph::Rect frame,
    std::vector<State> states,
    std::function<void()> action
) {
    const auto button = std::make_shared<Button>();
    const auto color = isColored ? colorOf(kind_) : Color::white();
    ButtonConfiguration configuration;
    configuration.cornerRadius = ButtonConfiguration::capsule;
    configuration.contentInsets = {};
    configuration.foregroundColor = color;
    configuration.titleFont = Font::systemFont(nameSize, FontWeight::Semibold);
    if (title) {
        configuration.title = title;
    }
    if (symbol) {
        configuration.image = Image::systemNamed(
            symbol, ImageSymbolConfiguration::withPointSize(20, ImageSymbolWeight::Semibold)
        );
    }
    button->setConfiguration(configuration);
    button->setConfigurationUpdateHandler([color](const std::shared_ptr<Button> &button) {
        auto configuration = *button->configuration();
        configuration.backgroundColor = color.withAlphaComponent(button->isHighlighted() ? 0.4F : 0.22F);
        button->setConfiguration(configuration);
    });
    button->setAccessibilityLabel(name);
    button->addAction([action = std::move(action)](const auto &) { action(); }, ControlEvent::TouchUpInside);
    button->setFrame(frame);
    card_->addSubview(button);
    items_.push_back({button, std::move(states)});
}

void ActivityView::setState(State state) {
    state_ = state;
    for (const Item &item : items_) {
        item.button->setHidden(std::ranges::find(item.states, state) == item.states.end());
    }
    if (kind_ == ActivityKind::Call) {
        const bool rings = state == State::Ringing;
        items_[Decline].button->setHidden(!rings || !call_.canDecline);
        items_[Ignore].button->setHidden(!rings || call_.canDecline);
        items_[Mute].button->setHidden(state != State::Running || call_.isMuted);
        items_[Unmute].button->setHidden(state != State::Running || !call_.isMuted);
        pillTime_->setHidden(rings);
        waveform_->setHidden(rings);
    }
    name_->setText(
        kind_ == ActivityKind::Call        ? call_.name
        : kind_ == ActivityKind::Drive     ? drive_.name
        : kind_ == ActivityKind::Install   ? title_
        : kind_ == ActivityKind::Shelf     ? title_
        : kind_ == ActivityKind::Recording ? tr("Screen Recording")
        : state == State::Done             ? tr("Time’s Up")
                                           : tr("Timer")
    );
    if (kind_ == ActivityKind::Timer) {
        // One thing at a time: what the numbers are is seen.
        name_->setAlpha(state == State::Done ? 1 : 0);
        cardMark_->setHidden(state != State::Idle);
    }
    time_->setHidden(state == State::Idle || (kind_ == ActivityKind::Timer && state == State::Done));
    pillMark_->setAlpha(state == State::Paused ? 0.5 : 1);
    pillTime_->setAlpha(state == State::Paused ? 0.5 : 1);
    setNeedsLayout();
}

void ActivityView::show(double seconds, double part) {
    const auto text = passingText(seconds);
    pillTime_->setText(text);
    time_->setText(call_.program.empty() ? text : call_.program + " · " + text);
    pillMark_->setPart(part);
    setNeedsLayout();
}

void ActivityView::setCall(const CallDetails &call, State state) {
    call_ = call;
    if (call_.program == call_.name) {
        call_.program.clear();
    }
    face_->setImage(call_.picture ? call_.picture : Image::systemNamed("person.crop.circle.fill"));
    if (state == State::Ringing) {
        time_->setText(call_.program.empty() ? tr("Incoming Call") : call_.program);
    }
    setState(state);
}

void ActivityView::setDrive(Drive drive) {
    drive_ = std::move(drive);
    g_autofree char *size = g_format_size(drive_.size);
    time_->setText(drive_.isEjecting ? tr("Ejecting…") : size);
    setState(drive_.isEjecting ? State::Paused : State::Running);
}

void ActivityView::setStep(const std::string &title, const std::string &step, double progress) {
    title_ = title;
    pillTime_->setText(std::to_string(std::lround(progress * 100)) + "%");
    time_->setText(step);
    pillMark_->setPart(progress);
    cardMark_->setPart(progress);
    setState(State::Running);
}

void ActivityView::setItems(const std::vector<ShelfItem> &items) {
    const bool isNew = items.size() > tiles_.size();
    for (const auto &old : tiles_) {
        old->removeFromSuperview();
    }
    tiles_.clear();
    for (size_t index = 0; index < items.size(); ++index) {
        const ShelfItem &item = items[index];
        const auto tile = std::make_shared<Button>();
        tile->setBackgroundColor(Color::white().withAlphaComponent(0.14F));
        tile->setClipsToBounds(true);
        tile->layer()->setCornerRadius(tileRadius);
        tile->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        tile->setFrame(
            {tileInset + static_cast<double>(index % tileColumns) * (tileSide + gap),
             tileInset + static_cast<double>(index / tileColumns) * (tileSide + gap),
             tileSide,
             tileSide}
        );
        const auto picture =
            std::make_shared<ImageView>(item.picture ? item.picture : Image::systemNamed(item.symbol));
        picture->setTintColor(Color::white());
        picture->setContentGravity(
            item.picture ? lightmorph::ContentGravity::ResizeAspectFill
                         : lightmorph::ContentGravity::ResizeAspect
        );
        const double margin = item.picture ? 0 : 16;
        picture->setFrame({margin, margin, tileSide - 2 * margin, tileSide - 2 * margin});
        picture->setUserInteractionEnabled(false);
        tile->addSubview(picture);
        tile->setAccessibilityLabel(item.name);
        tile->addAction(
            [look = shelf_.look, index](const auto &) { look(index); }, ControlEvent::TouchUpInside
        );
        card_->addSubview(tile);
        tiles_.push_back(tile);
    }
    // One that is seen needs no name.
    title_ = items.size() != 1 ? "" : items.front().picture ? tr("1 Photo") : items.front().name;
    time_->setText(items.size() == 1 ? tr("Drag to insert") : "");
    pillTime_->setText(std::to_string(items.size()));
    if (!items.empty()) {
        pillMark_->setItem(items.back());
    }
    setState(items.empty() ? State::Idle : State::Running);
    const auto window = this->window();
    if (!isNew || !window) {
        return;
    }
    check_->setAlpha(1);
    pillTime_->setAlpha(0);
    if (checking_) {
        checking_->invalidate();
    }
    checking_ = Timer::create(checkDuration, false, [weak = weak_from_this()](Timer &) {
        if (const auto self = std::static_pointer_cast<ActivityView>(weak.lock())) {
            View::animate(0.25, [&] {
                self->check_->setAlpha(0);
                self->pillTime_->setAlpha(1);
            });
        }
    });
    window->eventDispatcher()->addTimer(checking_);
}

void ActivityView::drag(PanGestureRecognizer &gesture) {
    const auto place = gesture.locationInView(card_);
    if (gesture.state() != GestureState::Began || !place) {
        return;
    }
    // Where it was pressed.
    const auto moved = gesture.translationInView(card_).value_or(lightmorph::Point{});
    const lightmorph::Point start{place->x - moved.x, place->y - moved.y};
    const auto tile = std::ranges::find_if(tiles_, [&](const auto &each) {
        const auto &[origin, size] = each->frame();
        return start.x >= origin.x && start.y >= origin.y && start.x < origin.x + size.width &&
               start.y < origin.y + size.height;
    });
    if (tile != tiles_.end()) {
        shelf_.drag(static_cast<size_t>(tile - tiles_.begin()));
    }
}

lightmorph::Size ActivityView::size() const {
    const size_t rows = std::max<size_t>((tiles_.size() + tileColumns - 1) / tileColumns, 1);
    return {cardSize.width, cardSize.height + static_cast<double>(rows - 1) * (tileSide + gap)};
}

void ActivityView::setMode(Mode mode) {
    mode_ = mode;
    pillHolder_->setRevealed(mode == Mode::Pill);
    cardHolder_->setRevealed(mode == Mode::Card);
    setUserInteractionEnabled(mode == Mode::Card);
}

const std::string &ActivityView::time() const {
    return time_->text();
}

std::vector<std::shared_ptr<Button>> ActivityView::buttons() const {
    // What is dragged is what the keyboard finds first too.
    std::vector<std::shared_ptr<Button>> shown = tiles_;
    for (const Item &item : items_) {
        if (!item.button->isHidden()) {
            shown.push_back(item.button);
        }
    }
    return shown;
}

void ActivityView::layoutSubviews() {
    View::layoutSubviews();
    const lightmorph::Size size = bounds().size;
    pillHolder_->setFrame(bounds());
    cardHolder_->setFrame(bounds());
    // The card grows and shrinks with the island, from its top edge.
    const double scale = size.width / cardSize.width;
    card_->setTransform(lightmorph::Transform3D::scale(scale, scale));
    card_->setBounds(rect({}, this->size()));
    card_->setCenter({size.width / 2, this->size().height * scale / 2});

    const auto name = name_->sizeThatFits({cardSize.width, 0});
    const auto time = time_->sizeThatFits({cardSize.width, 0});
    if (kind_ == ActivityKind::Call) {
        // What tells who it is goes last, as in a phone.
        const double left = inset + roundSide + 12;
        const double room = cardSize.width - left - inset - 2 * (roundSide + gap);
        const double top = (cardSize.height - name.height - time.height) / 2;
        time_->setFrame({left, top, room, time.height});
        name_->setFrame({left, top + time.height, room, name.height});
        return;
    }
    if (kind_ == ActivityKind::Drive || kind_ == ActivityKind::Install || kind_ == ActivityKind::Shelf) {
        const bool isShelf = kind_ == ActivityKind::Shelf;
        const double left = isShelf ? tileInset + tileSide + 12 : textInset + driveSymbol + 10;
        const double buttons = kind_ == ActivityKind::Drive ? 2 * (roundSide + gap)
                               : isShelf                    ? roundSide + gap
                                                            : 0;
        const double room = cardSize.width - left - inset - buttons;
        const double top = (cardSize.height - name.height - time.height) / 2;
        name_->setFrame({left, top, room, name.height});
        time_->setFrame({left, top + name.height, room, time.height});
        return;
    }
    if (kind_ == ActivityKind::Recording) {
        const double top = (cardSize.height - name.height - time.height) / 2;
        name_->setFrame(rect({textInset, top}, name));
        time_->setFrame(rect({textInset, top + name.height}, time));
        return;
    }
    // Both end at the right edge, and only one is seen.
    for (const auto &[label, size] : {std::pair(name_, name), std::pair(time_, time)}) {
        label->setFrame(
            rect({cardSize.width - textInset - size.width, (cardSize.height - size.height) / 2}, size)
        );
    }
}

} // namespace dewmorph
