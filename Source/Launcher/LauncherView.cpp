//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Launcher/LauncherView.h"
#include "Appearance/Accent.h"
#include "Calculator/Calculation.h"
#include "Language/Language.h"
#include "Launcher/LauncherParts.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ContentUnavailable/ContentUnavailableView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Island/IslandView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Notifications/NotificationCard.h"
#include <algorithm>
#include <cmath>
#include <glib.h>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr const char *screenGroup = "Launcher";
constexpr const char *applicationsSymbol = "square.grid.2x2.fill";
constexpr const char *clipboardSymbol = "doc.on.clipboard";
constexpr const char *keysSymbol = "keyboard";
// All of this is measured on a video and on pictures of the one in macOS 27, in points.
constexpr double barHeight = 54;
constexpr double cornerRadius = barHeight / 2;
constexpr lightmorph::Size largestList{640, 470};
constexpr lightmorph::Size largestGrid{820, 562};
// Of the height of the screen, over it.
constexpr double panelTop = 0.2;
// All of it is as much smaller out of the island, for the field to be as tall as what else opens there.
constexpr double islandScale = IslandView::rowSize.height / barHeight;
// As the island, but without going past its size: there is a text in it that is being written.
constexpr double islandGrowth = 0.32;
constexpr double islandList = 520;
constexpr double margin = 20;
constexpr double browseGap = 10;
constexpr double fieldText = 26;
constexpr double fieldStart = 62;
constexpr double symbolSize = 25;
constexpr double symbolCenter = 34;
// Behind the kind and the rest of a name, in the field.
constexpr double markHeight = 32;
constexpr double markRadius = 7;
constexpr double matchSide = 26;
constexpr double moreSize = 17;
constexpr double lineTop = 57;
constexpr double kindTop = 67;
constexpr double kindHeight = 26;
constexpr double kindText = 15;
constexpr double kindGap = 8;
constexpr double kindRadius = 8;
constexpr double listInset = 12;
constexpr double rowMargin = 10;
constexpr double rowHeight = 56;
constexpr double rowPitch = 56.5;
constexpr double rowIcon = 36;
constexpr double rowPadding = 8;
constexpr double rowGap = 17.5;
constexpr double rowText = 17;
constexpr double tileHeight = 94;
constexpr double tilePitch = 98;
constexpr const char *answerIdentifier = "=";
constexpr const char *timerSymbol = "clock";

constexpr double tileGap = 4;
constexpr double tileRadius = 14;
constexpr double tileIconGap = 7;
constexpr double tileText = 13;
constexpr double separatorMargin = 9;
constexpr double fade = 0.15;
constexpr double growth = 0.18;
constexpr double shrinking = 0.24;

// Over the glass, light in both styles.
Color kindColor() {
    return Color::dynamic([](const TraitCollection &traits) {
        return Color::withWhite(1, traits.userInterfaceStyle == UserInterfaceStyle::Dark ? 0.12F : 0.4F);
    });
}

std::shared_ptr<View> makeLine() {
    const auto line = std::make_shared<View>();
    line->setBackgroundColor(Color::separator());
    line->setUserInteractionEnabled(false);
    return line;
}

std::shared_ptr<Label> makeMark() {
    const auto mark = std::make_shared<Label>();
    mark->setFont(Font::systemFont(fieldText));
    mark->setTextColor(Color::label());
    mark->setBackgroundColor(markColor());
    mark->layer()->setCornerRadius(markRadius);
    mark->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    mark->setUserInteractionEnabled(false);
    return mark;
}

std::shared_ptr<ScrollView> makeList() {
    const auto list = std::make_shared<ScrollView>();
    list->setBackgroundColor(Color::clear());
    list->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    // In the island it is drawn smaller, and the kit takes what is over for what is out of sight. Its
    // indicator ends before the round corner.
    list->setAutomaticallyAdjustsScrollIndicatorInsets(false);
    list->setScrollIndicatorInsets({0, 0, cornerRadius, 3});
    return list;
}

double widthOf(const Label &label) {
    return std::ceil(label.sizeThatFits({largestGrid.width, barHeight}).width);
}

} // namespace

