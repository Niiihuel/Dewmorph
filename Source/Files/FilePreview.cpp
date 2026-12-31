//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FilePreview.h"
#include "Activity/ActivityRows.h"
#include "Files/FilesParts.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TextView/TextView.h"
#include <algorithm>
#include <cmath>
#include <ctime>

namespace dewmorph {
namespace {
using namespace morphglass;
using lightmorph::Rect;
using lightmorph::Size;

constexpr double iconSide = 128;
constexpr double pictureRadius = 6;
constexpr double textRadius = 8;
constexpr double margin = 20;
constexpr double factHeight = 19;
constexpr double factTitle = 74;
constexpr double besideWidth = 230;
constexpr Size textSize{620, 700};

constexpr double panelRadius = 16;
constexpr double headerHeight = 48;
constexpr double panelMargin = 26;
constexpr double buttonSide = 28;
constexpr double leastPanel = 320;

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

std::shared_ptr<FilePreview> FilePreview::create(Handlers handlers, Facts facts) {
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
    preview->name_ = makeLabel(15, FontWeight::Bold, Color::label());
    preview->name_->setNumberOfLines(2);
    preview->kind_ = makeLabel(12, FontWeight::Regular, Color::secondaryLabel());
    for (const auto &label : {preview->name_, preview->kind_}) {
        label->setHidden(facts == Facts::None);
        preview->addSubview(label);
    }
    for (const char *title : {tr("Modified"), tr("Size"), tr("Tags")}) {
        preview->titles_.push_back(makeLabel(11, FontWeight::Regular, Color::secondaryLabel()));
        preview->titles_.back()->setText(title);
        preview->values_.push_back(makeLabel(11, FontWeight::Regular, Color::label()));
        preview->values_.back()->setTextAlignment(TextAlignment::Right);
        for (const auto &label : {preview->titles_.back(), preview->values_.back()}) {
            label->setHidden(facts == Facts::None);
            preview->addSubview(label);
        }
    }
    return preview;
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
    name_->setText(entry_.name);
    kind_->setText(entry_.kind);
    std::string tags;
    for (const std::string &tag : entry_.tags) {
        tags += (tags.empty() ? "" : ", ") + tr(tag);
    }
    values_[0]->setText(dateText(entry_.modified, std::time(nullptr)));
    values_[1]->setText(entry_.isFolder ? "--" : fileSizeText(entry_.size));
    values_[2]->setText(tags.empty() ? "--" : tags);
    for (const auto *all : {&titles_, &values_}) {
        for (const auto &label : *all) {
            label->setHidden(isEmpty || facts_ == Facts::None);
        }
    }
    setNeedsLayout();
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
    const bool isBeside = facts_ == Facts::Beside && size.width > 2 * besideWidth;
    const bool isBelow = facts_ != Facts::None && !isBeside;
    const double factsHeight = 48 + factHeight * static_cast<double>(titles_.size());
    const double edge = facts_ == Facts::None ? 0 : margin;
    const Rect room{
        edge,
        edge,
        std::max(0.0, size.width - 2 * edge - (isBeside ? besideWidth : 0)),
        std::max(0.0, size.height - 2 * edge - (isBelow ? factsHeight + margin : 0))
    };
    const auto image = picture_->image();
    const Size icon{std::min(iconSide, room.size.width), std::min(iconSide, room.size.height)};
    const Size shown = content_.picture ? fitted(content_.picture->size(), room.size) : icon;
    // In a column it is at the top, over its name.
    const double top = isBelow ? room.origin.y : room.origin.y + (room.size.height - shown.height) / 2;
    const Rect frame{
        std::round(room.origin.x + (room.size.width - shown.width) / 2),
        std::round(top),
        shown.width,
        shown.height
    };
    picture_->setFrame(frame);
    picture_->layer()->setCornerRadius(content_.picture ? pictureRadius : 0);
    picture_->setClipsToBounds(content_.picture != nullptr);
    shade_->setFrame(frame);
    text_->setFrame(room);
    const double width = isBeside ? besideWidth - margin : room.size.width;
    const double start = isBeside ? size.width - besideWidth : room.origin.x;
    const double end =
        text_->isHidden() ? frame.origin.y + frame.size.height : room.origin.y + room.size.height;
    double y = isBeside ? std::max(edge, (size.height - factsHeight) / 2) : end + margin;
    const double nameHeight = std::ceil(name_->sizeThatFits({width, 60}).height);
    name_->setFrame({start, y, width, nameHeight});
    y += nameHeight + 2;
    kind_->setFrame({start, y, width, 16});
    y += 16 + 10;
    for (size_t index = 0; index < titles_.size(); ++index) {
        titles_[index]->setFrame({start, y, std::min(factTitle, width), factHeight});
        values_[index]->setFrame({start + factTitle, y, std::max(0.0, width - factTitle), factHeight});
        y += factHeight;
    }
}

// MARK: Quick Look

std::shared_ptr<QuickLook> QuickLook::create(FilePreview::Handlers handlers, Handlers actions) {
    std::shared_ptr<QuickLook> look(new QuickLook);
    look->setAccessibilityLabel(tr("Quick Look"));
    look->panel_ = std::make_shared<View>();
    look->panel_->setBackgroundColor(MenuController::formBackground());
    look->panel_->layer()->setCornerRadius(panelRadius);
    look->panel_->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
    look->panel_->layer()->setShadowOpacity(0.35F);
    look->panel_->layer()->setShadowRadius(24);
    look->panel_->layer()->setShadowOffset({0, 10});
    look->addSubview(look->panel_);
    const auto button = [&](const char *label, const std::function<void()> &act) {
        const auto made = std::make_shared<Control>();
        made->setBackgroundColor(Color::tertiarySystemFill());
        made->layer()->setCornerRadius(buttonSide / 2);
        made->setAccessibilityLabel(label);
        made->addAction([act](const auto &) { act(); }, ControlEvent::TouchUpInside);
        look->panel_->addSubview(made);
        return made;
    };
    look->close_ = button(tr("Close"), actions.close);
    look->close_->addSubview(makeSymbol("xmark", 11, Color::label()));
    look->open_ = button(tr("Open"), actions.open);
    look->openText_ = makeLabel(12, FontWeight::Medium, Color::label());
    look->openText_->setText(tr("Open"));
    look->openText_->setTextAlignment(TextAlignment::Center);
    look->open_->addSubview(look->openText_);
    look->name_ = makeLabel(13, FontWeight::Semibold, Color::label());
    look->name_->setTextAlignment(TextAlignment::Center);
    look->panel_->addSubview(look->name_);
    // The window around it is as large as what is in it, which comes later.
    auto load = [load = handlers.load, self = std::weak_ptr<QuickLook>(look)](
                    const FileEntry &entry, const std::function<void(FilePreview::Content)> &done
                ) {
        load(entry, [self, done](FilePreview::Content content) {
            done(std::move(content));
            if (const auto look = self.lock()) {
                View::animate(0.22, [&] {
                    look->setNeedsLayout();
                    look->layoutIfNeeded();
                });
            }
        });
    };
    handlers.load = std::move(load);
    look->preview_ = FilePreview::create(std::move(handlers), FilePreview::Facts::None);
    look->panel_->addSubview(look->preview_);
    return look;
}

void QuickLook::show(const FileEntry &entry) {
    name_->setText(entry.name);
    preview_->show(entry);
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
    const Size room{
        std::max(0.0, size.width - 2 * panelMargin - 2 * margin),
        std::max(0.0, size.height - 2 * panelMargin - headerHeight - margin)
    };
    const Size content = preview_->sizeThatFits(room);
    const double width =
        std::min(std::max(content.width + 2 * margin, leastPanel), size.width - 2 * panelMargin);
    const double height = content.height + headerHeight + margin;
    // A frame has no meaning while it is on its way.
    panel_->setBounds({0, 0, width, height});
    panel_->setCenter(
        {std::round(size.width / 2 - width / 2) + width / 2,
         std::round(size.height / 2 - height / 2) + height / 2}
    );
    const double top = (headerHeight - buttonSide) / 2;
    close_->setFrame({top, top, buttonSide, buttonSide});
    close_->subviews().front()->setFrame(close_->bounds());
    const double text = std::ceil(openText_->sizeThatFits({}).width) + 24;
    open_->setFrame({width - top - text, top, text, buttonSide});
    openText_->setFrame(open_->bounds());
    const double side = std::max(buttonSide, text) + 2 * top;
    name_->setFrame({side, 0, std::max(0.0, width - 2 * side), headerHeight});
    preview_->setFrame(
        {std::round((width - content.width) / 2), headerHeight, content.width, content.height}
    );
}

} // namespace dewmorph
