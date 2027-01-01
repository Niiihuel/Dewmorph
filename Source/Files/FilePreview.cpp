//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FilePreview.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Appearance/Accent.h"
#include "Morphglass/Views/Button/Button.h"
#include "Activity/ActivityRows.h"
#include "Files/FileChanges.h"
#include "Files/FilesParts.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TextView/TextView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <glib.h>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Rect;
using lightmorph::Size;

constexpr double largestSide = 1600;
constexpr size_t mostText = 64 << 10;
constexpr double iconSide = 128;
constexpr double pictureRadius = 6;
constexpr double textRadius = 8;
constexpr double margin = 20;
// Measured on the preview pane of the Finder.
constexpr double pictureMargin = 32;
constexpr double columnMargin = 13.5;
constexpr double paneWide = 250;
constexpr double paneMargin = 9;
constexpr double paneIcon = 50;
constexpr double factHeight = 23;
constexpr double factTitle = 74;
constexpr double tagsHeight = 47;
// Of the actions.
constexpr double actionsHeight = 70;
constexpr double actionStep = 76;
constexpr double actionWidth = 72;
constexpr double mostColumnPicture = 248;
constexpr double leastColumnPicture = 80;
constexpr double columnGap = 39;
constexpr Size textSize{620, 700};

// Measured on the quick look of the Finder.
constexpr double panelRadius = 22;
constexpr double headerHeight = 38;
constexpr double panelInset = 5;
constexpr double panelMargin = 26;
constexpr double fullMargin = 8;
constexpr double leastPanel = 420;
constexpr double discSide = 14;
constexpr double discSymbol = 7;
// What is pressed of a disc.
constexpr double discReach = 20;
constexpr double firstDisc = 18;
constexpr double discStep = 20;
constexpr double nameStart = 51;
constexpr Size toolSize{34, 26};
constexpr double toolStep = 40;
constexpr double toolMargin = 7;
constexpr double toolSymbol = 14;
constexpr double openPadding = 12.5;
constexpr double bigIcon = 256;
constexpr double bigMargin = 20;
constexpr double bigText = 298;
constexpr double leastBigText = 200;
constexpr double bigHeight = 328;
constexpr double bigNameTop = 128;

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, const Color &color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    label->setLineBreakMode(LineBreakMode::TruncatingMiddle);
    return label;
}

Size fitted(Size content, Size room) {
    if (content.width <= 0 || content.height <= 0) {
        return {};
    }
    // One that is small is not made larger than it is.
    const double scale = std::min({room.width / content.width, room.height / content.height, 1.0});
    return {std::floor(content.width * scale), std::floor(content.height * scale)};
}

} // namespace

FilePreview::Content FilePreview::read(const FileEntry &entry) {
    Content content;
    const auto details = readDetails(entry.uri);
    content.created = details.created;
    content.opened = details.opened;
    if (!entry.picture.empty()) {
        const auto picture = loadImage(entry.picture, largestSide);
        // A thumbnail, as that of a film, is not as large as what it is of.
        g_autofree char *path = g_filename_from_uri(entry.uri.c_str(), nullptr, nullptr);
        if (picture && path && entry.picture == path) {
            content.pixels = picture->size();
        }
        content.picture = shrunk(picture, largestSide);
    }
    if (!content.picture) {
        content.text = readText(entry.uri, mostText);
    }
    return content;
}