std::optional<double> typedSeconds(std::string_view text) {
    constexpr double longest = 24 * 3600;
    double seconds = 0;
    double last = INFINITY;
    size_t place = 0;
    const auto skip = [&] {
        while (place < text.size() && text[place] == ' ') {
            ++place;
        }
    };
    for (skip(); place < text.size(); skip()) {
        double count = 0;
        const size_t digits = place;
        for (; place < text.size() && text[place] >= '0' && text[place] <= '9'; ++place) {
            count = std::min(count * 10 + (text[place] - '0'), 1e6);
        }
        if (place == digits) {
            return {};
        }
        skip();
        std::string unit;
        for (; place < text.size() && g_ascii_isalpha(text[place]); ++place) {
            unit += g_ascii_tolower(text[place]);
        }
        const auto isOne = [&](std::initializer_list<std::string_view> names) {
            return std::ranges::find(names, unit) != names.end();
        };
        const double length = isOne({"h", "hr", "hrs", "hour", "hours", "hora", "horas"})             ? 3600
                              : isOne({"m", "min", "mins", "minute", "minutes", "minuto", "minutos"}) ? 60
                              : isOne({"s", "sec", "secs", "second", "seconds", "seg", "segundo", "segundos"})
                                  ? 1
                                  : 0;
        // From the largest, once each.
        if (length == 0 || length >= last) {
            return {};
        }
        last = length;
        seconds += count * length;
    }
    return seconds > 0 && seconds <= longest ? std::optional(seconds) : std::nullopt;
}

namespace {

// "1 h 30 min"
std::string lengthText(double seconds) {
    const auto all = static_cast<int>(seconds);
    std::string text;
    for (const auto &[count, unit] :
         {std::pair(all / 3600, " h"), {all / 60 % 60, " min"}, {all % 60, " s"}}) {
        if (count) {
            text += (text.empty() ? "" : " ") + std::to_string(count) + unit;
        }
    }
    return text;
}

} // namespace

class LauncherView::Field final : public KeyedField<TextField> {
    public:
    using TextField::setContentInsets;
    using TextField::setPlaceholderColor;
};

