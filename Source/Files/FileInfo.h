//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/Folder.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Form/Form.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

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

class FileInfo final : public InfoSheet {
    public:
    // `choose` makes a program the one that opens all of its kind.
    FileInfo(
        FileDetails details,
        std::vector<FileProgram> programs,
        std::shared_ptr<const morphglass::Image> picture,
        std::function<void(const std::string &program)> choose
    );

    // What was added up of a folder.
    void setMeasure(FileMeasure measure);

    private:
    void update();

    const FileDetails details_;
    const std::vector<FileProgram> programs_;
    const std::function<void(const std::string &)> choose_;
    std::string size_;
};

} // namespace dewmorph