std::shared_ptr<FilePreview> FilePreview::create(Handlers handlers, Facts facts, Actions actions) {
    std::shared_ptr<FilePreview> preview(new FilePreview);
    preview->handlers_ = std::move(handlers);
    preview->facts_ = facts;
    preview->shade_ = std::make_shared<View>();
    preview->shade_->setBackgroundColor(Color::white());
    preview->shade_->layer()->setCornerRadius(pictureRadius);
    preview->shade_->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
    preview->shade_->layer()->setShadowOpacity(0.2F);
    preview->shade_->layer()->setShadowRadius(6);
    preview->shade_->layer()->setShadowOffset({0, 2});
    preview->addSubview(preview->shade_);
    preview->picture_ = std::make_shared<ImageView>();
    preview->picture_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    preview->picture_->setTintColor(Color::secondaryLabel());
    preview->addSubview(preview->picture_);
    preview->text_ = std::make_shared<TextView>();
    preview->text_->setEditable(false);
    preview->text_->setFont(Font::systemFont(12));
    preview->text_->setTextColor(Color::label());
    preview->text_->setTextContainerInset({14, 14, 14, 14});
    preview->text_->setBackgroundColor(Color::quaternarySystemFill());
    preview->text_->layer()->setCornerRadius(textRadius);
    preview->text_->setHidden(true);
    preview->addSubview(preview->text_);
    if (facts == Facts::None) {
        return preview;
    }
    preview->pane_ = std::make_shared<View>();
    preview->pane_->setBackgroundColor(windowSide());
    preview->addSubview(preview->pane_);
    preview->icon_ = std::make_shared<ImageView>();
    preview->icon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    preview->icon_->setTintColor(Color::secondaryLabel());
    preview->addSubview(preview->icon_);
    preview->name_ = makeLabel(15, FontWeight::Semibold, Color::label());
    preview->kind_ = makeLabel(13, FontWeight::Regular, Color::secondaryLabel());
    preview->factsTitle_ = makeLabel(13, FontWeight::Semibold, Color::label());
    preview->factsTitle_->setText(tr("Information"));
    preview->tagsTitle_ = makeLabel(13, FontWeight::Semibold, Color::label());
    preview->tagsTitle_->setText(tr("Tags"));
    preview->tags_ = makeLabel(12, FontWeight::Regular, Color::secondaryLabel());
    for (const auto &label :
         {preview->name_, preview->kind_, preview->factsTitle_, preview->tagsTitle_, preview->tags_}) {
        preview->addSubview(label);
    }
    for (const char *title : {tr("Created"), tr("Modified"), tr("Last Opened"), tr("Dimensions")}) {
        preview->titles_.push_back(makeLabel(11, FontWeight::Medium, Color::secondaryLabel()));
        preview->titles_.back()->setText(title);
        preview->values_.push_back(makeLabel(11, FontWeight::Semibold, Color::label()));
        preview->values_.back()->setTextAlignment(TextAlignment::Right);
        preview->lines_.push_back(std::make_shared<View>());
        preview->lines_.back()->setBackgroundColor(windowLine());
        preview->addSubview(preview->titles_.back());
        preview->addSubview(preview->values_.back());
        preview->addSubview(preview->lines_.back());
    }
    preview->addActions(std::move(actions));
    return preview;
}

void FilePreview::addActions(Actions actions) {
    actions_ = std::make_shared<View>();
    actions_->setBackgroundColor(windowContent());
    const auto line = std::make_shared<View>();
    line->setBackgroundColor(windowLine());
    actions_->addSubview(line);
    addSubview(actions_);
    const auto add = [&](const char *title, const char *image) {
        const auto button = std::make_shared<Button>();
        button->setAccessibilityLabel(title);
        const auto icon = makeSymbol(image, 14, Color::secondaryLabel());
        icon->setUserInteractionEnabled(false);
        icon->setFrame({0, 0, actionWidth, 20});
        button->addSubview(icon);
        const auto label = makeLabel(11, FontWeight::Medium, Color::secondaryLabel());
        label->setText(title);
        label->setTextAlignment(TextAlignment::Center);
        label->setUserInteractionEnabled(false);
        label->setFrame({0, 23, actionWidth, 18});
        button->addSubview(label);
        actions_->addSubview(button);
        return button;
    };
    markup_ = add(tr("Markup"), "pencil.tip.circle");
    markup_->addAction(
        [act = std::move(actions.markup)](const auto &) { act(); }, ControlEvent::TouchUpInside
    );
    more_ = add(tr("More…"), "ellipsis.circle");
    more_->setShowsMenuAsPrimaryAction(true);
    info_ = std::make_shared<Button>();
    info_->setTitle(tr("Show More"));
    info_->setTitleFontSize(11);
    info_->setTitleColor(accentColor());
    info_->setContentHorizontalAlignment(ButtonHorizontalAlignment::Right);
    info_->addAction([act = std::move(actions.info)](const auto &) { act(); }, ControlEvent::TouchUpInside);
    addSubview(info_);
}

