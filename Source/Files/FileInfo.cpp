//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FileInfo.h"
#include "Files/FileChanges.h"
#include "Files/FilesParts.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Form/Form.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>
#include <glib.h>

namespace dewmorph {
namespace {
using namespace morphglass;

constexpr lightmorph::Size usualSize{380, 520};
constexpr double iconSide = 48;

// Its icon, its name and what it is.
class Head final : public View {
    public:
    static std::shared_ptr<Head>
    create(const std::string &name, const std::string &kind, const std::shared_ptr<const Image> &picture) {
        const auto head = std::make_shared<Head>();
        head->icon_ = std::make_shared<ImageView>(picture);
        head->icon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        head->addSubview(head->icon_);
        const auto label = [&](const Font &font, const Color &color, const std::string &text) {
            const auto made = std::make_shared<Label>();
            made->setFont(font);
            made->setTextColor(color);
            made->setLineBreakMode(LineBreakMode::TruncatingMiddle);
            made->setText(text);
            head->addSubview(made);
            return made;
        };
        head->name_ = label(Font::systemFont(15, FontWeight::Semibold), Color::label(), name);
        head->kind_ = label(Font::systemFont(12), Color::secondaryLabel(), kind);
        return head;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, iconSide + 12};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const double middle = size.height / 2;
        icon_->setFrame({0, middle - iconSide / 2, iconSide, iconSide});
        const double start = iconSide + 12;
        name_->setFrame({start, middle - 20, std::max(0.0, size.width - start), 20});
        kind_->setFrame({start, middle + 1, std::max(0.0, size.width - start), 17});
    }

    private:
    std::shared_ptr<ImageView> icon_;
    std::shared_ptr<Label> name_;
    std::shared_ptr<Label> kind_;
};

} // namespace

std::shared_ptr<ViewController> InfoSheet::withBar(const std::shared_ptr<InfoSheet> &info) {
    const auto bar = std::make_shared<NavigationController>();
    bar->setViewControllers({info});
    bar->setPreferredContentSize(usualSize);
    return bar;
}

void InfoSheet::viewDidLoad() {
    ViewController::viewDidLoad();
    setTitle(tr("Info"));
    navigationItem()->setLeftBarButtonItem(BarButtonItem::systemItem(BarButtonSystemItem::Close, [this] {
        dismiss();
    }));
    form_ = Form::create({});
    view()->addSubview(form_);
    setSections(std::move(sections_));
}

void InfoSheet::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    form_->setFrame(view()->bounds());
}

void InfoSheet::setSections(std::vector<FormSection> sections) {
    if (!form_) {
        sections_ = std::move(sections);
        return;
    }
    sections.insert(sections.begin(), {.rows = {FormRow::content(Head::create(name_, kind_, picture_))}});
    form_->setSections(std::move(sections));
}

namespace {

constexpr double factSize = 11;
constexpr double factHeight = 14;
constexpr double factTitle = 67.5;
constexpr double factValue = 72;
constexpr double edge = 13;
constexpr double headHeight = 87.5;
constexpr double partHeight = 20;
constexpr double previewSide = 156;
constexpr double mostHeight = 760;

std::shared_ptr<Label> makeText(double size, FontWeight weight, const Color &color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    label->setLineBreakMode(LineBreakMode::TruncatingMiddle);
    return label;
}

std::shared_ptr<View> makeLine() {
    const auto line = std::make_shared<View>();
    line->setBackgroundColor(windowLine());
    line->setUserInteractionEnabled(false);
    return line;
}

// What is written in has a thin line around it.
class Box final : public View {
    public:
    explicit Box(std::shared_ptr<View> content) : content_(std::move(content)) {}

    static std::shared_ptr<Box> create(std::shared_ptr<View> content) {
        const auto box = std::make_shared<Box>(std::move(content));
        box->setBackgroundColor(windowLine());
        box->ground_->setBackgroundColor(windowContent());
        box->addSubview(box->ground_);
        box->addSubview(box->content_);
        return box;
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        ground_->setFrame({1, 1, std::max(0.0, size.width - 2), std::max(0.0, size.height - 2)});
        content_->setFrame(ground_->frame());
    }