std::shared_ptr<LauncherView> LauncherView::create(
    const std::shared_ptr<const Image> &picture, const std::shared_ptr<View> &root, Handlers handlers
) {
    std::shared_ptr<LauncherView> view(new LauncherView());
    auto *self = view.get();
    view->handlers_ = std::move(handlers);
    if (picture) {
        view->source_ = makeBackdrop(screenGroup, picture);
        root->insertSubview(view->source_, 0);
    }
    const auto group = picture ? std::optional<std::string>(screenGroup) : std::nullopt;
    view->panel_ = makeGlass(group);
    view->panel_->setContinuousCornerRadius(cornerRadius);
    view->addSubview(view->panel_);
    view->body_ = std::make_shared<View>();
    view->body_->setClipsToBounds(true);
    view->body_->layer()->setCornerRadius(cornerRadius);
    view->body_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    view->panel_->contentView()->addSubview(view->body_);
    if (view->isOfIsland()) {
        view->panel_->setEffect(nullptr);
        view->panel_->setBackgroundColor(Color::black());
        view->panel_->setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
        view->panel_->setContinuousCornerRadius(cornerRadius * islandScale);
        view->body_->setTransform(lightmorph::Transform3D::scale(islandScale, islandScale));
        view->body_->setAlpha(0);
        view->rim_ = IslandView::makeRim(cornerRadius * islandScale);
        view->rim_->setAlpha(0);
        view->panel_->contentView()->addSubview(view->rim_);
    }

    view->browse_ = makeGlass(group);
    view->browse_->setContinuousCornerRadius(cornerRadius);
    view->browse_->setAlpha(0);
    const auto browse = makeCapsule({}, cornerRadius, Color::clear());
    auto look = *browse->configuration();
    look.image = Image::systemNamed(applicationsSymbol, ImageSymbolConfiguration::withPointSize(symbolSize));
    look.contentInsets = {};
    browse->setConfiguration(look);
    browse->setAccessibilityLabel(tr("Applications"));
    browse->setFrame({0, 0, barHeight, barHeight});
    browse->addAction([self](const auto &) { self->browse(); }, ControlEvent::TouchUpInside);
    view->browse_->contentView()->addSubview(browse);
    view->addSubview(view->browse_);

    view->field_ = std::make_shared<Field>();
    view->field_->setBorderStyle(TextFieldBorderStyle::None);
    view->field_->setFont(Font::systemFont(fieldText));
    view->field_->setTintColor(Color::label());
    view->field_->setPlaceholderColor(Color::secondaryLabel());
    view->field_->setPlaceholder(tr("Search"));
    view->field_->press = [self](const KeyEvent &event) { return self->press(event); };
    view->field_->addAction([self](const auto &) { self->update(); }, ControlEvent::EditingChanged);
    view->body_->addSubview(view->field_);
    view->symbol_ = std::make_shared<ImageView>();
    view->symbol_->setTintColor(Color::secondaryLabel());
    view->symbol_->setContentGravity(lightmorph::ContentGravity::Center);
    view->symbol_->setFrame({symbolCenter - cornerRadius, 0, barHeight, barHeight});
    view->symbol_->setImage(
        Image::systemNamed("magnifyingglass", ImageSymbolConfiguration::withPointSize(symbolSize))
    );
    view->body_->addSubview(view->symbol_);
    view->token_ = makeMark();
    view->token_->setTextAlignment(TextAlignment::Center);
    view->body_->addSubview(view->token_);
    view->completion_ = makeMark();
    view->body_->addSubview(view->completion_);
    view->more_ = makeCapsule({}, matchSide / 2, Color::clear());
    look = *view->more_->configuration();
    look.image = Image::systemNamed("ellipsis", ImageSymbolConfiguration::withPointSize(moreSize));
    look.foregroundColor = Color::secondaryLabel();
    look.contentInsets = {};
    view->more_->setConfiguration(look);
    view->more_->setAccessibilityLabel(tr("More"));
    view->more_->setShowsMenuAsPrimaryAction(true);
    view->body_->addSubview(view->more_);
    view->setListsAll(false);
    view->match_ = std::make_shared<ImageView>();
    view->match_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    view->body_->addSubview(view->match_);
    view->line_ = makeLine();
    view->body_->addSubview(view->line_);

    view->kindList_ = makeList();
    view->kindList_->setShowsHorizontalScrollIndicator(false);
    view->body_->addSubview(view->kindList_);
    for (size_t index = 0; index < applicationKinds; ++index) {
        const auto kind = static_cast<ApplicationKind>(index);
        const auto button = makeCapsule(kindName(kind), kindRadius, kindColor());
        auto configuration = *button->configuration();
        configuration.titleFont = Font::systemFont(kindText);
        configuration.foregroundColor = Color::secondaryLabel();
        button->setConfiguration(configuration);
        button->addAction([self, kind](const auto &) { self->setKind(kind); }, ControlEvent::TouchUpInside);
        view->kindList_->addSubview(button);
        view->kinds_.push_back(button);
    }

    view->column_ = std::make_shared<View>();
    view->list_ = makeList();
    view->list_->setDelegate(view);
    view->column_->addSubview(view->list_);
    view->body_->addSubview(view->column_);
    view->separator_ = makeLine();
    view->list_->addSubview(view->separator_);
    view->nothing_ = std::make_shared<ContentUnavailableView>(ContentUnavailableConfiguration::search());
    view->list_->addSubview(view->nothing_);

    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(view, &LauncherView::tapped);
    view->addGestureRecognizer(tap);
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(view, &LauncherView::hovered);
    view->addGestureRecognizer(hover);
    view->setAlpha(0);
    return view;
}

LauncherView::~LauncherView() {
    if (source_) {
        source_->removeFromSuperview();
    }
}

LauncherView::Mode LauncherView::mode() const {
    if (browses_) {
        return Mode::All;
    }
    return field_->text().empty() && !kind_ && content_ == Content::Applications ? Mode::Bar : Mode::List;
}