void FilePreview::setMenu(std::shared_ptr<Menu> menu) {
    more_->setMenu(std::move(menu));
}

void FilePreview::layoutActions(Rect row) {
    actions_->setFrame(row);
    actions_->subviews().front()->setFrame({0, 0, row.size.width, 0.5});
    const bool hasBoth = !markup_->isHidden();
    const double middle = row.size.width / 2;
    markup_->setFrame({middle - (actionStep + actionWidth) / 2, 14, actionWidth, 42});
    more_->setFrame({middle + (hasBoth ? actionStep : 0) / 2 - actionWidth / 2, 14, actionWidth, 42});
}

void FilePreview::show(const FileEntry &entry) {
    if (entry == entry_) {
        return;
    }
    // What was seen of the same file stays until there is something newer.
    if (entry.uri != entry_.uri) {
        content_ = {};
    }
    entry_ = entry;
    update();
    handlers_.load(entry, [self = weak_from_this(), this, number = ++loading_](Content content) {
        if (self.lock() && number == loading_) {
            content_ = std::move(content);
            update();
        }
    });
}

void FilePreview::setFills(double radius) {
    radius_ = radius;
    shade_->setBackgroundColor(Color::clear());
    shade_->layer()->setShadowOpacity(0);
    // The first one that is there: the kit does not know the other names that fontconfig has for them.
    for (const char *family :
         {"SF Mono",
          "Adwaita Mono",
          "JetBrains Mono",
          "DejaVu Sans Mono",
          "Noto Sans Mono",
          "Liberation Mono"}) {
        if (const auto font = Font::ofFamily(family, 11)) {
            text_->setFont(*font);
            break;
        }
    }
    text_->setTextContainerInset({6, 7, 6, 7});
    text_->setBackgroundColor(windowContent());
    text_->layer()->setCornerRadius(radius);
    text_->setClipsToBounds(true);
}

void FilePreview::clear() {
    ++loading_;
    entry_ = {};
    content_ = {};
    update();
}

void FilePreview::updateLook() {
    if (!content_.picture && !entry_.uri.empty()) {
        picture_->setImage(handlers_.look(entry_, false));
    }
}

void FilePreview::update() {
    const bool isEmpty = entry_.uri.empty();
    const bool isText = !content_.picture && !content_.text.empty();
    picture_->setImage(
        isEmpty || isText  ? nullptr
        : content_.picture ? content_.picture
                           : handlers_.look(entry_, false)
    );
    shade_->setHidden(!content_.picture);
    text_->setHidden(!isText);
    if (isText && text_->text() != content_.text) {
        text_->setText(content_.text);
        text_->setContentOffset({0, 0}, false);
    }
    if (facts_ == Facts::None) {
        setNeedsLayout();
        return;
    }
    icon_->setImage(isEmpty ? nullptr : handlers_.look(entry_, false));
    name_->setText(entry_.name);
    kind_->setText(
        entry_.isFolder || isEmpty ? entry_.kind : entry_.kind + " - " + fileSizeText(entry_.size)
    );
    std::string tags;
    for (const std::string &tag : entry_.tags) {
        tags += (tags.empty() ? "" : ", ") + tr(tag);
    }
    tags_->setText(tags.empty() ? tr("No Tags") : tags);
    const int64_t now = std::time(nullptr);
    values_[0]->setText(dateText(content_.created, now));
    values_[1]->setText(dateText(entry_.modified, now));
    values_[2]->setText(dateText(content_.opened, now));
    const auto pixels = content_.pixels;
    values_[3]->setText(
        pixels.width > 0
            ? std::to_string(std::lround(pixels.width)) + " × " + std::to_string(std::lround(pixels.height))
            : ""
    );
    for (const auto &label : {factsTitle_, tagsTitle_, tags_}) {
        label->setHidden(isEmpty);
    }
    actions_->setHidden(isEmpty);
    info_->setHidden(isEmpty);
    // Only of a picture that the one that writes on them can open.
    markup_->setHidden(!entry_.type.starts_with("image/") || !entry_.uri.starts_with("file:"));
    // The last one is only of pictures, and has no line under it.
    for (size_t index = 0; index < titles_.size(); ++index) {
        const bool isThere = !isEmpty && !values_[index]->text().empty();
        titles_[index]->setHidden(!isThere);
        values_[index]->setHidden(!isThere);
        lines_[index]->setHidden(
            !isThere || index + 1 == titles_.size() || values_[index + 1]->text().empty()
        );
    }
    setNeedsLayout();
}