    private:
    const std::shared_ptr<View> ground_ = std::make_shared<View>();
    const std::shared_ptr<View> content_;
};

// With its thousands apart, in the way of the language.
std::string bytesText(uint64_t size) {
    std::string digits = std::to_string(size);
    for (size_t at = digits.size(); at > 3;) {
        digits.insert(at -= 3, tr(","));
    }
    return digits + " bytes";
}

std::string longDateText(int64_t date) {
    g_autoptr(GDateTime) then = date > 0 ? g_date_time_new_from_unix_local(date) : nullptr;
    if (!then) {
        return "--";
    }
    g_autofree char *time = g_date_time_format(then, "%H:%M");
    return tr(
        "%1 %2, %3 at %4",
        {CalendarLocale::current().months.at(static_cast<size_t>(g_date_time_get_month(then) - 1)),
         std::to_string(g_date_time_get_day_of_month(then)),
         std::to_string(g_date_time_get_year(then)),
         time}
    );
}

} // namespace

// Names with what each of them is beside it, in as many lines as it needs.
class FileInfo::Facts final : public View {
    public:
    void setRows(const std::vector<std::pair<std::string, std::string>> &rows, double middle = factTitle) {
        middle_ = middle;
        for (const auto &label : labels_) {
            label->removeFromSuperview();
        }
        labels_.clear();
        for (const auto &[title, value] : rows) {
            for (const std::string &text : {title, value}) {
                const auto label = makeText(factSize, FontWeight::Regular, Color::label());
                label->setText(text);
                addSubview(label);
                labels_.push_back(label);
            }
            labels_[labels_.size() - 2]->setTextAlignment(TextAlignment::Right);
            labels_.back()->setNumberOfLines(0);
            labels_.back()->setLineBreakMode(LineBreakMode::WordWrapping);
        }
        setNeedsLayout();
    }

    std::string value(const std::string &title) const {
        for (size_t index = 0; index < labels_.size(); index += 2) {
            if (labels_[index]->text() == title) {
                return labels_[index + 1]->text();
            }
        }
        return "";
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        double height = 0;
        for (size_t index = 1; index < labels_.size(); index += 2) {
            height += heightOf(*labels_[index], size.width);
        }
        return {size.width, height};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double width = bounds().size.width;
        double y = 0;
        for (size_t index = 0; index + 1 < labels_.size(); index += 2) {
            const double height = heightOf(*labels_[index + 1], width);
            labels_[index]->setFrame({0, y, middle_, factHeight});
            labels_[index + 1]->setFrame({middle_ + factValue - factTitle, y, room(width), height});
            y += height;
        }
    }

    private:
    double room(double width) const {
        return std::max(0.0, width - middle_ - (factValue - factTitle) - edge);
    }

    double heightOf(const Label &label, double width) const {
        const double lines = label.sizeThatFits({room(width), 1000}).height / (factHeight - 1);
        return std::max(1.0, std::floor(lines + 0.3)) * factHeight;
    }

    std::vector<std::shared_ptr<Label>> labels_;
    double middle_ = factTitle;
};

// A name that is pressed to see what is under it, or to put it away.
class FileInfo::Part final : public View {
    public:
    Part(const char *title, std::shared_ptr<View> body, bool isOpen)
        : line(makeLine()), title_(title), body_(std::move(body)), isOpen_(isOpen) {}

    static std::shared_ptr<Part> create(const char *title, std::shared_ptr<View> body, bool isOpen) {
        const auto part = std::make_shared<Part>(title, std::move(body), isOpen);
        part->head->setAccessibilityLabel(title);
        part->label_ = makeText(factSize, FontWeight::Regular, Color::label());
        part->label_->setText(std::string(title) + ":");
        part->label_->setUserInteractionEnabled(false);
        part->addSubview(part->line);
        part->addSubview(part->head);
        part->head->addSubview(part->label_);
        part->addSubview(part->body_);
        part->update();
        return part;
    }

    void toggle() {
        isOpen_ = !isOpen_;
        update();
    }

    const std::string &title() const {
        return title_;
    }

    double height(double width) const {
        return partHeight + (isOpen_ ? body_->sizeThatFits({width, 0}).height + 13 : 0);
    }

