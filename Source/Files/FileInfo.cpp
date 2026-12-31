//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FileInfo.h"
#include "Files/FilesParts.h"
#include "Language/Language.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Form/Form.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <ctime>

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

FileInfo::FileInfo(
    FileDetails details,
    std::vector<FileProgram> programs,
    std::shared_ptr<const Image> picture,
    std::function<void(const std::string &)> choose
)
    : InfoSheet(details.entry.name, details.entry.kind, std::move(picture)), details_(std::move(details)),
      programs_(std::move(programs)), choose_(std::move(choose)),
      size_(details_.entry.isFolder ? "…" : fileSizeText(details_.entry.size)) {
    update();
}

void FileInfo::setMeasure(FileMeasure measure) {
    size_ = fileSizeText(measure.size) + ", " + fileCountText(measure.count);
    update();
}

void FileInfo::update() {
    const FileEntry &entry = details_.entry;
    const int64_t now = std::time(nullptr);
    std::vector<FormSection> sections;
    FormSection general{.header = tr("General")};
    general.rows = {
        FormRow::labeled(tr("Size"), size_),
        FormRow::labeled(tr("Where"), details_.place),
        FormRow::labeled(tr("Created"), dateText(details_.created, now)),
        FormRow::labeled(tr("Modified"), dateText(entry.modified, now)),
        FormRow::labeled(tr("Last Opened"), dateText(details_.opened, now))
    };
    sections.push_back(std::move(general));
    if (!programs_.empty() && !entry.isFolder) {
        std::vector<PickerOption> options;
        for (const FileProgram &program : programs_) {
            options.push_back({program.name});
        }
        FormSection opening{.header = tr("Open With")};
        opening.rows = {FormRow::picker(tr("Application"), std::move(options), 0, [this](size_t index) {
            choose_(programs_[index].id);
        })};
        opening.footer = tr("It opens all the files of this kind.");
        sections.push_back(std::move(opening));
    }
    if (!details_.access.empty()) {
        FormSection access{.header = tr("Sharing & Permissions")};
        for (const auto &[who, what] : details_.access) {
            access.rows.push_back(FormRow::labeled(who, what));
        }
        sections.push_back(std::move(access));
    }
    setSections(std::move(sections));
}

} // namespace dewmorph