LauncherView::Tile LauncherView::makeTile(size_t application) {
    const auto made = std::make_shared<TileButton>();
    made->focused = [this, self = made.get()] {
        const auto place =
            std::ranges::find(shown_, self, [](const Tile &each) { return each.button.get(); });
        if (place != shown_.end()) {
            select(static_cast<size_t>(place - shown_.begin()));
        }
    };
    const Tile tile{made, application};
    tile.button->setConfigurationUpdateHandler([this](const std::shared_ptr<Button> &button) {
        auto configuration = *button->configuration();
        const bool isPressed = hasRows_ && button->isHighlighted();
        configuration.foregroundColor = isPressed ? Color::white() : Color::label();
        configuration.backgroundColor = isPressed                                         ? accentColor()
                                        : button->isHighlighted() || button->isSelected() ? markColor()
                                                                                          : Color::clear();
        button->setConfiguration(configuration);
    });
    tile.button->addAction(
        [this, id = applications_[application].id](const auto &) { open(id); }, ControlEvent::TouchUpInside
    );
    style(tile);
    list_->addSubview(tile.button);
    return tile;
}

// A copy of the name, and of what is called, which takes this away.
void LauncherView::open(std::string id) {
    const bool isAnswer = id == answerIdentifier;
    const auto act = isAnswer ? handlers_.copy : handlers_.open;
    if (isAnswer && seconds_) {
        const auto start = handlers_.startTimer;
        start(*seconds_);
        return;
    }
    act(isAnswer ? std::string(applications_.back().name) : id);
}

void LauncherView::style(const Tile &tile) const {
    const Application &shown = applications_[tile.application];
    const double side = hasRows_ ? rowIcon : Application::iconSide;
    ButtonConfiguration configuration;
    configuration.title = shown.name;
    if (content_ == Content::Keys) {
        configuration.subtitle = shown.words;
    }
    configuration.titleFont = Font::systemFont(hasRows_ ? rowText : tileText);
    configuration.image =
        shown.icon
            ? Image::fromSource(shown.icon->source(), shown.icon->scale() * Application::iconSide / side)
            : Image::systemNamed(
                  showsClipboard()               ? clipboardSymbol
                  : showsKeys()                  ? keysSymbol
                  : shown.id == answerIdentifier ? (seconds_ ? timerSymbol : "calculator")
                                                 : applicationsSymbol,
                  ImageSymbolConfiguration::withPointSize(side * 2 / 3)
              );
    // One that is not as large is in the middle of its place, with the name where the others have it.
    const auto size = configuration.image->size();
    const double slack = (side - (hasRows_ ? size.width : size.height)) / 2;
    configuration.imagePlacement = hasRows_ ? ButtonImagePlacement::Leading : ButtonImagePlacement::Top;
    configuration.imagePadding = (hasRows_ ? rowGap : tileIconGap) + slack;
    configuration.contentInsets = hasRows_ ? ButtonInsets{0, rowPadding + slack, 0, rowPadding}
                                           : ButtonInsets{slack, tileGap, 0, tileGap};
    configuration.cornerRadius = hasRows_ ? cornerRadius - rowMargin : tileRadius;
    tile.button->setContentHorizontalAlignment(
        hasRows_ ? ButtonHorizontalAlignment::Leading : ButtonHorizontalAlignment::Center
    );
    tile.button->setConfiguration(configuration);
    tile.button->setNeedsUpdateConfiguration();
}

void LauncherView::setApplications(
    std::vector<Application> applications, const std::vector<std::string> &recent
) {
    select({});
    shown_.clear();
    for (const auto &tiles : {recent_, all_}) {
        for (const Tile &tile : tiles) {
            tile.button->removeFromSuperview();
        }
    }
    recent_.clear();
    all_.clear();
    applications_ = std::move(applications);
    if (handlers_.copy) {
        // The last one is what comes of a calculation, only there while one is typed.
        applications_.push_back({.id = answerIdentifier, .name = ""});
    }
    for (const std::string &id : recent) {
        const auto known = std::ranges::find(applications_, id, &Application::id);
        if (known != applications_.end() && recent_.size() < columns) {
            recent_.push_back(makeTile(static_cast<size_t>(known - applications_.begin())));
        }
    }
    for (size_t index = 0; index < applications_.size(); ++index) {
        all_.push_back(makeTile(index));
    }
    update();
}

void LauncherView::browse() {
    browses_ = true;
    field_->setPlaceholder(tr("Applications"));
    symbol_->setImage(
        Image::systemNamed(applicationsSymbol, ImageSymbolConfiguration::withPointSize(symbolSize))
    );
    update();
}