void FilePreview::setEdges(double above, double foot) {
    above_ = above;
    foot_ = foot;
    setNeedsLayout();
}

double FilePreview::paneWidth() const {
    return facts_ == Facts::Beside && bounds().size.width > 2 * paneWide ? paneWide : 0;
}

Size FilePreview::sizeThatFits(Size room) const {
    if (content_.picture) {
        return fitted(content_.picture->size(), room);
    }
    if (!content_.text.empty()) {
        return {std::min(room.width, textSize.width), std::min(room.height, textSize.height)};
    }
    return {std::min(room.width, 360.0), std::min(room.height, 230.0)};
}

void FilePreview::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double pane = paneWidth();
    const bool isBelow = facts_ != Facts::None && pane == 0;
    const double factsHeight = 70 + factHeight * static_cast<double>(titles_.size()) + tagsHeight;
    const double side = facts_ == Facts::None ? 0 : isBelow ? columnMargin : pictureMargin;
    const double top = facts_ == Facts::None ? 0 : isBelow ? margin : pictureMargin;
    // In a column what is told comes at the same height for all of them, over the foot.
    const double foot = size.height - foot_ - (isBelow ? actionsHeight : 0);
    const double end =
        isBelow ? std::clamp(foot - columnGap - factsHeight, leastColumnPicture, mostColumnPicture) : foot;
    const Rect room{side, top, std::max(0.0, size.width - pane - 2 * side), std::max(0.0, end - top)};
    const Size icon{std::min(iconSide, room.size.width), std::min(iconSide, room.size.height)};
    const Size shown = content_.picture ? fitted(content_.picture->size(), room.size) : icon;
    const Rect frame{
        std::round(room.origin.x + (room.size.width - shown.width) / 2),
        std::round(room.origin.y + (room.size.height - shown.height) / 2),
        shown.width,
        shown.height
    };
    picture_->setFrame(frame);
    picture_->layer()->setCornerRadius(content_.picture ? radius_.value_or(pictureRadius) : 0);
    picture_->setClipsToBounds(content_.picture != nullptr);
    shade_->setFrame(frame);
    text_->setFrame(room);
    if (facts_ == Facts::None) {
        return;
    }
    pane_->setHidden(pane == 0);
    icon_->setHidden(pane == 0);
    const double start = size.width - pane;
    pane_->setFrame({start, -above_, pane, size.height + above_});
    icon_->setFrame({start + paneMargin, 19, paneIcon, paneIcon});
    layoutActions(
        {pane > 0 ? start : 0, size.height - actionsHeight, pane > 0 ? pane : size.width, actionsHeight}
    );
    if (pane > 0) {
        layoutFacts({start + paneMargin, 0, pane - 2 * paneMargin, size.height}, paneIcon + 9, 40);
        return;
    }
    layoutFacts({room.origin.x, end + columnGap - 24.5, room.size.width, size.height}, 0, 24);
}

