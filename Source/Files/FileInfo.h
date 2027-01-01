//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/FileChanges.h"
#include "Files/FilePreview.h"
#include "Files/Folder.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Form/Form.h"
#include "Morphglass/Views/TextView/TextView.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class Button;
class Control;
class ImageView;
class Label;
class ScrollView;
class TextField;
} // namespace morphglass

namespace dewmorph {

// What there is to know of something, over the window that it is in.
class InfoSheet : public morphglass::ViewController {
    public:
    InfoSheet(std::string name, std::string kind, std::shared_ptr<const morphglass::Image> picture)
        : name_(std::move(name)), kind_(std::move(kind)), picture_(std::move(picture)) {}

    // With its bar, to be presented.
    static std::shared_ptr<morphglass::ViewController> withBar(const std::shared_ptr<InfoSheet> &info);

    // Under its name.
    void setSections(std::vector<morphglass::FormSection> sections);

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    private:
    const std::string name_;
    const std::string kind_;
    const std::shared_ptr<const morphglass::Image> picture_;
    std::vector<morphglass::FormSection> sections_;
    std::shared_ptr<morphglass::Form> form_;
};

// All that there is to know of a file, as "Get Info" of the Finder has it: a window of its own, whose parts
// are folded with a press on their names.
class FileInfo final : public morphglass::ViewController, morphglass::TextViewDelegate {
    public:
    static constexpr double width = 265;
    static constexpr double titleHeight = 32;

    struct Actions {
        std::function<void(const std::vector<std::string> &tags)> setTags;
        // From then on it opens all of this kind.
        std::function<void(const std::string &program)> setProgram;
        std::function<void(const std::string &name)> rename;
        std::function<void(const std::string &comment)> setComment;
        // The window is as high as what is in it, as far as it fits in the screen.
        std::function<void(double height)> resize;
        std::function<void()> close;
    };

    FileInfo(Actions actions, FilePreview::Handlers handlers);

    // Once more after it changes. What is being written stays.
    void setDetails(FileDetails details);

    void setPrograms(std::vector<FileProgram> programs);

    // What was added up of a folder.
    void setMeasure(FileMeasure measure);

    // Of its icon, which comes later.
    void updateLook();

    // What could not be done, over it.
    void tell(const std::string &title, const std::string &text);

    bool isGrip(lightmorph::Point point);

    // The name of a part, which folds it.
    std::shared_ptr<morphglass::Control> part(const std::string &title) const;

    const std::shared_ptr<FilePreview> &preview() const {
        return preview_;
    }

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    private:
    class Facts;
    class Part;

    std::shared_ptr<Part> add(const char *title, std::shared_ptr<morphglass::View> body, bool isOpen);

    void update();

    void updateTags();

    void updateFacts();

    void textViewDidEndEditing(morphglass::TextView &view) override;

    const Actions actions_;
    FilePreview::Handlers handlers_;
    FileDetails details_;
    std::vector<FileProgram> programs_;
    std::optional<FileMeasure> measure_;
    // The one that is chosen and does not open all of them yet.
    size_t program_ = 0;
    double height_ = 0;
    bool hasAskedAgain_ = false;
    std::shared_ptr<morphglass::ImageView> titleIcon_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::View> ground_;
    std::shared_ptr<morphglass::View> titleLine_;
    std::shared_ptr<morphglass::ScrollView> scroll_;
    std::shared_ptr<morphglass::ImageView> icon_;
    std::shared_ptr<morphglass::Label> name_;
    std::shared_ptr<morphglass::Label> size_;
    std::shared_ptr<morphglass::Label> modified_;
    std::shared_ptr<morphglass::Button> tags_;
    std::shared_ptr<morphglass::View> tagsBox_;
    std::shared_ptr<Facts> general_;
    std::shared_ptr<Facts> more_;
    std::shared_ptr<morphglass::TextField> field_;
    std::shared_ptr<morphglass::TextView> comment_;
    std::shared_ptr<morphglass::Button> programsButton_;
    std::shared_ptr<morphglass::Button> changeAll_;
    std::shared_ptr<FilePreview> preview_;
    std::shared_ptr<Facts> access_;
    std::vector<std::shared_ptr<Part>> parts_;
    std::shared_ptr<Part> opening_;
};

} // namespace dewmorph