void LauncherView::setListsAll(bool isList) {
    listsAll_ = isList;
    std::vector<std::shared_ptr<MenuElement>> choices;
    for (const bool each : {false, true}) {
        const auto choice = Action::create(each ? tr("List") : tr("Grid"), [this, each](Action &) {
            if (each != listsAll_) {
                setListsAll(each);
                handlers_.keepList(each);
            }
        });
        choice->setState(each == isList ? MenuElementState::On : MenuElementState::Off);
        choices.push_back(choice);
    }
    more_->setMenu(Menu::create(std::move(choices)));
    update();
}

void LauncherView::showClipboard() {
    content_ = Content::Clipboard;
    symbol_->setImage(
        Image::systemNamed(clipboardSymbol, ImageSymbolConfiguration::withPointSize(symbolSize))
    );
    update();
}

void LauncherView::showKeys() {
    content_ = Content::Keys;
    symbol_->setImage(Image::systemNamed(keysSymbol, ImageSymbolConfiguration::withPointSize(symbolSize)));
    update();
}

void LauncherView::setKind(std::optional<ApplicationKind> kind) {
    kind_ = kind;
    update();
}

double LauncherView::placeKinds(const std::vector<size_t> &found, double width) {
    double x = margin;
    for (size_t index = 0; index < kinds_.size(); ++index) {
        // The island has only what is asked for.
        const bool isShown = !kind_ && !isOfIsland() && content_ == Content::Applications &&
                             std::ranges::any_of(found, [&](size_t each) {
                                 return applications_[each].kind == static_cast<ApplicationKind>(index);
                             });
        kinds_[index]->setHidden(!isShown);
        if (isShown) {
            const double own = std::ceil(kinds_[index]->sizeThatFits({width, kindHeight}).width);
            kinds_[index]->setFrame({x, 0, own, kindHeight});
            x += own + kindGap;
        }
    }
    kindList_->setHidden(x == margin);
    kindList_->setFrame({0, kindTop, width, kindHeight});
    kindList_->setContentSize({x - kindGap + margin, kindHeight});
    kindList_->setContentOffset({});
    return x == margin ? lineTop + 1 : kindTop + kindHeight;
}