// The name begins after `indent`, where its icon is, and after what it is there is `gap`.
void FilePreview::layoutFacts(Rect room, double indent, double gap) {
    const double start = room.origin.x;
    const double width = room.size.width;
    double y = room.origin.y + 24.5;
    name_->setFrame({start + indent, y, std::max(0.0, width - indent), 20});
    y += 22;
    kind_->setFrame({start + indent, y, std::max(0.0, width - indent), 18});
    y += gap;
    factsTitle_->setFrame({start, y, width, 18});
    info_->setFrame({start + width / 2, y, width / 2, 18});
    y += 24;
    for (size_t index = 0; index < titles_.size(); ++index) {
        if (titles_[index]->isHidden()) {
            continue;
        }
        titles_[index]->setFrame({start, y, std::min(factTitle, width), 16});
        values_[index]->setFrame({start + factTitle, y, std::max(0.0, width - factTitle), 16});
        lines_[index]->setFrame({start, y + 19, width, 0.5});
        y += factHeight;
    }
    y += 7;
    tagsTitle_->setFrame({start, y, width, 18});
    tags_->setFrame({start, y + 23, width, 17});
}

// MARK: Quick Look

std::shared_ptr<QuickLook> QuickLook::create(FilePreview::Handlers handlers, Handlers actions) {
    std::shared_ptr<QuickLook> look(new QuickLook);
    look->actions_ = std::move(actions);
    look->build(std::move(handlers));
    return look;
}

void QuickLook::build(FilePreview::Handlers handlers) {
    setAccessibilityLabel(tr("Quick Look"));
    panel_ = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    panel_->setContinuousCornerRadius(panelRadius);
    addSubview(panel_);
    const auto content = panel_->contentView();
    const Color ink = Color::label().withAlphaComponent(0.7F);
    const auto disc = [&](const char *label, const char *symbol, std::function<void()> act) {
        const auto made = std::make_shared<Control>();
        made->setAccessibilityLabel(label);
        made->addAction([act = std::move(act)](const auto &) { act(); }, ControlEvent::TouchUpInside);
        const auto ground = std::make_shared<View>();
        ground->setUserInteractionEnabled(false);
        ground->setBackgroundColor(Color::label().withAlphaComponent(0.55F));
        ground->layer()->setCornerRadius(discSide / 2);
        const double inset = (discReach - discSide) / 2;
        ground->setFrame({inset, inset, discSide, discSide});
        const auto mark = makeSymbol(symbol, discSymbol, windowContent());
        mark->setFrame(ground->bounds());
        ground->addSubview(mark);
        made->addSubview(ground);
        content->addSubview(made);
        return made;
    };
    close_ = disc(tr("Close"), "xmark", actions_.close);
    full_ = disc(tr("Full Screen"), "arrow.up.left.and.arrow.down.right", [this] { setFull(!isFull_); });
    const auto tool = [&](const char *label, const char *symbol) {
        const auto made = std::make_shared<Button>();
        made->setAccessibilityLabel(label);
        const auto image = makeSymbol(symbol, toolSymbol, ink);
        image->setUserInteractionEnabled(false);
        image->setFrame({0, 0, toolSize.width, toolSize.height});
        made->addSubview(image);
        content->addSubview(made);
        return made;
    };
    markup_ = tool(tr("Markup"), "pencil.tip.circle");
    markup_->addAction([this](const auto &) { actions_.markup(); }, ControlEvent::TouchUpInside);
    turn_ = tool(tr("Rotate Left"), "rotate.left");
    turn_->addAction([this](const auto &) { actions_.turn(); }, ControlEvent::TouchUpInside);
    share_ = tool(tr("Share"), "square.and.arrow.up");
    share_->setShowsMenuAsPrimaryAction(true);
    open_ = std::make_shared<Control>();
    open_->setBackgroundColor(Color::tertiarySystemFill());
    open_->layer()->setCornerRadius(toolSize.height / 2);
    open_->addAction([this](const auto &) { actions_.open(); }, ControlEvent::TouchUpInside);
    content->addSubview(open_);
    openText_ = makeLabel(13, FontWeight::Regular, Color::label());
    openText_->setTextAlignment(TextAlignment::Center);
    open_->addSubview(openText_);
    name_ = makeLabel(13, FontWeight::Semibold, Color::label());
    title_ = makeLabel(22, FontWeight::Bold, Color::label());
    facts_ = makeLabel(13, FontWeight::Regular, Color::secondaryLabel());
    modified_ = makeLabel(13, FontWeight::Regular, Color::secondaryLabel());
    for (const auto &label : {name_, title_, facts_, modified_}) {
        content->addSubview(label);
    }
    icon_ = std::make_shared<ImageView>();
    icon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    icon_->setTintColor(Color::secondaryLabel());
    content->addSubview(icon_);
    look_ = handlers.look;
    // The panel is as large as what is in it, which comes later.
    handlers.load = [load = handlers.load,
                     self = std::weak_ptr(std::static_pointer_cast<QuickLook>(shared_from_this()))](
                        const FileEntry &entry, const std::function<void(FilePreview::Content)> &done
                    ) {
        load(entry, [self, done](FilePreview::Content loaded) {
            done(std::move(loaded));
            if (const auto look = self.lock()) {
                look->resize();
            }
        });
    };
    preview_ = FilePreview::create(std::move(handlers), FilePreview::Facts::None);
    preview_->setFills(panelRadius - panelInset);
    content->addSubview(preview_);
}