    const std::shared_ptr<View> line;
    const std::shared_ptr<Control> head = std::make_shared<Control>();

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double width = bounds().size.width;
        line->setFrame({0, -0.5, width, 0.5});
        head->setFrame({0, 0, width, partHeight});
        label_->setFrame({22, 3, width - 22 - edge, 16});
        arrow_->setFrame({6, 2, 15, 17});
        body_->setFrame({0, partHeight + 5, width, body_->sizeThatFits({width, 0}).height});
    }

    private:
    void update() {
        if (arrow_) {
            arrow_->removeFromSuperview();
        }
        arrow_ = makeSymbol(isOpen_ ? "chevron.down" : "chevron.forward", 8, Color::secondaryLabel());
        arrow_->setUserInteractionEnabled(false);
        head->addSubview(arrow_);
        head->setAccessibilityValue(isOpen_ ? tr("Open") : tr("Closed"));
        body_->setHidden(!isOpen_);
        setNeedsLayout();
    }

    const std::string title_;
    const std::shared_ptr<View> body_;
    bool isOpen_;
    std::shared_ptr<Label> label_;
    std::shared_ptr<ImageView> arrow_;
};

namespace {

// One or two views, one under the other, each as high as it says.
class Column final : public View {
    public:
    struct Item {
        std::shared_ptr<View> view;
        double height;
        // As wide as it wants, or all of it.
        bool isWide = true;
    };

    explicit Column(std::vector<Item> items) : items_(std::move(items)) {}

    static std::shared_ptr<Column> create(std::vector<Item> items) {
        const auto column = std::make_shared<Column>(std::move(items));
        for (const Item &item : column->items_) {
            column->addSubview(item.view);
        }
        return column;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        double height = 0;
        for (const Item &item : items_) {
            height += item.height + gap;
        }
        return {size.width, height - gap};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double width = bounds().size.width - 2 * edge;
        double y = 0;
        for (const Item &item : items_) {
            const double wanted =
                item.isWide ? width
                            : std::min(width, std::ceil(item.view->sizeThatFits({width, item.height}).width));
            item.view->setFrame({edge, y, wanted, item.height});
            y += item.height + gap;
        }
    }

    private:
    static constexpr double gap = 6;
    const std::vector<Item> items_;
};

} // namespace

FileInfo::FileInfo(Actions actions, FilePreview::Handlers handlers)
    : actions_(std::move(actions)), handlers_(std::move(handlers)) {}