void LauncherView::update() {
    const double scale = isOfIsland() ? islandScale : 1;
    const lightmorph::Size room{bounds().size.width / scale, bounds().size.height / scale};
    if (room.width <= 0) {
        return;
    }
    const Mode mode = this->mode();
    const bool isWhole = mode == Mode::All;
    const bool isGrid = isWhole && !listsAll_;
    const std::string text = field_->text();
    const bool isAll = isWhole && !kind_ && text.empty();
    const auto largest = isWhole ? largestGrid : largestList;
    const double width =
        std::min(isOfIsland() && !isWhole ? islandList : largest.width, room.width - 2 * margin);

    token_->setHidden(!kind_);
    double start = fieldStart;
    if (kind_) {
        token_->setText(kindName(*kind_));
        const double own = widthOf(*token_) + 2 * markRadius;
        token_->setFrame({start - markRadius, (barHeight - markHeight) / 2, own, markHeight});
        start += own;
    }
    more_->setHidden(!isWhole || !handlers_.keepList);
    const double end = margin + (more_->isHidden() ? 0 : matchSide + kindGap);
    field_->setContentInsets(start, end + matchSide + kindGap);
    field_->setPlaceholder(
        kind_              ? ""
        : isWhole          ? tr("Applications")
        : showsClipboard() ? tr("Clipboard")
        : showsKeys()      ? tr("Keybinds")
                           : tr("Search")
    );
    field_->setFrame({0, 0, width, barHeight});
    match_->setFrame({width - end - matchSide, (barHeight - matchSide) / 2, matchSide, matchSide});
    more_->setFrame({width - margin - matchSide, (barHeight - matchSide) / 2, matchSide, matchSide});
    line_->setFrame({margin, lineTop, width - 2 * margin, 1});
    line_->setHidden(false);

    select({});
    shown_.clear();
    for (const auto &tiles : {recent_, all_}) {
        for (const Tile &tile : tiles) {
            tile.button->setHidden(true);
        }
    }
    if (mode == Mode::Bar) {
        column_->setHidden(true);
        kindList_->setHidden(true);
        place({width, barHeight});
        return;
    }
    if (hasRows_ == isGrid) {
        hasRows_ = !isGrid;
        for (const auto &tiles : {recent_, all_}) {
            std::ranges::for_each(tiles, [this](const Tile &tile) { style(tile); });
        }
    }

    auto found = findApplications(applications_, text, kind_);
    const bool hasAnswer = !applications_.empty() && applications_.back().id == answerIdentifier;
    if (hasAnswer) {
        std::erase(found, applications_.size() - 1);
    }
    const double top = placeKinds(found, width);
    seconds_ = hasAnswer && !kind_ && handlers_.startTimer ? typedSeconds(text) : std::nullopt;
    if (const auto answer = seconds_              ? std::optional(lengthText(*seconds_) + tr(" Timer"))
                            : hasAnswer && !kind_ ? calculated(text)
                                                  : std::nullopt) {
        applications_.back().name = *answer;
        style(all_.back());
        found.insert(found.begin(), applications_.size() - 1);
    }
    const double pitch = (width - 2 * margin) / columns;
    double y = listInset;
    // In rows from this point on, which goes to where they end.
    const auto line = [&](const std::vector<Tile> &tiles) {
        for (size_t index = 0; index < tiles.size(); ++index) {
            const auto column = static_cast<double>(index % columns);
            const auto row = static_cast<double>(isGrid ? index / columns : index);
            const auto &button = tiles[index].button;
            button->setHidden(false);
            button->setFrame(
                isGrid
                    ? lightmorph::
                          Rect{margin + column * pitch + tileGap / 2, y + row * tilePitch, pitch - tileGap, tileHeight}
                    : lightmorph::Rect{rowMargin, y + row * rowPitch, width - 2 * rowMargin, rowHeight}
            );
            shown_.push_back(tiles[index]);
        }
        const auto count = tiles.size();
        y += isGrid ? static_cast<double>((count + columns - 1) / columns) * tilePitch
                    : static_cast<double>(count) * rowPitch;
    };
    const bool hasRecent = isAll && !recent_.empty();
    separator_->setHidden(!hasRecent);
    if (hasRecent) {
        line(recent_);
        separator_->setFrame({margin, y, width - 2 * margin, 1});
        y += 1 + separatorMargin;
    }
    std::vector<Tile> tiles;
    for (const size_t index : found) {
        tiles.push_back(all_[index]);
    }
    line(tiles);
    y += rowMargin;
    const bool isEmpty = found.empty() && (!text.empty() || content_ != Content::Applications);
    nothing_->setHidden(!isEmpty);
    if (isEmpty && isOfIsland()) {
        // It says so beside the text, and does not open for that.
        column_->setHidden(true);
        line_->setHidden(true);
        complete();
        place({width, barHeight});
        return;
    }
    if (isEmpty) {
        auto words = ContentUnavailableConfiguration::search(text);
        if (text.empty() && showsKeys()) {
            words = {};
            words.image = Image::systemNamed(keysSymbol);
            words.text = tr("No Keybinds");
            words.secondaryText = tr("Those of niri's configuration are here.");
        } else if (text.empty()) {
            words = {};
            words.image = Image::systemNamed(clipboardSymbol);
            words.text = tr("Nothing Copied");
            words.secondaryText = tr("What you copy is here for 8 hours.");
        }
        nothing_->setConfiguration(std::make_shared<ContentUnavailableConfiguration>(std::move(words)));
        y = largest.height - top;
        nothing_->setFrame({0, 0, width, y});
    }
    const double height = std::min(
        isWhole ? largest.height : std::min(top + y, largest.height),
        room.height * (isOfIsland() ? 1 : 1 - panelTop) - margin
    );
    column_->setHidden(false);
    column_->setFrame({0, top, width, std::max(height - top, 0.0)});
    list_->setFrame(column_->bounds());
    list_->setContentSize({width, y});
    list_->setContentOffset({});
    fade_.update(*column_, *list_, true);
    if (!shown_.empty() && (!isWhole || !text.empty())) {
        select(0);
    }
    place({width, height});
}