void QuickLook::resize() {
    View::animate(0.22, [&] {
        setNeedsLayout();
        layoutIfNeeded();
    });
}

void QuickLook::setFull(bool isFull) {
    isFull_ = isFull;
    resize();
}

bool QuickLook::hasContent() const {
    return preview_->content().picture || !preview_->content().text.empty();
}

void QuickLook::updateLook() {
    preview_->updateLook();
    icon_->setImage(look_(preview_->entry(), false));
}

void QuickLook::show(const FileEntry &entry) {
    const bool isOther = entry.uri != preview_->entry().uri;
    name_->setText(entry.name);
    title_->setText(entry.name);
    icon_->setImage(look_(entry, false));
    modified_->setText(tr("Last modified ") + dateText(entry.modified, std::time(nullptr)));
    if (!entry.isFolder) {
        facts_->setText(fileSizeText(entry.size));
    } else if (isOther) {
        facts_->setText(tr("Calculating…"));
    }
    const std::string program = entry.isFolder ? "" : actions_.program(entry);
    open_->setHidden(program.empty());
    openText_->setText(tr("Open with %1", {program}));
    open_->setAccessibilityLabel(openText_->text());
    const bool isPicture = entry.type.starts_with("image/") && entry.uri.starts_with("file:");
    markup_->setHidden(!isPicture);
    turn_->setHidden(!canTurn(entry.type));
    share_->setMenu(actions_.share());
    preview_->show(entry);
    if (isOther) {
        actions_.measure(entry, [self = weak_from_this(), this, uri = entry.uri](const std::string &text) {
            if (self.lock() && uri == preview_->entry().uri) {
                facts_->setText(text);
                resize();
            }
        });
    }
    setNeedsLayout();
}

void QuickLook::place(Rect from) {
    const auto bounds = panel_->bounds().size;
    const double scale = std::clamp(from.size.width / std::max(1.0, bounds.width), 0.05, 1.0);
    const auto center = panel_->center();
    lightmorph::Transform3D transform;
    transform.m11 = transform.m22 = scale;
    transform.m41 = from.origin.x + from.size.width / 2 - center.x;
    transform.m42 = from.origin.y + from.size.height / 2 - center.y;
    panel_->setTransform(transform);
    panel_->setAlpha(0);
}

void QuickLook::appear(Rect from) {
    layoutIfNeeded();
    View::performWithoutAnimation([&] { place(from); });
    View::animateSpring(0.32, 0.1, 0, 0, {}, [&] {
        panel_->setTransform({});
        panel_->setAlpha(1);
    });
}