void FileInfo::viewDidLoad() {
    ViewController::viewDidLoad();
    view()->setBackgroundColor(windowContent());
    KeyCommand leave{.key = Key::Escape, .modifiers = 0};
    leave.handler = actions_.close;
    addKeyCommand(std::move(leave));
    for (const char *input : {"w", "q"}) {
        KeyCommand close{.input = input};
        close.handler = actions_.close;
        addKeyCommand(std::move(close));
    }
    // What is behind the window is not seen through it, as it is through those with places.
    ground_ = std::make_shared<View>();
    ground_->setBackgroundColor(windowContent());
    view()->addSubview(ground_);
    scroll_ = std::make_shared<ScrollView>();
    view()->addSubview(scroll_);
    titleIcon_ = std::make_shared<ImageView>();
    titleIcon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    view()->addSubview(titleIcon_);
    title_ = makeText(13, FontWeight::Bold, windowTitle());
    view()->addSubview(title_);
    titleLine_ = makeLine();
    view()->addSubview(titleLine_);
    icon_ = std::make_shared<ImageView>();
    icon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    scroll_->addSubview(icon_);
    name_ = makeText(13, FontWeight::Bold, Color::label());
    size_ = makeText(13, FontWeight::Regular, Color::label());
    size_->setTextAlignment(TextAlignment::Right);
    modified_ = makeText(factSize, FontWeight::Regular, Color::secondaryLabel());
    for (const auto &label : {name_, size_, modified_}) {
        scroll_->addSubview(label);
    }
    tags_ = std::make_shared<Button>();
    tags_->setShowsMenuAsPrimaryAction(true);
    tags_->setAccessibilityLabel(tr("Tags"));
    tagsBox_ = Box::create(tags_);
    scroll_->addSubview(tagsBox_);

    general_ = std::make_shared<Facts>();
    add(tr("General"), general_, true);
    more_ = std::make_shared<Facts>();
    add(tr("More Info"), more_, false);
    field_ = std::make_shared<TextField>();
    field_->setFont(Font::systemFont(12));
    field_->setTextColor(Color::label());
    field_->setAccessibilityLabel(tr("Name"));
    field_->addAction(
        [this](const auto &) {
            const std::string name = field_->text();
            field_->resignFirstResponder();
            if (!name.empty() && name != details_.entry.name) {
                actions_.rename(name);
            }
        },
        ControlEvent::PrimaryActionTriggered
    );
    add(tr("Name & Extension"), Column::create({{Box::create(field_), 24}}), false);
    comment_ = std::make_shared<TextView>();
    comment_->setFont(Font::systemFont(factSize));
    comment_->setTextColor(Color::label());
    comment_->setBackgroundColor(Color::clear());
    comment_->setAccessibilityLabel(tr("Comments"));
    comment_->setDelegate(std::shared_ptr<TextViewDelegate>(shared_from_this(), this));
    add(tr("Comments"), Column::create({{Box::create(comment_), 64}}), false);

    const auto push = [] {
        const auto button = std::make_shared<Button>();
        button->setShowsMenuAsPrimaryAction(true);
        return button;
    };
    programsButton_ = push();
    programsButton_->setAccessibilityLabel(tr("Open With"));
    changeAll_ = std::make_shared<Button>();
    changeAll_->addAction(
        [this](const auto &) {
            actions_.setProgram(programs_[program_].id);
            std::rotate(
                programs_.begin(),
                programs_.begin() + static_cast<std::ptrdiff_t>(program_),
                programs_.begin() + static_cast<std::ptrdiff_t>(program_) + 1
            );
            program_ = 0;
            update();
        },
        ControlEvent::TouchUpInside
    );
    const auto about = makeText(factSize, FontWeight::Regular, Color::label());
    about->setNumberOfLines(2);
    about->setLineBreakMode(LineBreakMode::WordWrapping);
    about->setText(tr("Use this application to open all documents like this one."));
    opening_ =
        add(tr("Open With"),
            Column::create({{programsButton_, 22}, {about, 2 * factHeight}, {changeAll_, 22, false}}),
            false);
    preview_ = FilePreview::create(
        {.load =
             [this](const FileEntry &entry, std::function<void(FilePreview::Content)> done) {
                 handlers_.load(entry, [this, done = std::move(done), self = weak_from_this()](auto content) {
                     if (const auto own = self.lock()) {
                         done(std::move(content));
                         updateFacts();
                     }
                 });
             },
         .look = handlers_.look},
        FilePreview::Facts::None
    );
    preview_->setFills(6);
    add(tr("Preview"), Column::create({{preview_, previewSide}}), true);
    access_ = std::make_shared<Facts>();
    add(tr("Sharing & Permissions"), access_, false);
}

std::shared_ptr<FileInfo::Part> FileInfo::add(const char *title, std::shared_ptr<View> body, bool isOpen) {
    const auto part = Part::create(title, std::move(body), isOpen);
    part->head->addAction(
        [this, own = part.get()](const auto &) {
            own->toggle();
            view()->setNeedsLayout();
        },
        ControlEvent::TouchUpInside
    );
    scroll_->addSubview(part);
    parts_.push_back(part);
    return part;
}

std::shared_ptr<Control> FileInfo::part(const std::string &title) const {
    const auto found = std::ranges::find(parts_, title, [](const auto &part) { return part->title(); });
    return found == parts_.end() || (*found)->isHidden() ? nullptr : (*found)->head;
}

void FileInfo::setDetails(FileDetails details) {
    view();
    const bool isOther = details.entry.name != details_.entry.name;
    details_ = std::move(details);
    if (isOther) {
        field_->setText(details_.entry.name);
    }
    field_->setEnabled(details_.entry.canRename);
    if (!comment_->isFirstResponder()) {
        comment_->setText(details_.comment);
    }
    preview_->show(details_.entry);
    update();
}