void LauncherView::place(lightmorph::Size size) {
    const auto room = bounds().size;
    if (isOfIsland()) {
        const double width = size.width * islandScale;
        const lightmorph::Rect frame{
            (room.width - width) / 2, handlers_.pill().origin.y, width, size.height * islandScale
        };
        if (isIn_) {
            animateCards(
                *this,
                [&] { setPanel(frame); },
                {},
                size.height * islandScale > panel_->bounds().size.height ? growth : shrinking
            );
        } else {
            View::performWithoutAnimation([&] { setPanel(frame); });
        }
        return;
    }
    const lightmorph::Rect frame{
        std::round((room.width - size.width) / 2), std::round(room.height * panelTop), size.width, size.height
    };
    const auto change = [&] {
        panel_->setFrame(frame);
        body_->setFrame({0, 0, size.width, size.height});
        browse_->setFrame({frame.origin.x + size.width + browseGap, frame.origin.y, barHeight, barHeight});
        browse_->setAlpha(mode() == Mode::Bar && isHovered_ ? 1 : 0);
    };
    if (isIn_) {
        animateCards(*this, change, {}, size.height > panel_->bounds().size.height ? growth : shrinking);
    } else {
        View::performWithoutAnimation(change);
    }
}

// Of the island, with all that it has as large as it.
void LauncherView::setPanel(const lightmorph::Rect &frame) {
    const auto [width, height] = frame.size;
    panel_->setFrame(frame);
    rim_->setFrame({0, 0, width, height});
    body_->setBounds({0, 0, width / islandScale, height / islandScale});
    body_->setCenter({width / 2, height / 2});
}

void LauncherView::select(std::optional<size_t> place) {
    if (selected_) {
        shown_[*selected_].button->setSelected(false);
    }
    selected_ = place;
    if (selected_) {
        const auto &button = shown_[*selected_].button;
        button->setSelected(true);
        // Out of the fade of the edges too.
        auto frame = button->frame();
        frame.origin.y -= frame.size.height / 2;
        frame.size.height *= 2;
        list_->scrollRectToVisible(frame, isIn_);
    }
    complete();
}

// It is beside the text and not in it, for the text to be what was typed.
void LauncherView::complete() {
    const std::string text = field_->text();
    const bool hasNothing = isOfIsland() && shown_.empty();
    const bool isShown = (selected_ || hasNothing) && !text.empty();
    completion_->setHidden(!isShown);
    match_->setHidden(true);
    if (!isShown) {
        return;
    }
    static const Application nothing;
    const Application &one = hasNothing ? nothing : applications_[shown_[*selected_].application];
    const auto rest = hasNothing ? std::nullopt : restOfName(one.name, text);
    completion_->setText(
        hasNothing                   ? tr(" — No Results")
        : one.id == answerIdentifier ? (seconds_ ? tr(" — Start Timer") : " = " + one.name)
        : rest                       ? *rest + (showsClipboard() ? tr(" — Copy")
                                                : showsKeys()    ? ""
                                                                 : tr(" — Open"))
                                     : " — " + one.name
    );
    match_->setImage(one.icon);
    match_->setHidden(!rest);
    Label typed;
    typed.setFont(field_->font());
    typed.setText(text);
    const auto room = field_->textRect();
    const double start = room.origin.x + widthOf(typed) + 1;
    const double width =
        std::min(widthOf(*completion_) + markRadius, room.origin.x + room.size.width - start);
    completion_->setHidden(width < barHeight);
    completion_->setFrame({start, (barHeight - markHeight) / 2, std::max(width, 0.0), markHeight});
}

bool LauncherView::press(const KeyEvent &event) {
    if (event.modifiers & ~uint32_t{CapsLock}) {
        return false;
    }
    const Mode mode = this->mode();
    switch (event.key) {
        case Key::Left:
        case Key::Right:
            if (mode != Mode::All || listsAll_) {
                return false;
            }
            move(event.key);
            return true;
        case Key::Up:
        case Key::Down:
            if (mode != Mode::Bar) {
                move(event.key);
            } else if (event.key == Key::Down) {
                browse();
            }
            return true;
        case Key::Delete:
            if (!kind_ || field_->selectedTextRange() != TextRange{}) {
                return false;
            }
            setKind({});
            return true;
        case Key::Return:
            // One that is held from before is not for this.
            if (selected_ && !event.repeats) {
                open(*selected());
            }
            return true;
        default:
            return false;
    }
}