void QuickLook::disappear(Rect to, std::function<void()> done) {
    setUserInteractionEnabled(false);
    View::animate(0.18, [&] { place(to); }, [done = std::move(done)](bool) { done(); });
}

void QuickLook::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double around = isFull_ ? fullMargin : panelMargin;
    const Size most{std::max(0.0, size.width - 2 * around), std::max(0.0, size.height - 2 * around)};
    const bool isSeen = hasContent();
    Size panel = most;
    if (!isFull_ && isSeen) {
        const Size content = preview_->sizeThatFits(
            {std::max(0.0, most.width - 2 * panelInset),
             std::max(0.0, most.height - headerHeight - panelInset)}
        );
        panel = {
            std::min(std::max(content.width + 2 * panelInset, leastPanel), most.width),
            content.height + headerHeight + panelInset
        };
    } else if (!isFull_) {
        double text = leastBigText;
        for (const auto &label : {title_, facts_, modified_}) {
            text = std::max(text, std::ceil(label->sizeThatFits({}).width));
        }
        panel = {std::min(bigText + text + bigMargin, most.width), std::min(bigHeight, most.height)};
    }
    // A frame has no meaning while it is on its way.
    panel_->setBounds({0, 0, panel.width, panel.height});
    panel_->setCenter(
        {std::round((size.width - panel.width) / 2) + panel.width / 2,
         std::round((size.height - panel.height) / 2) + panel.height / 2}
    );
    const double middle = headerHeight / 2;
    close_->setFrame({firstDisc - discReach / 2, middle - discReach / 2, discReach, discReach});
    full_->setFrame({firstDisc + discStep - discReach / 2, middle - discReach / 2, discReach, discReach});
    const double top = middle - toolSize.height / 2;
    double end = panel.width - toolMargin;
    if (!open_->isHidden()) {
        // A name that is long leaves the others their place.
        const double text = std::min(
            std::ceil(openText_->sizeThatFits({}).width) + 2 * openPadding,
            std::max(0.0, panel.width - nameStart - 4 * toolStep)
        );
        open_->setFrame({end - text, top, text, toolSize.height});
        openText_->setFrame({openPadding, 0, std::max(0.0, text - 2 * openPadding), toolSize.height});
        end -= text + toolStep - toolSize.width;
    }
    for (const auto &each : {share_, turn_, markup_}) {
        if (!each->isHidden()) {
            each->setFrame({end - toolSize.width, top, toolSize.width, toolSize.height});
            end -= toolStep;
        }
    }
    name_->setHidden(!isSeen);
    name_->setFrame({nameStart, 0, std::max(0.0, end - nameStart), headerHeight});
    preview_->setHidden(!isSeen);
    preview_->setFrame(
        {panelInset,
         headerHeight,
         std::max(0.0, panel.width - 2 * panelInset),
         std::max(0.0, panel.height - headerHeight - panelInset)}
    );
    for (const std::shared_ptr<View> &each :
         std::initializer_list<std::shared_ptr<View>>{icon_, title_, facts_, modified_}) {
        each->setHidden(isSeen);
    }
    // In the middle of a panel that is larger than it needs.
    const double down = (panel.height - bigHeight) / 2;
    const double side = std::min({bigIcon, std::max(0.0, panel.height - headerHeight), panel.width / 2});
    icon_->setFrame({bigMargin, std::round(headerHeight / 2 + (panel.height - side) / 2) - 7, side, side});
    const double start = bigMargin + side + bigText - bigMargin - bigIcon;
    const double width = std::max(0.0, panel.width - start - bigMargin);
    title_->setFrame({start, bigNameTop + down, width, 28});
    facts_->setFrame({start, bigNameTop + down + 35, width, 18});
    modified_->setFrame({start, bigNameTop + down + 57, width, 18});
}

} // namespace dewmorph