void FileInfo::setPrograms(std::vector<FileProgram> programs) {
    programs_ = std::move(programs);
    program_ = 0;
    update();
}

void FileInfo::setMeasure(FileMeasure measure) {
    measure_ = measure;
    update();
}

void FileInfo::updateLook() {
    icon_->setImage(handlers_.look(details_.entry, false));
    titleIcon_->setImage(handlers_.look(details_.entry, true));
    preview_->updateLook();
}

void FileInfo::update() {
    const FileEntry &entry = details_.entry;
    setTitle(tr("%1 Info", {entry.name}));
    title_->setText(title());
    name_->setText(entry.name);
    const bool isKnown = !entry.isFolder || measure_;
    size_->setText(!isKnown ? "--" : fileSizeText(entry.isFolder ? measure_->size : entry.size));
    modified_->setText(std::string(tr("Modified")) + ": " + dateText(entry.modified, std::time(nullptr)));
    updateTags();
    updateFacts();
    updateLook();

    opening_->setHidden(programs_.empty() || entry.isFolder);
    if (!opening_->isHidden()) {
        std::vector<std::shared_ptr<MenuElement>> all;
        for (size_t index = 0; index < programs_.size(); ++index) {
            const auto one = Action::create(programs_[index].name, [this, index](Action &) {
                program_ = index;
                update();
            });
            one->setState(index == program_ ? MenuElementState::On : MenuElementState::Off);
            all.push_back(one);
        }
        programsButton_->setMenu(Menu::create(std::move(all)));
        const auto look = [](Button &button, const std::string &title, bool isEnabled, bool isPopUp) {
            ButtonConfiguration configuration;
            configuration.title = title;
            configuration.titleFont = Font::systemFont(12);
            configuration.foregroundColor = isEnabled ? Color::label() : Color::tertiaryLabel();
            configuration.backgroundColor = MenuController::buttonFill();
            configuration.cornerRadius = 6;
            configuration.contentInsets = {2, 9, 2, 9};
            configuration.indicator =
                isPopUp ? ButtonConfiguration::Indicator::Popup : ButtonConfiguration::Indicator::None;
            button.setConfiguration(configuration);
            button.setEnabled(isEnabled);
        };
        look(*programsButton_, programs_[program_].name, true, true);
        look(*changeAll_, tr("Change All…"), program_ != 0, false);
        changeAll_->superview()->setNeedsLayout();
    }
    view()->setNeedsLayout();
}

void FileInfo::updateTags() {
    const auto &tags = details_.entry.tags;
    std::vector<std::shared_ptr<MenuElement>> all;
    for (const char *tag : fileTags) {
        const auto image = Image::systemNamed("circle.fill")->withTintColor(tagColor(tag));
        const auto one = Action::create(tr(tag), image, "", [this, tag](Action &) {
            auto now = details_.entry.tags;
            if (std::erase(now, tag) == 0) {
                now.push_back(tag);
            }
            actions_.setTags(now);
        });
        one->setState(isAmong(tags, tag) ? MenuElementState::On : MenuElementState::Off);
        all.push_back(one);
    }
    tags_->setMenu(Menu::create(std::move(all)));
    while (!tags_->subviews().empty()) {
        tags_->subviews().back()->removeFromSuperview();
    }
    double x = 2;
    const auto add = [&](const std::shared_ptr<View> &view, double width) {
        view->setUserInteractionEnabled(false);
        view->setFrame({x, 1, width, 16});
        tags_->addSubview(view);
        x += width;
    };
    std::string names;
    for (const std::string &tag : tags) {
        const auto label = makeText(12, FontWeight::Regular, Color::label());
        label->setText(tr(tag.c_str()));
        add(makeSymbol("circle.fill", 8, tagColor(tag)), 14);
        add(label, std::ceil(label->sizeThatFits({}).width));
        x += 6;
        names += (names.empty() ? "" : ", ") + label->text();
    }
    if (tags.empty()) {
        const auto label = makeText(12, FontWeight::Regular, Color::secondaryLabel());
        label->setText(tr("Add Tags…"));
        add(label, width - 20);
    }
    tags_->setAccessibilityValue(names);
}