void LauncherView::move(Key key) {
    if (shown_.empty() || !selected_) {
        select(shown_.empty() ? std::nullopt : std::optional<size_t>(0));
        return;
    }
    const size_t from = *selected_;
    size_t to = from;
    if (key == Key::Left || key == Key::Right) {
        to = key == Key::Right ? std::min(from + 1, shown_.size() - 1) : from - std::min<size_t>(from, 1);
    } else {
        const auto origin = shown_[from].button->frame().origin;
        // The nearest row that way, and in it the nearest one.
        std::pair<double, double> nearest{INFINITY, INFINITY};
        for (size_t index = 0; index < shown_.size(); ++index) {
            const auto other = shown_[index].button->frame().origin;
            const double down = (other.y - origin.y) * (key == Key::Down ? 1 : -1);
            const std::pair distance{down, std::abs(other.x - origin.x)};
            if (down > 0 && distance < nearest) {
                nearest = distance;
                to = index;
            }
        }
    }
    select(to);
}

void LauncherView::cancel() {
    if (field_->text().empty() && !kind_) {
        handlers_.close();
        return;
    }
    field_->setText("");
    setKind({});
}

void LauncherView::enter(lightmorph::Size room) {
    // The header lays itself out all the time, and what was scrolled has to stay.
    const bool isResized = bounds().size.width != room.width || bounds().size.height != room.height;
    setFrame({0, 0, room.width, room.height});
    if (isResized || !isIn_) {
        View::performWithoutAnimation([this] { update(); });
    }
    if (!isIn_) {
        isIn_ = true;
        field_->becomeFirstResponder();
        if (isOfIsland()) {
            // It is over the pill, as the pill is, and grows from there.
            const auto frame = panel_->frame();
            View::performWithoutAnimation([this] {
                setPanel(handlers_.pill());
                setAlpha(1);
            });
            animateCards(
                *this,
                [&] {
                    setPanel(frame);
                    body_->setAlpha(1);
                    rim_->setAlpha(1);
                },
                {},
                islandGrowth
            );
            return;
        }
        View::animate(fade, [this] { setAlpha(1); });
    }
}

void LauncherView::leave(std::function<void()> completion) {
    isIn_ = false;
    setUserInteractionEnabled(false);
    field_->resignFirstResponder();
    if (isOfIsland()) {
        animateCards(
            *this,
            [this] {
                setPanel(handlers_.pill());
                body_->setAlpha(0);
                rim_->setAlpha(0);
            },
            {},
            islandGrowth
        );
        // The pill may have something else by now, as a timer, which is seen as soon as this is as small.
        const bool isStill = traitCollection().accessibilityReduceMotion;
        View::animate(
            fade,
            isStill ? 0 : islandGrowth * 0.7,
            {},
            [this] { setAlpha(0); },
            [completion = std::move(completion)](bool) { completion(); }
        );
        return;
    }
    View::animate(
        fade, [this] { setAlpha(0); }, [completion = std::move(completion)](bool) { completion(); }
    );
}

void LauncherView::hovered(HoverGestureRecognizer &gesture) {
    if (gesture.state() == GestureState::Changed && !isHovered_ && !isOfIsland()) {
        isHovered_ = true;
        View::animate(fade, [this] { browse_->setAlpha(mode() == Mode::Bar ? 1 : 0); });
    }
}

void LauncherView::tapped(TapGestureRecognizer &gesture) {
    const auto point = gesture.locationInView(shared_from_this());
    if (gesture.state() == GestureState::Ended && point && hitTest(*point).get() == this) {
        handlers_.close();
    }
}

std::vector<std::string> LauncherView::shown() const {
    std::vector<std::string> ids;
    for (const Tile &tile : shown_) {
        ids.push_back(applications_[tile.application].id);
    }
    return ids;
}

std::optional<std::string> LauncherView::selected() const {
    return selected_ ? std::optional(applications_[shown_[*selected_].application].id) : std::nullopt;
}

} // namespace dewmorph