void FileInfo::updateFacts() {
    const FileEntry &entry = details_.entry;
    std::string where;
    const auto path = pathOf(entry.uri);
    for (size_t index = 0; index + 1 < path.size(); ++index) {
        where += (where.empty() ? "" : " ▸ ") + path[index].title;
    }
    const auto colon = [](const char *title) { return std::string(title) + ":"; };
    std::string size = "--";
    if (!entry.isFolder) {
        size = tr("%1 (%2 on disk)", {bytesText(entry.size), fileSizeText(details_.room)});
    } else if (measure_) {
        size =
            tr("%1 (%2 on disk) for %3",
               {bytesText(measure_->size), fileSizeText(measure_->room), fileCountText(measure_->count)});
    }
    general_->setRows(
        {{colon(tr("Kind")), entry.kind},
         {colon(tr("Size")), size},
         {colon(tr("Where")), where.empty() ? details_.place : where},
         {colon(tr("Created")), longDateText(details_.created)},
         {colon(tr("Modified")), longDateText(entry.modified)}}
    );
    std::vector<std::pair<std::string, std::string>> more;
    if (const auto pixels = preview_->content().pixels; pixels.width > 0) {
        more.emplace_back(
            colon(tr("Dimensions")),
            std::to_string(std::lround(pixels.width)) + " × " + std::to_string(std::lround(pixels.height))
        );
    }
    more.emplace_back(colon(tr("Last Opened")), longDateText(details_.opened));
    more_->setRows(more, 90);
    std::vector<std::pair<std::string, std::string>> access;
    for (const auto &[who, what] : details_.access) {
        access.emplace_back(who + ":", what);
    }
    access_->setRows(access, 90);
    view()->setNeedsLayout();
}

void FileInfo::textViewDidEndEditing(TextView &view) {
    if (view.text() != details_.comment) {
        details_.comment = view.text();
        actions_.setComment(details_.comment);
    }
}

void FileInfo::tell(const std::string &title, const std::string &text) {
    const auto alert = AlertController::create(title, text);
    alert->addAction(AlertAction::create(tr("OK"), AlertAction::Style::Default));
    present(alert);
}

bool FileInfo::isGrip(lightmorph::Point point) {
    return isGripOver(*view(), point, titleHeight);
}

void FileInfo::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto size = view()->bounds().size;
    const double title = std::min(std::ceil(title_->sizeThatFits({}).width), size.width - 102.5 - 8);
    // In the middle, unless the buttons are there.
    const double start = std::max(82.0, std::round((size.width - title - 20.5) / 2));
    titleIcon_->setFrame({start, 7, 16, 16});
    title_->setFrame({start + 20.5, 8, title, 16});
    ground_->setFrame(view()->bounds());
    titleLine_->setFrame({0, titleHeight, size.width, 0.5});
    scroll_->setFrame({0, titleHeight + 0.5, size.width, std::max(0.0, size.height - titleHeight - 0.5)});

    icon_->setFrame({11, 10, 32, 32});
    const double room = std::ceil(size_->sizeThatFits({}).width);
    size_->setFrame({size.width - 8 - room, 8, room, 18});
    name_->setFrame({49.5, 8, std::max(0.0, size.width - 49.5 - room - 16), 18});
    modified_->setFrame({50, 26.5, size.width - 58, 16});
    tagsBox_->setFrame({4, 50.5, size.width - 8, 33});
    double y = headHeight;
    for (const auto &part : parts_) {
        if (part->isHidden()) {
            continue;
        }
        const double height = part->height(size.width);
        part->setFrame({0, y, size.width, height});
        y += height;
    }
    scroll_->setContentSize({size.width, y});
    // The compositor may answer with the one that it had before. It is asked again, but only once: where the
    // windows are side by side it has the last word.
    const double height = std::min(mostHeight, std::ceil(titleHeight + 0.5 + y));
    if (height != height_ || (size.height != height && !hasAskedAgain_)) {
        hasAskedAgain_ = height == height_;
        height_ = height;
        actions_.resize(height);
    }
}

} // namespace dewmorph
